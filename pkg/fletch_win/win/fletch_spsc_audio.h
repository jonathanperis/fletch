#ifndef FLETCH_SPSC_AUDIO_H
#define FLETCH_SPSC_AUDIO_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <malloc.h>
#include <windows.h>
#if defined(_MSC_VER)
#define FLETCH_SPSC_ALIGN64 __declspec(align(64))
#define FLETCH_SPSC_ALIGN128 __declspec(align(128))
#else
#define FLETCH_SPSC_ALIGN64 __attribute__((aligned(64)))
#define FLETCH_SPSC_ALIGN128 __attribute__((aligned(128)))
#endif
static inline void *fletch_aligned64_calloc(size_t size) {
    if (size == 0u) return NULL;
    void *p = _aligned_malloc(size, 64u);
    if (p != NULL) memset(p, 0, size);
    return p;
}
static inline void fletch_aligned64_free(void *ptr) {
    if (ptr != NULL) _aligned_free(ptr);
}
typedef volatile LONG fletch_spsc_idx_t;
static inline uint32_t fletch_spsc_load_acq(const fletch_spsc_idx_t *p) {
#if defined(_MSC_VER)
    return (uint32_t)ReadAcquire((LONG volatile const *)p);
#else
    return (uint32_t)__atomic_load_n(p, __ATOMIC_ACQUIRE);
#endif
}
static inline uint32_t fletch_spsc_load_rlx(const fletch_spsc_idx_t *p) {
#if defined(_MSC_VER)
    return (uint32_t)ReadNoFence((LONG volatile const *)p);
#else
    return (uint32_t)__atomic_load_n(p, __ATOMIC_RELAXED);
#endif
}
static inline void fletch_spsc_store_rel(fletch_spsc_idx_t *p, uint32_t v) {
#if defined(_MSC_VER)
    WriteRelease((LONG volatile *)p, (LONG)v);
#else
    __atomic_store_n(p, (LONG)v, __ATOMIC_RELEASE);
#endif
}
#else
#include <stdatomic.h>
#define FLETCH_SPSC_ALIGN64 __attribute__((aligned(64)))
#define FLETCH_SPSC_ALIGN128 __attribute__((aligned(128)))
static inline void *fletch_aligned64_calloc(size_t size) {
    if (size == 0u) return NULL;
    void *p = NULL;
    if (posix_memalign(&p, 64u, size) != 0 || p == NULL) return NULL;
    memset(p, 0, size);
    return p;
}
static inline void fletch_aligned64_free(void *ptr) {
    free(ptr);
}
typedef _Atomic uint32_t fletch_spsc_idx_t;
static inline uint32_t fletch_spsc_load_acq(const fletch_spsc_idx_t *p) {
    return atomic_load_explicit(p, memory_order_acquire);
}
static inline uint32_t fletch_spsc_load_rlx(const fletch_spsc_idx_t *p) {
    return atomic_load_explicit(p, memory_order_relaxed);
}
static inline void fletch_spsc_store_rel(fletch_spsc_idx_t *p, uint32_t v) {
    atomic_store_explicit(p, v, memory_order_release);
}
#endif

// Matches Blood `@c_fn` signature `(ctx: u64, mut out_pcm: [f32]) -> u32`.
// Returns the number of stereo frames written (`0` if mixer box is transiently busy).
typedef uint32_t (*fletch_audio_pull_cb_t)(uint64_t ctx, float *out_pcm, size_t sample_count);

// `head` and `tail` are separated by 128 bytes to prevent false sharing regardless of base heap alignment.
typedef struct FletchSpscRing {
    float *buf;
    uint32_t ring_slots;
    uint32_t mask;
    uint32_t usable_cap;
    uint32_t pad_;
    FLETCH_SPSC_ALIGN128 fletch_spsc_idx_t head;
    FLETCH_SPSC_ALIGN128 fletch_spsc_idx_t tail;
} FletchSpscRing;

static inline uint32_t fletch_spsc_next_pow2(uint32_t v) {
    uint32_t p = 1u;
    while (p < v && p < 0x80000000u) {
        p <<= 1u;
    }
    return p;
}

// Precondition: `r` must be zero-initialized (or previously cleared by `fletch_spsc_destroy`).
static inline int fletch_spsc_init(FletchSpscRing *r, uint32_t usable_cap) {
    if (r == NULL || r->buf != NULL || usable_cap == 0u || usable_cap > (1u << 24u)) {
        return 0;
    }
    uint32_t min_slots = usable_cap < 256u ? 256u : usable_cap;
    uint32_t slots = fletch_spsc_next_pow2(min_slots);
    if (slots < usable_cap) {
        return 0;
    }
    float *buf = (float *)fletch_aligned64_calloc((size_t)slots * 2u * sizeof(float));
    if (buf == NULL) {
        return 0;
    }
    r->buf = buf;
    r->ring_slots = slots;
    r->mask = slots - 1u;
    r->usable_cap = usable_cap;
    r->pad_ = 0u;
    fletch_spsc_store_rel(&r->head, 0u);
    fletch_spsc_store_rel(&r->tail, 0u);
    return 1;
}

// Frees ring storage and resets metadata.
// Precondition: caller MUST stop both producer and consumer threads (e.g., stop/close the audio
// device unit or join the pull thread) before calling `fletch_spsc_destroy`.
static inline void fletch_spsc_destroy(FletchSpscRing *r) {
    if (r == NULL) {
        return;
    }
    fletch_aligned64_free(r->buf);
    r->buf = NULL;
    r->ring_slots = 0u;
    r->mask = 0u;
    r->usable_cap = 0u;
}

static inline uint32_t fletch_spsc_push(FletchSpscRing *r, const float *pcm, uint32_t frames) {
    if (r == NULL || r->buf == NULL || pcm == NULL || frames == 0u) {
        return 0u;
    }
    uint32_t h = fletch_spsc_load_rlx(&r->head);
    uint32_t t = fletch_spsc_load_acq(&r->tail);
    uint32_t used = h - t;
    if (used >= r->usable_cap) {
        return 0u;
    }
    uint32_t space = r->usable_cap - used;
    uint32_t take = frames < space ? frames : space;
    uint32_t off = h & r->mask;
    uint32_t first = r->ring_slots - off;
    if (first > take) {
        first = take;
    }
    memcpy(r->buf + (size_t)off * 2u, pcm, (size_t)first * 2u * sizeof(float));
    uint32_t second = take - first;
    if (second > 0u) {
        memcpy(r->buf, pcm + (size_t)first * 2u, (size_t)second * 2u * sizeof(float));
    }
    fletch_spsc_store_rel(&r->head, h + take);
    return take;
}

static inline uint32_t fletch_spsc_pop(FletchSpscRing *r, float *out_pcm, uint32_t frames) {
    if (r == NULL || out_pcm == NULL || frames == 0u) {
        return 0u;
    }
    uint32_t take = 0u;
    if (r->buf != NULL) {
        uint32_t t = fletch_spsc_load_rlx(&r->tail);
        uint32_t h = fletch_spsc_load_acq(&r->head);
        uint32_t avail = h - t;
        if (avail > r->usable_cap) {
            avail = r->usable_cap;
        }
        take = frames < avail ? frames : avail;
        if (take > 0u) {
            uint32_t off = t & r->mask;
            uint32_t first = r->ring_slots - off;
            if (first > take) {
                first = take;
            }
            memcpy(out_pcm, r->buf + (size_t)off * 2u, (size_t)first * 2u * sizeof(float));
            uint32_t second = take - first;
            if (second > 0u) {
                memcpy(out_pcm + (size_t)first * 2u, r->buf, (size_t)second * 2u * sizeof(float));
            }
            fletch_spsc_store_rel(&r->tail, t + take);
        }
    }
    if (take < frames) {
        memset(out_pcm + (size_t)take * 2u, 0, (size_t)(frames - take) * 2u * sizeof(float));
    }
    return take;
}

// Advisory snapshot of queued frames clamped to `usable_cap`.
// Loads tail BEFORE head; under heavy third-thread preemption `h - t` may momentarily over-report
// (safely clamped to `usable_cap`). Precondition: `r` must remain initialized (`fletch_spsc_destroy`
// must not run concurrently).
static inline uint32_t fletch_spsc_queued(const FletchSpscRing *r) {
    if (r == NULL || r->buf == NULL) {
        return 0u;
    }
    uint32_t t = fletch_spsc_load_acq(&r->tail);
    uint32_t h = fletch_spsc_load_acq(&r->head);
    uint32_t q = h - t;
    return q > r->usable_cap ? r->usable_cap : q;
}

// Consumer-only drain used on output device disconnect / route recovery.
// Precondition: MUST execute on the consumer thread itself, OR after stopping/closing the consumer
// callback/unit so it never races with `fletch_spsc_pop` (which would overwrite `tail`).
static inline void fletch_spsc_clear_consumer(FletchSpscRing *r) {
    if (r == NULL || r->buf == NULL) {
        return;
    }
    uint32_t h = fletch_spsc_load_acq(&r->head);
    fletch_spsc_store_rel(&r->tail, h);
}

#endif
