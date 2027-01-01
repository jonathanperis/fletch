#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "fletch_linux.h"
#include "fletch_spsc_audio.h"

int main(void) {
    /* 1. Lock-free SPSC ring buffer: init, wrap-around, zero-copy span, overrun, FTZ. */
    FletchSpscRing *ring = (FletchSpscRing *)fletch_aligned128_calloc(sizeof(FletchSpscRing));
    assert(ring != NULL);
    assert(fletch_spsc_init(ring, 300u) == 1);
    assert(fletch_spsc_queued(ring) == 0u);

    float in_pcm[512];
    float out_pcm[512];
    for (size_t i = 0; i < 512; i++) {
        in_pcm[i] = (float)(i % 64) * 0.01f;
    }

    uint32_t pushed = fletch_spsc_push(ring, in_pcm, 200u);
    assert(pushed == 200u);
    assert(fletch_spsc_queued(ring) == 200u);

    /* Trigger capacity clamp / overrun path safely. */
    uint32_t pushed2 = fletch_spsc_push(ring, in_pcm, 200u);
    assert(pushed2 == 100u);
    assert(fletch_spsc_queued(ring) == 300u);

    uint32_t popped = fletch_spsc_pop(ring, out_pcm, 220u);
    assert(popped == 220u);
    assert(out_pcm[0] == in_pcm[0] && out_pcm[1] == in_pcm[1]);
    assert(fletch_spsc_queued(ring) == 80u);

    /* Zero-copy write_span/commit_write wrapping past power-of-two boundary. */
    float *wptr = NULL;
    uint32_t avail = fletch_spsc_write_span(ring, 200u, &wptr);
    assert(avail > 0u && wptr != NULL);
    memset(wptr, 0, (size_t)avail * 2u * sizeof(float));
    fletch_spsc_commit_write(ring, avail);

    uint32_t drained = fletch_spsc_pop(ring, out_pcm, 256u);
    assert(drained >= 80u);
    uint64_t ftz = fletch_audio_ftz_enter();
    fletch_audio_ftz_leave(ftz);

    fletch_spsc_destroy(ring);
    fletch_aligned128_free(ring);

    /* 2. Linux backend pure/headless C ABI helpers (zero display required). */
    (void)fletch_linux_has_wayland();
    (void)fletch_linux_has_x11();
    (void)fletch_linux_has_vulkan();
    (void)fletch_linux_has_pulse();
    (void)fletch_linux_has_alsa();

    uint8_t buf[512];
    int32_t flen = fletch_linux_format_dialog_filter(0, "Images|*.png;*.jpg", buf, sizeof(buf));
    assert(flen >= 0 && (size_t)flen < sizeof(buf));

    const uint8_t uris[] = "file:///tmp/a%20b.png\r\nfile:///tmp/c.txt\r\n";
    int32_t ulen = fletch_linux_decode_uri_list(uris, sizeof(uris) - 1u, buf, sizeof(buf));
    assert(ulen >= 0 && (size_t)ulen < sizeof(buf));

    const uint8_t msg[] = "fletch-ubsan";
    (void)fletch_linux_clipboard_set(msg, sizeof(msg) - 1u);
    (void)fletch_linux_clipboard_get(buf, sizeof(buf));

    /* 3. Headless audio device (null sink) lifecycle + push/pull. */
    uint64_t ah = fletch_linux_audio_create(48000u, 1);
    if (ah != 0u) {
        assert(fletch_linux_audio_push(ah, in_pcm, 512u) <= 256u);
        (void)fletch_linux_audio_queued_frames(ah);
        (void)fletch_linux_audio_pull_test(ah, out_pcm, 256u);
        (void)fletch_linux_audio_is_live(ah);
        fletch_linux_audio_destroy(ah);
    }

    puts("ok: ci/ubsan_smoke passed");
    return 0;
}
