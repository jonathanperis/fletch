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
#if defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#endif
#if defined(_MSC_VER)
#define FLETCH_SPSC_ALIGN64 __declspec(align(64))
#define FLETCH_SPSC_ALIGN128 __declspec(align(128))
#else
#define FLETCH_SPSC_ALIGN64 __attribute__((aligned(64)))
#define FLETCH_SPSC_ALIGN128 __attribute__((aligned(128)))
#endif
static inline void *fletch_aligned128_calloc(size_t size) {
    if (size == 0u) return NULL;
    void *p = _aligned_malloc(size, 128u);
    if (p != NULL) memset(p, 0, size);
    return p;
}
static inline void fletch_aligned128_free(void *ptr) {
    if (ptr != NULL) _aligned_free(ptr);
}
static inline void *fletch_aligned64_calloc(size_t size) {
    return fletch_aligned128_calloc(size);
}
static inline void fletch_aligned64_free(void *ptr) {
    fletch_aligned128_free(ptr);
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
#if defined(__x86_64__)
#include <xmmintrin.h>
#endif
#define FLETCH_SPSC_ALIGN64 __attribute__((aligned(64)))
#define FLETCH_SPSC_ALIGN128 __attribute__((aligned(128)))
static inline void *fletch_aligned128_calloc(size_t size) {
    if (size == 0u) return NULL;
    void *p = NULL;
    if (posix_memalign(&p, 128u, size) != 0 || p == NULL) return NULL;
    memset(p, 0, size);
    return p;
}
static inline void fletch_aligned128_free(void *ptr) {
    free(ptr);
}
static inline void *fletch_aligned64_calloc(size_t size) {
    return fletch_aligned128_calloc(size);
}
static inline void fletch_aligned64_free(void *ptr) {
    fletch_aligned128_free(ptr);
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

// Enables hardware flush-to-zero / denormals-are-zero on audio pull threads to avoid subnormal stalls.
static inline uint64_t fletch_audio_ftz_enter(void) {
#if defined(__x86_64__) || defined(_M_X64)
    unsigned int prev = _mm_getcsr();
    _mm_setcsr(prev | 0x8040u);
    return (uint64_t)prev;
#elif (defined(__clang__) || defined(__GNUC__)) && defined(__aarch64__)
#if defined(__has_builtin)
#if __has_builtin(__builtin_arm_rsr64) && __has_builtin(__builtin_arm_wsr64)
    uint64_t prev = __builtin_arm_rsr64("fpcr");
    __builtin_arm_wsr64("fpcr", prev | (1ULL << 24u));
    return prev;
#else
    uint64_t prev = 0ULL;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(prev));
    uint64_t next = prev | (1ULL << 24u);
    __asm__ __volatile__("msr fpcr, %0" :: "r"(next));
    return prev;
#endif
#else
    uint64_t prev = 0ULL;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(prev));
    uint64_t next = prev | (1ULL << 24u);
    __asm__ __volatile__("msr fpcr, %0" :: "r"(next));
    return prev;
#endif
#else
    return 0ULL;
#endif
}

static inline void fletch_audio_ftz_leave(uint64_t prev) {
#if defined(__x86_64__) || defined(_M_X64)
    _mm_setcsr((unsigned int)prev);
#elif (defined(__clang__) || defined(__GNUC__)) && defined(__aarch64__)
#if defined(__has_builtin)
#if __has_builtin(__builtin_arm_wsr64)
    __builtin_arm_wsr64("fpcr", prev);
#else
    __asm__ __volatile__("msr fpcr, %0" :: "r"(prev));
#endif
#else
    __asm__ __volatile__("msr fpcr, %0" :: "r"(prev));
#endif
#else
    (void)prev;
#endif
}

// Matches Blood `@c_fn` signature `(ctx: u64, mut out_pcm: [f32]) -> u32`.
// Returns the number of stereo frames written (`0` if mixer box is transiently busy).
typedef uint32_t (*fletch_audio_pull_cb_t)(uint64_t ctx, float *out_pcm, size_t sample_count);

// `head` (+ producer-local `cached_tail`) and `tail` (+ consumer-local `cached_head`) are separated
// by 128 bytes to prevent false sharing. Allocate enclosing structs with `fletch_aligned128_calloc`.
typedef struct FletchSpscRing {
    float *buf;
    uint32_t ring_slots;
    uint32_t mask;
    uint32_t usable_cap;
    uint32_t pad_;
    FLETCH_SPSC_ALIGN128 fletch_spsc_idx_t head;
    uint32_t cached_tail;
    FLETCH_SPSC_ALIGN128 fletch_spsc_idx_t tail;
    uint32_t cached_head;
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
    float *buf = (float *)fletch_aligned128_calloc((size_t)slots * 2u * sizeof(float));
    if (buf == NULL) {
        return 0;
    }
    r->buf = buf;
    r->ring_slots = slots;
    r->mask = slots - 1u;
    r->usable_cap = usable_cap;
    r->pad_ = 0u;
    r->cached_tail = 0u;
    r->cached_head = 0u;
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
    fletch_aligned128_free(r->buf);
    r->buf = NULL;
    r->ring_slots = 0u;
    r->mask = 0u;
    r->usable_cap = 0u;
    r->cached_tail = 0u;
    r->cached_head = 0u;
}

// Returns a zero-copy contiguous writable span in `r->buf` for the producer thread.
// Must be paired with `fletch_spsc_commit_write(r, got)` where `got <= returned`.
static inline uint32_t fletch_spsc_write_span(FletchSpscRing *r, uint32_t max_frames, float **out_ptr) {
    if (out_ptr != NULL) {
        *out_ptr = NULL;
    }
    if (r == NULL || r->buf == NULL || max_frames == 0u || out_ptr == NULL) {
        return 0u;
    }
    uint32_t h = fletch_spsc_load_rlx(&r->head);
    uint32_t t = r->cached_tail;
    uint32_t used = h - t;
    uint32_t space = used < r->usable_cap ? (r->usable_cap - used) : 0u;
    if (space < max_frames) {
        t = fletch_spsc_load_acq(&r->tail);
        r->cached_tail = t;
        used = h - t;
        space = used < r->usable_cap ? (r->usable_cap - used) : 0u;
    }
    if (space == 0u) {
        return 0u;
    }
    uint32_t off = h & r->mask;
    uint32_t contig = r->ring_slots - off;
    uint32_t take = max_frames < space ? max_frames : space;
    if (take > contig) {
        take = contig;
    }
    *out_ptr = r->buf + (size_t)off * 2u;
    return take;
}

static inline void fletch_spsc_commit_write(FletchSpscRing *r, uint32_t frames) {
    if (r == NULL || r->buf == NULL || frames == 0u) {
        return;
    }
    uint32_t h = fletch_spsc_load_rlx(&r->head);
    fletch_spsc_store_rel(&r->head, h + frames);
}

static inline uint32_t fletch_spsc_push(FletchSpscRing *r, const float *pcm, uint32_t frames) {
    if (r == NULL || r->buf == NULL || pcm == NULL || frames == 0u) {
        return 0u;
    }
    uint32_t h = fletch_spsc_load_rlx(&r->head);
    uint32_t t = r->cached_tail;
    uint32_t used = h - t;
    uint32_t space = used < r->usable_cap ? (r->usable_cap - used) : 0u;
    if (space < frames) {
        t = fletch_spsc_load_acq(&r->tail);
        r->cached_tail = t;
        used = h - t;
        space = used < r->usable_cap ? (r->usable_cap - used) : 0u;
    }
    if (space == 0u) {
        return 0u;
    }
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
        uint32_t h = r->cached_head;
        uint32_t avail = h - t;
        if (avail < frames) {
            h = fletch_spsc_load_acq(&r->head);
            r->cached_head = h;
            avail = h - t;
        }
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
    r->cached_head = h;
    fletch_spsc_store_rel(&r->tail, h);
}

#endif
