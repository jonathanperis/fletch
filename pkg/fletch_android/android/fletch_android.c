#define _POSIX_C_SOURCE 200809L
// Android backend shim (NativeActivity/ANativeWindow + Vulkan + AAudio).
// Non-Android ELF desktop builds probe optional Vulkan headers for headless CI verification.
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "fletch_spsc_audio.h"

// Library link flags are declared directly in `libs:` of pkg/fletch_android/package.blood;
// avoid GNU file-scope `__asm__(".section .deplibs,...")` so Blood external `.Git` builds (`-fno-gnu-inline-asm`) succeed.
#define FLETCH_ANDROID_DEP_LIB(lib) extern int fletch_android_deplib_unused(void)

#if defined(__has_include)
#if defined(__ANDROID__) && __has_include(<android/native_window.h>) && __has_include(<android/input.h>)
#define FLETCH_HAVE_ANDROID_NDK 1
#include <android/native_window.h>
#include <android/input.h>
FLETCH_ANDROID_DEP_LIB("android");
#endif
#if __has_include(<wayland-client.h>)
#define FLETCH_HAVE_WAYLAND 0
#endif
#if __has_include(<xkbcommon/xkbcommon.h>) && __has_include(<sys/mman.h>)
#define FLETCH_HAVE_XKB 0
#endif
#if __has_include(<X11/Xlib.h>) && __has_include(<X11/keysym.h>)
#define FLETCH_HAVE_X11 0
#endif
#if __has_include(<vulkan/vulkan.h>)
#define FLETCH_HAVE_VULKAN 1
#if defined(FLETCH_HAVE_ANDROID_NDK) && FLETCH_HAVE_ANDROID_NDK
#define VK_USE_PLATFORM_ANDROID_KHR 1
#endif
#if FLETCH_HAVE_WAYLAND
#define VK_USE_PLATFORM_WAYLAND_KHR 1
#endif
#if FLETCH_HAVE_X11
#define VK_USE_PLATFORM_XLIB_KHR 1
#endif
#include <vulkan/vulkan.h>
FLETCH_ANDROID_DEP_LIB("vulkan");
#endif
#if __has_include(<shaderc/shaderc.h>)
#define FLETCH_HAVE_SHADERC 1
#include <shaderc/shaderc.h>
FLETCH_ANDROID_DEP_LIB("shaderc");
#endif
#if __has_include(<pulse/simple.h>) && __has_include(<pulse/error.h>)
#define FLETCH_HAVE_PULSE 0
#endif
#if __has_include(<alsa/asoundlib.h>)
#define FLETCH_HAVE_ALSA 0
#endif
#if __has_include(<linux/joystick.h>) && __has_include(<sys/ioctl.h>) && __has_include(<fcntl.h>) && __has_include(<unistd.h>)
#define FLETCH_HAVE_JOYSTICK 0
#endif
#endif

#ifndef FLETCH_HAVE_JOYSTICK
#define FLETCH_HAVE_JOYSTICK 0
#endif

#ifndef FLETCH_HAVE_WAYLAND
#define FLETCH_HAVE_WAYLAND 0
#endif
#ifndef FLETCH_HAVE_XKB
#define FLETCH_HAVE_XKB 0
#endif
#ifndef FLETCH_HAVE_X11
#define FLETCH_HAVE_X11 0
#endif
#ifndef FLETCH_HAVE_VULKAN
#define FLETCH_HAVE_VULKAN 0
#endif
#ifndef FLETCH_HAVE_SHADERC
#define FLETCH_HAVE_SHADERC 0
#endif
#define FLETCH_HAVE_VK_RENDER (FLETCH_HAVE_VULKAN && FLETCH_HAVE_SHADERC)
#ifndef FLETCH_HAVE_PULSE
#define FLETCH_HAVE_PULSE 0
#endif
#ifndef FLETCH_HAVE_ALSA
#define FLETCH_HAVE_ALSA 0
#endif

#ifndef FLETCH_HAVE_ANDROID_NDK
#define FLETCH_HAVE_ANDROID_NDK 0
#endif
#if defined(__ANDROID__) && defined(__has_include) && __has_include(<aaudio/AAudio.h>)
#define FLETCH_HAVE_AAUDIO 1
#include <aaudio/AAudio.h>
FLETCH_ANDROID_DEP_LIB("aaudio");
#else
#define FLETCH_HAVE_AAUDIO 0
#endif
#include "fletch_android.h"
#if FLETCH_HAVE_WAYLAND
#include "fletch_xdg_shell.h"
#endif

#define FLETCH_ANDROID_EV_CAP 512u
#define FLETCH_EV_KEY_DOWN 1u
#define FLETCH_EV_KEY_UP 2u
#define FLETCH_EV_MOUSE_DOWN 3u
#define FLETCH_EV_MOUSE_UP 4u
#define FLETCH_EV_MOUSE_MOVE 5u
#define FLETCH_EV_MOUSE_WHEEL 6u
#define FLETCH_EV_RESIZE 7u
#define FLETCH_EV_CLOSE 8u
#define FLETCH_EV_CHAR 9u
#define FLETCH_EV_TOUCH_DOWN 10u
#define FLETCH_EV_TOUCH_UP 11u
#define FLETCH_EV_TOUCH_MOVE 12u
#define FLETCH_EV_TOUCH_CANCEL 13u

#define FLETCH_BACKEND_HEADLESS 0u
#define FLETCH_BACKEND_WAYLAND 1u
#define FLETCH_BACKEND_X11 2u

#define FLETCH_VK_WIN FletchAndroidWindow
#define FLETCH_VK_TYPE(name) FletchAndroid##name
#define FLETCH_VK_FN(name) fletch_android_##name
#define FLETCH_VK_WL_SCALE(win) 1u
#define FLETCH_VK_IS_ANDROID 1
#define FLETCH_VK_WANT_SC(win, phys) ((((win)->vk_surface != VK_NULL_HANDLE || FLETCH_HAVE_ANDROID_NDK) && vk_has_dev_ext((phys), VK_KHR_SWAPCHAIN_EXTENSION_NAME)) ? 1 : 0)

#define FLETCH_VK_DECL_TYPES
#include "fletch_vk_core.inc"
#undef FLETCH_VK_DECL_TYPES

typedef struct FletchAndroidWindow {
    uint32_t width;
    uint32_t height;
    int32_t frame_open;
    int32_t pending_clear;
    uint8_t clear_rgba[4];
    uint32_t backend; // 0=headless, 1=wayland, 2=x11
    uint32_t vk_device_count;
    uint32_t blend_mode;
    uint32_t rs3d_depth_test;
    uint32_t rs3d_depth_no_write;
    uint32_t rs3d_cull_mode;
    uint32_t rs3d_blend_mode;
    int32_t scissor_enabled;
    int32_t scissor_x;
    int32_t scissor_y;
    int32_t scissor_w;
    int32_t scissor_h;

    FletchAndroidEvent events[FLETCH_ANDROID_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;

#if FLETCH_HAVE_WAYLAND
    struct wl_display *wl_display;
    struct wl_registry *wl_registry;
    struct wl_compositor *wl_compositor;
    struct wl_surface *wl_surface;
    struct xdg_wm_base *xdg_wm_base;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;
    int32_t xdg_configured;
    struct wl_seat *wl_seat;
    struct wl_keyboard *wl_keyboard;
    struct wl_pointer *wl_pointer;
    struct wl_touch *wl_touch;
#if FLETCH_HAVE_XKB
    struct xkb_context *xkb_ctx;
    struct xkb_keymap *xkb_keymap;
    struct xkb_state *xkb_state;
#endif
#endif

#if FLETCH_HAVE_X11
    Display *x11_display;
    Window x11_window;
    Atom x11_wm_delete;
#endif

#if FLETCH_HAVE_VULKAN
    VkInstance vk_instance;
    VkSurfaceKHR vk_surface;
#endif
    FLETCH_VK_WINDOW_FIELDS
#if FLETCH_HAVE_JOYSTICK
    int js_fds[4];
    FletchAndroidGamepad js_state[4];
#endif
} FletchAndroidWindow;

typedef struct FletchAndroidAudio {
    FletchSpscRing spsc;
    pthread_t pull_worker;
    _Atomic int32_t pull_started;
    _Atomic int32_t stop_req;
    _Atomic int32_t audio_live;
    uint32_t sample_rate;
    uint32_t target_fill;
    int32_t headless;
    _Atomic int32_t had_live;
    uint64_t pull_ctx;
#if FLETCH_HAVE_PULSE
    pa_simple *pa;
#endif
#if FLETCH_HAVE_ALSA
    snd_pcm_t *alsa;
#endif
#if FLETCH_HAVE_AAUDIO
    AAudioStream *aaudio;
    _Atomic uintptr_t active_stream;
    pthread_t recover_worker;
    int recover_started;
    _Atomic int32_t need_reopen;
#endif
} FletchAndroidAudio;

__attribute__((weak)) extern uint32_t fletch_android_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);

static void *fletch_android_audio_pull_worker(void *arg) {
    FletchAndroidAudio *ac = (FletchAndroidAudio *)arg;
    float tmp[512];
    struct timespec idle_slp = { .tv_sec = 0, .tv_nsec = 2000000L };
    struct timespec busy_slp = { .tv_sec = 0, .tv_nsec = 500000L };
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        uint32_t q = fletch_spsc_queued(&ac->spsc);
        if (q < ac->target_fill && fletch_android_audio_pull_cb != NULL) {
            uint32_t want = ac->target_fill - q;
            if (want > 256u) want = 256u;
            uint32_t got = fletch_android_audio_pull_cb(ac->pull_ctx, tmp, (size_t)want * 2u);
            if (got > 0u) {
                if (got > want) got = want;
                (void)fletch_spsc_push(&ac->spsc, tmp, got);
            } else {
                (void)nanosleep(&busy_slp, NULL);
            }
        } else {
            (void)nanosleep(&idle_slp, NULL);
        }
    }
    return NULL;
}

#if FLETCH_HAVE_AAUDIO
static aaudio_data_callback_result_t fletch_android_aaudio_cb(
    AAudioStream *stream,
    void *user_data,
    void *audio_data,
    int32_t num_frames
) {
    (void)stream;
    if (user_data == NULL || audio_data == NULL || num_frames <= 0) {
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }
    FletchAndroidAudio *ac = (FletchAndroidAudio *)user_data;
    if (atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        memset(audio_data, 0, (size_t)num_frames * 2u * sizeof(float));
        return AAUDIO_CALLBACK_RESULT_STOP;
    }
    (void)fletch_spsc_pop(&ac->spsc, (float *)audio_data, (uint32_t)num_frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void fletch_android_aaudio_error_cb(
    AAudioStream *stream,
    void *user_data,
    aaudio_result_t error
) {
    if (user_data == NULL || stream == NULL) {
        return;
    }
    FletchAndroidAudio *ac = (FletchAndroidAudio *)user_data;
    if ((uintptr_t)stream != atomic_load_explicit(&ac->active_stream, memory_order_acquire)) {
        return;
    }
    if (error == AAUDIO_ERROR_DISCONNECTED &&
        atomic_load_explicit(&ac->had_live, memory_order_acquire) &&
        !atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
        atomic_store_explicit(&ac->need_reopen, 1, memory_order_release);
    }
}

static int fletch_android_aaudio_open(FletchAndroidAudio *ac, int is_reopen) {
    AAudioStreamBuilder *builder = NULL;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || builder == NULL) {
        return 0;
    }
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setSampleRate(builder, (int32_t)ac->sample_rate);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(builder, fletch_android_aaudio_cb, ac);
    AAudioStreamBuilder_setErrorCallback(builder, fletch_android_aaudio_error_cb, ac);
    AAudioStream *stream = NULL;
    int ok = 0;
    if (AAudioStreamBuilder_openStream(builder, &stream) == AAUDIO_OK && stream != NULL) {
        int32_t burst = AAudioStream_getFramesPerBurst(stream);
        if (burst > 0) {
            (void)AAudioStream_setBufferSizeInFrames(stream, burst * 2);
        }
        atomic_store_explicit(&ac->active_stream, (uintptr_t)stream, memory_order_release);
        atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
        if (!is_reopen) {
            atomic_store_explicit(&ac->had_live, 1, memory_order_release);
        }
        if (AAudioStream_requestStart(stream) == AAUDIO_OK) {
            ac->aaudio = stream;
            ok = 1;
        } else {
            atomic_store_explicit(&ac->active_stream, (uintptr_t)0u, memory_order_release);
            atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
            if (!is_reopen) {
                atomic_store_explicit(&ac->had_live, 0, memory_order_release);
            }
            (void)AAudioStream_close(stream);
        }
    }
    (void)AAudioStreamBuilder_delete(builder);
    return ok;
}

static void *fletch_android_aaudio_recover_worker(void *arg) {
    FletchAndroidAudio *ac = (FletchAndroidAudio *)arg;
    struct timespec slp = { .tv_sec = 0, .tv_nsec = 50000000L };
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        if (atomic_exchange_explicit(&ac->need_reopen, 0, memory_order_acq_rel) != 0 &&
            atomic_load_explicit(&ac->had_live, memory_order_acquire)) {
            if (ac->aaudio != NULL) {
                atomic_store_explicit(&ac->active_stream, (uintptr_t)0u, memory_order_release);
                (void)AAudioStream_requestStop(ac->aaudio);
                (void)AAudioStream_close(ac->aaudio);
                ac->aaudio = NULL;
            }
            fletch_spsc_clear_consumer(&ac->spsc);
            while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
                (void)nanosleep(&slp, NULL);
                if (atomic_load_explicit(&ac->stop_req, memory_order_acquire)) break;
                (void)nanosleep(&slp, NULL);
                if (atomic_load_explicit(&ac->stop_req, memory_order_acquire)) break;
                if (fletch_android_aaudio_open(ac, 1)) {
                    break;
                }
            }
        } else {
            (void)nanosleep(&slp, NULL);
        }
    }
    return NULL;
}
#endif

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11 || FLETCH_HAVE_ANDROID_NDK
static void linux_push_event(
    FletchAndroidWindow *win,
    uint32_t kind,
    uint32_t code,
    float a,
    float b
) {
    if (win == NULL || win->ev_count >= FLETCH_ANDROID_EV_CAP) {
        return;
    }
    FletchAndroidEvent ev = { .kind = kind, .code = code, .a = a, .b = b };
    win->events[win->ev_tail] = ev;
    win->ev_tail = (win->ev_tail + 1u) % FLETCH_ANDROID_EV_CAP;
    win->ev_count += 1u;
}
#endif

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11
static uint32_t linux_non_empty_env(const char *name) {
    const char *v = getenv(name);
    return (v != NULL && v[0] != '\0') ? 1u : 0u;
}
#endif

#if FLETCH_HAVE_WAYLAND
static void wl_kb_keymap(
    void *data,
    struct wl_keyboard *kb,
    uint32_t format,
    int32_t fd,
    uint32_t size
) {
    (void)kb;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
#if FLETCH_HAVE_XKB
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && fd >= 0 && size > 0u) {
        if (win->xkb_ctx == NULL) {
            win->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        }
        char *map = (char *)mmap(NULL, (size_t)size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED && win->xkb_ctx != NULL) {
            struct xkb_keymap *km = xkb_keymap_new_from_string(
                win->xkb_ctx,
                map,
                XKB_KEYMAP_FORMAT_TEXT_V1,
                XKB_KEYMAP_COMPILE_NO_FLAGS
            );
            (void)munmap(map, (size_t)size);
            if (km != NULL) {
                if (win->xkb_state != NULL) xkb_state_unref(win->xkb_state);
                if (win->xkb_keymap != NULL) xkb_keymap_unref(win->xkb_keymap);
                win->xkb_keymap = km;
                win->xkb_state = xkb_state_new(km);
            }
        }
    }
#else
    (void)win; (void)format; (void)size;
#endif
    if (fd >= 0) {
        (void)close(fd);
    }
}

static void wl_kb_enter(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    struct wl_surface *surface,
    struct wl_array *keys
) {
    (void)data; (void)kb; (void)serial; (void)surface; (void)keys;
}

static void wl_kb_leave(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    struct wl_surface *surface
) {
    (void)data; (void)kb; (void)serial; (void)surface;
}

static void wl_kb_key(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    uint32_t time_ms,
    uint32_t key,
    uint32_t state
) {
    (void)kb; (void)serial; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, state != 0u ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP, key, 0.0f, 0.0f);
#if FLETCH_HAVE_XKB
    if (state != 0u && win->xkb_state != NULL) {
        uint32_t cp = xkb_state_key_get_utf32(win->xkb_state, key + 8u);
        if (cp >= 32u) {
            linux_push_event(win, FLETCH_EV_CHAR, cp, 0.0f, 0.0f);
        }
    }
#endif
}

static void wl_kb_modifiers(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    uint32_t depressed,
    uint32_t latched,
    uint32_t locked,
    uint32_t group
) {
    (void)kb; (void)serial;
#if FLETCH_HAVE_XKB
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    if (win->xkb_state != NULL) {
        (void)xkb_state_update_mask(win->xkb_state, depressed, latched, locked, 0u, 0u, group);
    }
#else
    (void)data; (void)depressed; (void)latched; (void)locked; (void)group;
#endif
}

static const struct wl_keyboard_listener k_wl_kb_listener = {
    .keymap = wl_kb_keymap,
    .enter = wl_kb_enter,
    .leave = wl_kb_leave,
    .key = wl_kb_key,
    .modifiers = wl_kb_modifiers,
};

static void wl_ptr_enter(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)serial; (void)surface;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(
        win,
        FLETCH_EV_MOUSE_MOVE,
        0u,
        (float)wl_fixed_to_double(sx),
        (float)wl_fixed_to_double(sy)
    );
}

static void wl_ptr_leave(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface
) {
    (void)data; (void)ptr; (void)serial; (void)surface;
}

static void wl_ptr_motion(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(
        win,
        FLETCH_EV_MOUSE_MOVE,
        0u,
        (float)wl_fixed_to_double(sx),
        (float)wl_fixed_to_double(sy)
    );
}

static void wl_ptr_button(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    uint32_t time_ms,
    uint32_t button,
    uint32_t state
) {
    (void)ptr; (void)serial; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    uint32_t code = button;
    if (button == 0x110u) code = 0u;
    else if (button == 0x111u) code = 1u;
    else if (button == 0x112u) code = 2u;
    linux_push_event(
        win,
        state != 0u ? FLETCH_EV_MOUSE_DOWN : FLETCH_EV_MOUSE_UP,
        code,
        0.0f,
        0.0f
    );
}

static void wl_ptr_axis(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    uint32_t axis,
    wl_fixed_t value
) {
    (void)ptr; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    float v = (float)wl_fixed_to_double(value);
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -v);
    } else {
        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, v, 0.0f);
    }
}

static const struct wl_pointer_listener k_wl_ptr_listener = {
    .enter = wl_ptr_enter,
    .leave = wl_ptr_leave,
    .motion = wl_ptr_motion,
    .button = wl_ptr_button,
    .axis = wl_ptr_axis,
};

static void wl_touch_down(
    void *data,
    struct wl_touch *touch,
    uint32_t serial,
    uint32_t time_ms,
    struct wl_surface *surface,
    int32_t id,
    wl_fixed_t x,
    wl_fixed_t y
) {
    (void)touch; (void)serial; (void)time_ms; (void)surface;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_DOWN, (uint32_t)id, (float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
}

static void wl_touch_up(
    void *data,
    struct wl_touch *touch,
    uint32_t serial,
    uint32_t time_ms,
    int32_t id
) {
    (void)touch; (void)serial; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_UP, (uint32_t)id, 0.0f, 0.0f);
}

static void wl_touch_motion(
    void *data,
    struct wl_touch *touch,
    uint32_t time_ms,
    int32_t id,
    wl_fixed_t x,
    wl_fixed_t y
) {
    (void)touch; (void)time_ms;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_MOVE, (uint32_t)id, (float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
}

static void wl_touch_frame(void *data, struct wl_touch *touch) {
    (void)data; (void)touch;
}

static void wl_touch_cancel(void *data, struct wl_touch *touch) {
    (void)touch;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, FLETCH_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
}

static const struct wl_touch_listener k_wl_touch_listener = {
    .down = wl_touch_down,
    .up = wl_touch_up,
    .motion = wl_touch_motion,
    .frame = wl_touch_frame,
    .cancel = wl_touch_cancel,
};

static void xdg_wm_base_ping_cb(void *data, struct xdg_wm_base *wm, uint32_t serial) {
    (void)data;
    fletch_xdg_wm_base_pong(wm, serial);
}

static const struct xdg_wm_base_listener k_xdg_wm_base_listener = {
    .ping = xdg_wm_base_ping_cb,
};

static void xdg_surface_configure_cb(void *data, struct xdg_surface *surf, uint32_t serial) {
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    fletch_xdg_surface_ack_configure(surf, serial);
    win->xdg_configured = 1;
}

static const struct xdg_surface_listener k_xdg_surface_listener = {
    .configure = xdg_surface_configure_cb,
};

static void xdg_toplevel_configure_cb(
    void *data,
    struct xdg_toplevel *tl,
    int32_t width,
    int32_t height,
    struct wl_array *states
) {
    (void)tl; (void)states;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    if (width > 0 && height > 0 && ((uint32_t)width != win->width || (uint32_t)height != win->height)) {
        win->width = (uint32_t)width;
        win->height = (uint32_t)height;
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)width, (float)height);
    }
}

static void xdg_toplevel_close_cb(void *data, struct xdg_toplevel *tl) {
    (void)tl;
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
}

static const struct xdg_toplevel_listener k_xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure_cb,
    .close = xdg_toplevel_close_cb,
};

static void wl_seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) != 0u && win->wl_keyboard == NULL) {
        win->wl_keyboard = wl_seat_get_keyboard(seat);
        if (win->wl_keyboard != NULL) {
            wl_keyboard_add_listener(win->wl_keyboard, &k_wl_kb_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) == 0u && win->wl_keyboard != NULL) {
        wl_keyboard_destroy(win->wl_keyboard);
        win->wl_keyboard = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_POINTER) != 0u && win->wl_pointer == NULL) {
        win->wl_pointer = wl_seat_get_pointer(seat);
        if (win->wl_pointer != NULL) {
            wl_pointer_add_listener(win->wl_pointer, &k_wl_ptr_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_POINTER) == 0u && win->wl_pointer != NULL) {
        wl_pointer_destroy(win->wl_pointer);
        win->wl_pointer = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_TOUCH) != 0u && win->wl_touch == NULL) {
        win->wl_touch = wl_seat_get_touch(seat);
        if (win->wl_touch != NULL) {
            wl_touch_add_listener(win->wl_touch, &k_wl_touch_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_TOUCH) == 0u && win->wl_touch != NULL) {
        wl_touch_destroy(win->wl_touch);
        win->wl_touch = NULL;
    }
}

static const struct wl_seat_listener k_wl_seat_listener = {
    .capabilities = wl_seat_caps,
};

static void wl_reg_global(
    void *data,
    struct wl_registry *reg,
    uint32_t id,
    const char *interface,
    uint32_t version
) {
    FletchAndroidWindow *win = (FletchAndroidWindow *)data;
    if (strcmp(interface, wl_compositor_interface.name) == 0 && win->wl_compositor == NULL) {
        win->wl_compositor = wl_registry_bind(reg, id, &wl_compositor_interface, 1u);
    } else if (strcmp(interface, fletch_xdg_wm_base_interface.name) == 0 && win->xdg_wm_base == NULL) {
        win->xdg_wm_base = wl_registry_bind(reg, id, &fletch_xdg_wm_base_interface, 1u);
        if (win->xdg_wm_base != NULL) {
            (void)fletch_xdg_wm_base_add_listener(win->xdg_wm_base, &k_xdg_wm_base_listener, win);
        }
    } else if (strcmp(interface, wl_seat_interface.name) == 0 && win->wl_seat == NULL) {
        uint32_t seat_ver = version < 5u ? version : 5u;
        win->wl_seat = wl_registry_bind(reg, id, &wl_seat_interface, seat_ver);
        if (win->wl_seat != NULL) {
            wl_seat_add_listener(win->wl_seat, &k_wl_seat_listener, win);
        }
    }
}

static void wl_reg_global_remove(void *data, struct wl_registry *reg, uint32_t id) {
    (void)data; (void)reg; (void)id;
}

static const struct wl_registry_listener k_wl_reg_listener = {
    .global = wl_reg_global,
    .global_remove = wl_reg_global_remove,
};

static void wl_cleanup(FletchAndroidWindow *win) {
#if FLETCH_HAVE_XKB
    if (win->xkb_state != NULL) { xkb_state_unref(win->xkb_state); win->xkb_state = NULL; }
    if (win->xkb_keymap != NULL) { xkb_keymap_unref(win->xkb_keymap); win->xkb_keymap = NULL; }
    if (win->xkb_ctx != NULL) { xkb_context_unref(win->xkb_ctx); win->xkb_ctx = NULL; }
#endif
    if (win->xdg_toplevel != NULL) { fletch_xdg_toplevel_destroy(win->xdg_toplevel); win->xdg_toplevel = NULL; }
    if (win->xdg_surface != NULL) { fletch_xdg_surface_destroy(win->xdg_surface); win->xdg_surface = NULL; }
    if (win->xdg_wm_base != NULL) { fletch_xdg_wm_base_destroy(win->xdg_wm_base); win->xdg_wm_base = NULL; }
    if (win->wl_touch != NULL) { wl_touch_destroy(win->wl_touch); win->wl_touch = NULL; }
    if (win->wl_keyboard != NULL) { wl_keyboard_destroy(win->wl_keyboard); win->wl_keyboard = NULL; }
    if (win->wl_pointer != NULL) { wl_pointer_destroy(win->wl_pointer); win->wl_pointer = NULL; }
    if (win->wl_seat != NULL) { wl_seat_destroy(win->wl_seat); win->wl_seat = NULL; }
    if (win->wl_surface != NULL) { wl_surface_destroy(win->wl_surface); win->wl_surface = NULL; }
    if (win->wl_compositor != NULL) { wl_compositor_destroy(win->wl_compositor); win->wl_compositor = NULL; }
    if (win->wl_registry != NULL) { wl_registry_destroy(win->wl_registry); win->wl_registry = NULL; }
    if (win->wl_display != NULL) { wl_display_disconnect(win->wl_display); win->wl_display = NULL; }
}

static int try_init_wayland(FletchAndroidWindow *win, const char *title) {
    if (!linux_non_empty_env("WAYLAND_DISPLAY")) {
        return 0;
    }
    fletch_xdg_init_types();
    win->wl_display = wl_display_connect(NULL);
    if (win->wl_display == NULL) {
        return 0;
    }
    win->wl_registry = wl_display_get_registry(win->wl_display);
    if (win->wl_registry == NULL) {
        wl_cleanup(win);
        return 0;
    }
    wl_registry_add_listener(win->wl_registry, &k_wl_reg_listener, win);
    if (wl_display_roundtrip(win->wl_display) < 0 || win->wl_compositor == NULL) {
        wl_cleanup(win);
        return 0;
    }
    win->wl_surface = wl_compositor_create_surface(win->wl_compositor);
    if (win->wl_surface == NULL) {
        wl_cleanup(win);
        return 0;
    }
    if (win->xdg_wm_base != NULL) {
        win->xdg_surface = fletch_xdg_wm_base_get_xdg_surface(win->xdg_wm_base, win->wl_surface);
        if (win->xdg_surface != NULL) {
            (void)fletch_xdg_surface_add_listener(win->xdg_surface, &k_xdg_surface_listener, win);
            win->xdg_toplevel = fletch_xdg_surface_get_toplevel(win->xdg_surface);
            if (win->xdg_toplevel != NULL) {
                (void)fletch_xdg_toplevel_add_listener(win->xdg_toplevel, &k_xdg_toplevel_listener, win);
                fletch_xdg_toplevel_set_title(win->xdg_toplevel, title != NULL ? title : "fletch");
                fletch_xdg_toplevel_set_app_id(win->xdg_toplevel, "fletch");
            }
            wl_surface_commit(win->wl_surface);
            (void)wl_display_roundtrip(win->wl_display);
        }
    }
    win->backend = FLETCH_BACKEND_WAYLAND;
    return 1;
}
#endif

#if FLETCH_HAVE_X11
static int try_init_x11(FletchAndroidWindow *win, const char *title, uint32_t w, uint32_t h) {
    if (!linux_non_empty_env("DISPLAY")) {
        return 0;
    }
    Display *dpy = XOpenDisplay(NULL);
    if (dpy == NULL) {
        return 0;
    }
    int screen = DefaultScreen(dpy);
    Window root = RootWindow(dpy, screen);
    Window xwin = XCreateSimpleWindow(
        dpy,
        root,
        0,
        0,
        w,
        h,
        0u,
        BlackPixel(dpy, screen),
        BlackPixel(dpy, screen)
    );
    if (title != NULL) {
        XStoreName(dpy, xwin, title);
    }
    Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, xwin, &wm_delete, 1);
    XSelectInput(
        dpy,
        xwin,
        KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask
    );
    XMapWindow(dpy, xwin);
    XFlush(dpy);
    win->x11_display = dpy;
    win->x11_window = xwin;
    win->x11_wm_delete = wm_delete;
    win->backend = FLETCH_BACKEND_X11;
    return 1;
}
#endif

#define FLETCH_VK_IMPL
#include "fletch_vk_core.inc"
#undef FLETCH_VK_IMPL

#if FLETCH_HAVE_VULKAN

static int vk_has_inst_ext(const char *want) {
    uint32_t count = 0u;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, NULL) != VK_SUCCESS || count == 0u) return 0;
    VkExtensionProperties *exts = calloc(count, sizeof(VkExtensionProperties));
    if (exts == NULL) return 0;
    int found = 0;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, exts) == VK_SUCCESS) {
        for (uint32_t i = 0u; i < count; i++) {
            if (strcmp(exts[i].extensionName, want) == 0) { found = 1; break; }
        }
    }
    free(exts);
    return found;
}

static void try_init_vulkan(FletchAndroidWindow *win) {
    const char *inst_exts[2];
    uint32_t inst_ext_count = 0u;
    int want_surf = 0;
    if (vk_has_inst_ext(VK_KHR_SURFACE_EXTENSION_NAME)) {
#if FLETCH_HAVE_WAYLAND
        if (win->backend == FLETCH_BACKEND_WAYLAND && win->wl_display != NULL && win->wl_surface != NULL &&
            vk_has_inst_ext(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME)) {
            inst_exts[0] = VK_KHR_SURFACE_EXTENSION_NAME;
            inst_exts[1] = VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME;
            inst_ext_count = 2u;
            want_surf = 1;
        }
#endif
#if FLETCH_HAVE_X11
        if (!want_surf && win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL &&
            vk_has_inst_ext(VK_KHR_XLIB_SURFACE_EXTENSION_NAME)) {
            inst_exts[0] = VK_KHR_SURFACE_EXTENSION_NAME;
            inst_exts[1] = VK_KHR_XLIB_SURFACE_EXTENSION_NAME;
            inst_ext_count = 2u;
            want_surf = 1;
        }
#endif
#if FLETCH_HAVE_ANDROID_NDK
        if (!want_surf && vk_has_inst_ext(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
            inst_exts[0] = VK_KHR_SURFACE_EXTENSION_NAME;
            inst_exts[1] = VK_KHR_ANDROID_SURFACE_EXTENSION_NAME;
            inst_ext_count = 2u;
        }
#endif
    }
    VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "fletch",
        .applicationVersion = VK_MAKE_VERSION(0, 1, 0),
        .pEngineName = "fletch",
        .engineVersion = VK_MAKE_VERSION(0, 1, 0),
        .apiVersion = VK_API_VERSION_1_0,
    };
    VkInstanceCreateInfo ci = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
        .enabledExtensionCount = inst_ext_count,
        .ppEnabledExtensionNames = inst_ext_count > 0u ? inst_exts : NULL,
    };
    VkInstance inst = VK_NULL_HANDLE;
    if (vkCreateInstance(&ci, NULL, &inst) != VK_SUCCESS || inst == VK_NULL_HANDLE) {
        return;
    }
    win->vk_instance = inst;
    if (want_surf) {
#if FLETCH_HAVE_WAYLAND
        if (win->backend == FLETCH_BACKEND_WAYLAND) {
            VkWaylandSurfaceCreateInfoKHR wci = {
                .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
                .display = win->wl_display,
                .surface = win->wl_surface,
            };
            (void)vkCreateWaylandSurfaceKHR(inst, &wci, NULL, &win->vk_surface);
        }
#endif
#if FLETCH_HAVE_X11
        if (win->backend == FLETCH_BACKEND_X11 && win->vk_surface == VK_NULL_HANDLE) {
            VkXlibSurfaceCreateInfoKHR xci = {
                .sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR,
                .dpy = win->x11_display,
                .window = win->x11_window,
            };
            (void)vkCreateXlibSurfaceKHR(inst, &xci, NULL, &win->vk_surface);
        }
#endif
    }
    uint32_t dev_count = 0u;
    VkPhysicalDevice best_phys = VK_NULL_HANDLE;
    uint32_t best_qfam = 0u;
    int best_score = -1;
    if (vkEnumeratePhysicalDevices(inst, &dev_count, NULL) == VK_SUCCESS && dev_count > 0u) {
        VkPhysicalDevice *devs = calloc(dev_count, sizeof(VkPhysicalDevice));
        if (devs != NULL) {
            uint32_t cap = dev_count;
            uint32_t gfx = 0u;
            if (vkEnumeratePhysicalDevices(inst, &cap, devs) == VK_SUCCESS) {
                for (uint32_t i = 0u; i < cap; i++) {
                    uint32_t qcount = 0u;
                    vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qcount, NULL);
                    if (qcount == 0u) continue;
                    VkQueueFamilyProperties *qprops = calloc(qcount, sizeof(VkQueueFamilyProperties));
                    if (qprops != NULL) {
                        uint32_t qcap = qcount;
                        vkGetPhysicalDeviceQueueFamilyProperties(devs[i], &qcap, qprops);
                        int found_q = -1;
                        int found_present = 0;
                        for (uint32_t q = 0u; q < qcap; q++) {
                            if ((qprops[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0u) continue;
                            VkBool32 sup = VK_FALSE;
                            if (win->vk_surface != VK_NULL_HANDLE) {
                                (void)vkGetPhysicalDeviceSurfaceSupportKHR(devs[i], q, win->vk_surface, &sup);
                            }
                            if (found_q < 0 || (!found_present && sup == VK_TRUE)) {
                                found_q = (int)q;
                                found_present = (sup == VK_TRUE) ? 1 : 0;
                            }
                        }
                        if (found_q >= 0) {
                            gfx += 1u;
                            VkPhysicalDeviceProperties dp;
                            vkGetPhysicalDeviceProperties(devs[i], &dp);
                            int score = 1;
                            if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score = 5;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 4;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU) score = 3;
                            else if (dp.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU) score = 2;
                            if (found_present) score += 10;
                            if (score > best_score) {
                                best_score = score;
                                best_phys = devs[i];
                                best_qfam = (uint32_t)found_q;
                            }
                        }
                        free(qprops);
                    }
                }
            }
            win->vk_device_count = gfx;
            free(devs);
        }
    }
#if FLETCH_HAVE_VK_RENDER
    if (best_phys != VK_NULL_HANDLE) {
        (void)vk_init_renderer(win, best_phys, best_qfam);
    }
#else
    (void)best_phys;
    (void)best_qfam;
    (void)best_score;
#endif
}
#endif

uint64_t fletch_android_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    FletchAndroidWindow *win = calloc(1u, sizeof(FletchAndroidWindow));
    if (win == NULL) return 0u;
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
    win->clear_rgba[3] = 255u;
    win->pending_clear = 1;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) win->js_fds[i] = -1;
#endif
#if FLETCH_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

uint64_t fletch_android_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    FletchAndroidWindow *win = calloc(1u, sizeof(FletchAndroidWindow));
    if (win == NULL) {
        return 0u;
    }
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
    }
#endif

#if FLETCH_HAVE_WAYLAND
    (void)try_init_wayland(win, title);
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_HEADLESS) {
        (void)try_init_x11(win, title, w, h);
    }
#else
    (void)title;
#endif
#if FLETCH_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

void fletch_android_window_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
#if FLETCH_HAVE_VK_RENDER
    vk_destroy_renderer(win);
#endif
#if FLETCH_HAVE_VULKAN
    if (win->vk_surface != VK_NULL_HANDLE && win->vk_instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
        win->vk_surface = VK_NULL_HANDLE;
    }
    if (win->vk_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(win->vk_instance, NULL);
        win->vk_instance = VK_NULL_HANDLE;
    }
#endif
#if FLETCH_HAVE_WAYLAND
    wl_cleanup(win);
#endif
#if FLETCH_HAVE_X11
    if (win->x11_display != NULL) {
        XDestroyWindow(win->x11_display, win->x11_window);
        XCloseDisplay(win->x11_display);
        win->x11_display = NULL;
    }
#endif
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        if (win->js_fds[i] >= 0) {
            (void)close(win->js_fds[i]);
            win->js_fds[i] = -1;
        }
    }
#endif
    free(win);
}

uint32_t fletch_android_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchAndroidWindow *)(uintptr_t)handle)->width;
}

uint32_t fletch_android_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchAndroidWindow *)(uintptr_t)handle)->height;
}

uint64_t fletch_android_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint32_t fletch_android_poll_events(uint64_t handle, FletchAndroidEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;

#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->wl_display != NULL) {
        (void)wl_display_dispatch_pending(win->wl_display);
        (void)wl_display_flush(win->wl_display);
    }
#endif

#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        while (XPending(win->x11_display) > 0) {
            XEvent xev;
            XNextEvent(win->x11_display, &xev);
            switch (xev.type) {
                case KeyPress: {
                    uint32_t kc = xev.xkey.keycode;
                    linux_push_event(win, FLETCH_EV_KEY_DOWN, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case KeyRelease: {
                    uint32_t kc = xev.xkey.keycode;
                    linux_push_event(win, FLETCH_EV_KEY_UP, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case ButtonPress: {
                    unsigned int b = xev.xbutton.button;
                    if (b == 4u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, 1.0f);
                    } else if (b == 5u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -1.0f);
                    } else {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_DOWN, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case ButtonRelease: {
                    unsigned int b = xev.xbutton.button;
                    if (b != 4u && b != 5u) {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_UP, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case MotionNotify:
                    linux_push_event(win, FLETCH_EV_MOUSE_MOVE, 0u, (float)xev.xmotion.x, (float)xev.xmotion.y);
                    break;
                case ConfigureNotify:
                    if (xev.xconfigure.width > 0 && xev.xconfigure.height > 0) {
                        uint32_t nw = (uint32_t)xev.xconfigure.width;
                        uint32_t nh = (uint32_t)xev.xconfigure.height;
                        if (nw != win->width || nh != win->height) {
                            win->width = nw;
                            win->height = nh;
#if FLETCH_HAVE_VK_RENDER
                            win->vk_sc_dirty = 1;
#endif
                            linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)nw, (float)nh);
                        }
                    }
                    break;
                case ClientMessage:
                    if ((Atom)xev.xclient.data.l[0] == win->x11_wm_delete) {
                        linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
                    }
                    break;
                default:
                    break;
            }
        }
    }
#endif

    if (out_events == NULL || cap == 0u) {
        return 0u;
    }
    uint32_t n = 0u;
    while (win->ev_count > 0u && (size_t)n < cap) {
        out_events[n] = win->events[win->ev_head];
        win->ev_head = (win->ev_head + 1u) % FLETCH_ANDROID_EV_CAP;
        win->ev_count -= 1u;
        n += 1u;
    }
    return n;
}


uint64_t fletch_android_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    FletchAndroidAudio *ac = calloc(1u, sizeof(FletchAndroidAudio));
    if (ac == NULL) {
        return 0u;
    }
    atomic_init(&ac->stop_req, 0);
    atomic_init(&ac->audio_live, 0);
    ac->sample_rate = sr;
    ac->headless = headless_null;
    uint32_t usable_cap = headless_null ? sr : 1024u;
    ac->target_fill = (usable_cap < 1024u) ? (usable_cap / 2u) : 512u;
    if (ac->target_fill < 128u) ac->target_fill = usable_cap;
    if (!fletch_spsc_init(&ac->spsc, usable_cap)) {
        free(ac);
        return 0u;
    }

    if (!headless_null) {
#if FLETCH_HAVE_PULSE
        pa_sample_spec spec = {
            .format = PA_SAMPLE_FLOAT32LE,
            .rate = sr,
            .channels = 2,
        };
        int pa_err = 0;
        ac->pa = pa_simple_new(NULL, "fletch", PA_STREAM_PLAYBACK, NULL, "audio", &spec, NULL, NULL, &pa_err);
        if (ac->pa != NULL) {
            atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
            ac->had_live = 1;
        }
#endif
#if FLETCH_HAVE_ALSA
        if (!atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
            snd_pcm_t *pcm = NULL;
            if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) == 0 && pcm != NULL) {
                if (snd_pcm_set_params(
                        pcm,
                        SND_PCM_FORMAT_FLOAT_LE,
                        SND_PCM_ACCESS_RW_INTERLEAVED,
                        2u,
                        sr,
                        1,
                        12000u
                    ) == 0) {
                    ac->alsa = pcm;
                    atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
                    atomic_store_explicit(&ac->had_live, 1, memory_order_release);
                } else {
                    snd_pcm_close(pcm);
                }
            }
        }
#endif
#if FLETCH_HAVE_AAUDIO
        atomic_init(&ac->need_reopen, 0);
        atomic_init(&ac->active_stream, (uintptr_t)0u);
        if (!atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
            if (fletch_android_aaudio_open(ac, 0)) {
                if (pthread_create(&ac->recover_worker, NULL, fletch_android_aaudio_recover_worker, ac) == 0) {
                    ac->recover_started = 1;
                }
            }
        }
#endif
    }
    return (uint64_t)(uintptr_t)ac;
}

int32_t fletch_android_audio_start_pull(uint64_t handle, uint64_t ctx) {
    if (handle == 0u || ctx == 0u || fletch_android_audio_pull_cb == NULL) {
        return 0;
    }
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        return 1;
    }
    ac->pull_ctx = ctx;
    atomic_store_explicit(&ac->pull_started, 1, memory_order_release);
    if (pthread_create(&ac->pull_worker, NULL, fletch_android_audio_pull_worker, ac) == 0) {
        return 1;
    }
    atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    ac->pull_ctx = 0u;
    return 0;
}

void fletch_android_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    atomic_store_explicit(&ac->stop_req, 1, memory_order_release);
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        (void)pthread_join(ac->pull_worker, NULL);
        atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    }
#if FLETCH_HAVE_AAUDIO
    if (ac->recover_started) {
        (void)pthread_join(ac->recover_worker, NULL);
        ac->recover_started = 0;
    }
    if (ac->aaudio != NULL) {
        atomic_store_explicit(&ac->active_stream, (uintptr_t)0u, memory_order_release);
        (void)AAudioStream_requestStop(ac->aaudio);
        (void)AAudioStream_close(ac->aaudio);
        ac->aaudio = NULL;
    }
#endif
#if FLETCH_HAVE_PULSE
    if (ac->pa != NULL) {
        pa_simple_free(ac->pa);
        ac->pa = NULL;
    }
#endif
#if FLETCH_HAVE_ALSA
    if (ac->alsa != NULL) {
        snd_pcm_close(ac->alsa);
        ac->alsa = NULL;
    }
#endif
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
    fletch_spsc_destroy(&ac->spsc);
    free(ac);
}

uint32_t fletch_android_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        return 0u;
    }
    if (!ac->headless && atomic_load_explicit(&ac->had_live, memory_order_acquire) &&
        !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;

#if FLETCH_HAVE_PULSE
    if (atomic_load_explicit(&ac->audio_live, memory_order_acquire) && ac->pa != NULL) {
        int pa_err = 0;
        size_t bytes = (size_t)req * 2u * sizeof(float);
        if (pa_simple_write(ac->pa, pcm, bytes, &pa_err) >= 0) {
            return req;
        }
        return 0u;
    }
#endif
#if FLETCH_HAVE_ALSA
    if (atomic_load_explicit(&ac->audio_live, memory_order_acquire) && ac->alsa != NULL) {
        snd_pcm_sframes_t written = snd_pcm_writei(ac->alsa, pcm, (snd_pcm_uframes_t)req);
        if (written == -EPIPE) {
            (void)snd_pcm_prepare(ac->alsa);
            written = snd_pcm_writei(ac->alsa, pcm, (snd_pcm_uframes_t)req);
        }
        if (written == -EAGAIN) {
            return 0u;
        }
        return written > 0 ? (uint32_t)written : 0u;
    }
#endif

    return fletch_spsc_push(&ac->spsc, pcm, req);
}

uint32_t fletch_android_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) return 0u;
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    if (!ac->headless) return 0u;
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_pop(&ac->spsc, out_pcm, req);
}

uint32_t fletch_android_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    if (!ac->headless && atomic_load_explicit(&ac->had_live, memory_order_acquire) &&
        !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    return fletch_spsc_queued(&ac->spsc);
}

int32_t fletch_android_audio_is_live(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchAndroidAudio *ac = (FletchAndroidAudio *)(uintptr_t)handle;
    return atomic_load_explicit(&ac->audio_live, memory_order_acquire);
}

int32_t fletch_android_has_wayland(void) { return FLETCH_HAVE_WAYLAND; }
int32_t fletch_android_has_x11(void) { return FLETCH_HAVE_X11; }
int32_t fletch_android_has_vulkan(void) { return FLETCH_HAVE_VULKAN; }
int32_t fletch_android_has_pulse(void) { return FLETCH_HAVE_PULSE; }
int32_t fletch_android_has_alsa(void) { return FLETCH_HAVE_ALSA; }

uint32_t fletch_android_window_backend(uint64_t handle) {
    if (handle == 0u) return FLETCH_BACKEND_HEADLESS;
    return ((FletchAndroidWindow *)(uintptr_t)handle)->backend;
}

uint32_t fletch_android_vulkan_devices(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchAndroidWindow *)(uintptr_t)handle)->vk_device_count;
}

int32_t fletch_android_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    (void)handle; (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
    return 0;
}

uint32_t fletch_android_poll_gamepads(uint64_t handle, FletchAndroidGamepad *out_pads, size_t cap) {
    if (handle == 0u || out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchAndroidGamepad));
#if FLETCH_HAVE_JOYSTICK
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
    uint32_t count = 0u;
    for (size_t i = 0u; i < max_pads; i++) {
        if (win->js_fds[i] < 0) {
            char path[32];
            (void)snprintf(path, sizeof(path), "/dev/input/js%zu", i);
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd >= 0) {
                win->js_fds[i] = fd;
                memset(&win->js_state[i], 0, sizeof(FletchAndroidGamepad));
                win->js_state[i].connected = 1u;
                char namebuf[64];
                memset(namebuf, 0, sizeof(namebuf));
                if (ioctl(fd, JSIOCGNAME(63), namebuf) >= 0) {
                    memcpy(win->js_state[i].name, namebuf, 63u);
                }
            }
        }
        if (win->js_fds[i] >= 0) {
            struct js_event ev;
            errno = 0;
            ssize_t n = 0;
            while ((n = read(win->js_fds[i], &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
                uint8_t t = ev.type & (uint8_t)~JS_EVENT_INIT;
                if (t == JS_EVENT_BUTTON && ev.number < 16u) {
                    win->js_state[i].buttons[ev.number] = ev.value != 0 ? 1u : 0u;
                } else if (t == JS_EVENT_AXIS && ev.number < 6u) {
                    float v = (float)ev.value / 32767.0f;
                    if (v < -1.0f) v = -1.0f;
                    if (v > 1.0f) v = 1.0f;
                    win->js_state[i].axes[ev.number] = v;
                }
                errno = 0;
            }
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                (void)close(win->js_fds[i]);
                win->js_fds[i] = -1;
                win->js_state[i].connected = 0u;
            }
            if (win->js_state[i].connected) {
                out_pads[i] = win->js_state[i];
                count += 1u;
            }
        }
    }
    return count;
#else
    (void)handle;
    return 0u;
#endif
}

uint64_t fletch_android_app_create(uint32_t w, uint32_t h) {
    return fletch_android_offscreen_create(w, h);
}

void fletch_android_app_destroy(uint64_t handle) {
    fletch_android_window_destroy(handle);
}

#if FLETCH_HAVE_ANDROID_NDK
int32_t fletch_android_bind_window(uint64_t handle, ANativeWindow *nw) {
    if (handle == 0u || nw == NULL) return 0;
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
    int32_t w = ANativeWindow_getWidth(nw);
    int32_t h = ANativeWindow_getHeight(nw);
    if (w > 0 && h > 0) {
        win->width = (uint32_t)w;
        win->height = (uint32_t)h;
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)w, (float)h);
    }
#if FLETCH_HAVE_VULKAN
#if FLETCH_HAVE_VK_RENDER
    int bind_ok = 1;
#endif
    if (win->vk_instance != VK_NULL_HANDLE) {
        if (win->vk_surface != VK_NULL_HANDLE) {
#if FLETCH_HAVE_VK_RENDER
            if (win->vk_dev != VK_NULL_HANDLE) {
                (void)vk_drain_gpu(win);
                vk_destroy_swapchain(win);
            }
#endif
            vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
            win->vk_surface = VK_NULL_HANDLE;
        }
#if FLETCH_HAVE_VK_RENDER
        if (win->vk_lost) {
            return 0;
        }
#endif
        VkAndroidSurfaceCreateInfoKHR sci;
        memset(&sci, 0, sizeof(sci));
        sci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        sci.window = nw;
        if (vkCreateAndroidSurfaceKHR(win->vk_instance, &sci, NULL, &win->vk_surface) != VK_SUCCESS) {
            win->vk_surface = VK_NULL_HANDLE;
#if FLETCH_HAVE_VK_RENDER
            win->vk_sc_dirty = 1;
#endif
            return 0;
        }
#if FLETCH_HAVE_VK_RENDER
        if (win->vk_ready && !win->vk_lost && w > 0 && h > 0) {
            if (!vk_resize_main_target(win, win->width, win->height)) {
                bind_ok = 0;
            }
        }
        if (win->vk_ready && !win->vk_lost && win->vk_sc_enabled && win->vk_dev != VK_NULL_HANDLE && win->vk_phys != VK_NULL_HANDLE) {
            VkBool32 sup = VK_FALSE;
            VkResult sup_r = vkGetPhysicalDeviceSurfaceSupportKHR(win->vk_phys, win->vk_qfam, win->vk_surface, &sup);
            if (sup_r == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                bind_ok = 0;
            } else if (sup_r == VK_SUCCESS && sup == VK_TRUE) {
                if (vk_create_swapchain(win) < 0) {
                    bind_ok = 0;
                }
            } else {
                bind_ok = 0;
            }
        }
#endif
    }
#if FLETCH_HAVE_VK_RENDER
    return (bind_ok && !win->vk_lost && win->vk_surface != VK_NULL_HANDLE) ? 1 : 0;
#else
    return win->vk_surface != VK_NULL_HANDLE ? 1 : 0;
#endif
#else
    return 0;
#endif
}

int32_t fletch_android_handle_input_event(uint64_t handle, const AInputEvent *ev) {
    if (handle == 0u || ev == NULL) return 0;
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
    int32_t type = AInputEvent_getType(ev);
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t action = AKeyEvent_getAction(ev);
        int32_t code = AKeyEvent_getKeyCode(ev);
        if (action == AKEY_EVENT_ACTION_DOWN) {
            linux_push_event(win, FLETCH_EV_KEY_DOWN, (uint32_t)code, 0.0f, 0.0f);
            return 1;
        }
        if (action == AKEY_EVENT_ACTION_UP) {
            linux_push_event(win, FLETCH_EV_KEY_UP, (uint32_t)code, 0.0f, 0.0f);
            return 1;
        }
        return 0;
    }
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        int32_t action = AMotionEvent_getAction(ev);
        int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
        size_t ptr_idx = (size_t)((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        size_t count = AMotionEvent_getPointerCount(ev);
        if (masked == AMOTION_EVENT_ACTION_CANCEL) {
            linux_push_event(win, FLETCH_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
            return 1;
        }
        if (masked == AMOTION_EVENT_ACTION_MOVE) {
            for (size_t i = 0u; i < count; i++) {
                int32_t pid = AMotionEvent_getPointerId(ev, i);
                if (pid >= 0 && pid < INT32_MAX) {
                    linux_push_event(win, FLETCH_EV_TOUCH_MOVE, (uint32_t)pid + 1u, AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
                }
            }
            return 1;
        }
        if (ptr_idx < count) {
            int32_t pid = AMotionEvent_getPointerId(ev, ptr_idx);
            if (pid < 0 || pid >= INT32_MAX) return 0;
            float x = AMotionEvent_getX(ev, ptr_idx);
            float y = AMotionEvent_getY(ev, ptr_idx);
            if (masked == AMOTION_EVENT_ACTION_DOWN || masked == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                linux_push_event(win, FLETCH_EV_TOUCH_DOWN, (uint32_t)pid + 1u, x, y);
                return 1;
            }
            if (masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_POINTER_UP) {
                linux_push_event(win, FLETCH_EV_TOUCH_UP, (uint32_t)pid + 1u, x, y);
                return 1;
            }
        }
    }
    return 0;
}
#endif
