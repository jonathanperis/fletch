#define _POSIX_C_SOURCE 200809L
// Linux backend shim (Wayland/X11 + Vulkan probe + PulseAudio/ALSA).
// Optional desktop headers are probed via `__has_include` and linked via `libs:` in package.blood
// so headless CI builds stay clean while full desktop environments get live backends.
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "fletch_spsc_audio.h"

// Library link flags are declared directly in `libs:` of pkg/fletch_linux/package.blood;
// avoid GNU file-scope `__asm__(".section .deplibs,...")` so Blood external `.Git` builds (`-fno-gnu-inline-asm`) succeed.
#define FLETCH_LINUX_DEP_LIB(lib) extern int fletch_linux_deplib_unused(void)

#if defined(__has_include)
#if __has_include(<wayland-client.h>)
#define FLETCH_HAVE_WAYLAND 1
#include <wayland-client.h>
FLETCH_LINUX_DEP_LIB("wayland-client");
#endif
#if __has_include(<xkbcommon/xkbcommon.h>) && __has_include(<sys/mman.h>)
#define FLETCH_HAVE_XKB 1
#include <sys/mman.h>
#include <xkbcommon/xkbcommon.h>
FLETCH_LINUX_DEP_LIB("xkbcommon");
#endif
#if __has_include(<X11/Xlib.h>) && __has_include(<X11/keysym.h>)
#define FLETCH_HAVE_X11 1
#include <X11/Xlib.h>
#include <X11/keysym.h>
#if __has_include(<X11/cursorfont.h>)
#include <X11/cursorfont.h>
#define FLETCH_HAVE_X11_CURSORFONT 1
#endif
#if __has_include(<X11/Xatom.h>)
#include <X11/Xatom.h>
#define FLETCH_HAVE_X11_XATOM 1
#endif
#if __has_include(<X11/Xutil.h>)
#include <X11/Xutil.h>
#define FLETCH_HAVE_X11_XUTIL 1
#endif
#if __has_include(<X11/XKBlib.h>)
#include <X11/XKBlib.h>
#define FLETCH_HAVE_X11_XKB 1
#endif
FLETCH_LINUX_DEP_LIB("X11");
#endif
#ifndef FLETCH_HAVE_VULKAN
#if __has_include(<vulkan/vulkan.h>)
#define FLETCH_HAVE_VULKAN 1
#else
#define FLETCH_HAVE_VULKAN 0
#endif
#endif
#if FLETCH_HAVE_VULKAN
#if FLETCH_HAVE_WAYLAND
#define VK_USE_PLATFORM_WAYLAND_KHR 1
#endif
#if FLETCH_HAVE_X11
#define VK_USE_PLATFORM_XLIB_KHR 1
#endif
#include <vulkan/vulkan.h>
FLETCH_LINUX_DEP_LIB("vulkan");
#endif
#ifndef FLETCH_HAVE_SHADERC
#if __has_include(<shaderc/shaderc.h>)
#define FLETCH_HAVE_SHADERC 1
#else
#define FLETCH_HAVE_SHADERC 0
#endif
#endif
#if FLETCH_HAVE_SHADERC
#include <shaderc/shaderc.h>
FLETCH_LINUX_DEP_LIB("shaderc");
#endif
#if __has_include(<pulse/simple.h>) && __has_include(<pulse/error.h>)
#define FLETCH_HAVE_PULSE 1
#include <pulse/simple.h>
#include <pulse/error.h>
FLETCH_LINUX_DEP_LIB("pulse-simple");
FLETCH_LINUX_DEP_LIB("pulse");
#endif
#if __has_include(<alsa/asoundlib.h>)
#define FLETCH_HAVE_ALSA 1
#include <alsa/asoundlib.h>
FLETCH_LINUX_DEP_LIB("asound");
#endif
#if __has_include(<linux/joystick.h>) && __has_include(<sys/ioctl.h>) && __has_include(<fcntl.h>) && __has_include(<unistd.h>)
#define FLETCH_HAVE_JOYSTICK 1
#include <fcntl.h>
#include <linux/joystick.h>
#if __has_include(<linux/input-event-codes.h>)
#include <linux/input-event-codes.h>
#define FLETCH_HAVE_INPUT_CODES 1
#endif
#if __has_include(<linux/input.h>) && __has_include(<dirent.h>)
#include <dirent.h>
#include <linux/input.h>
#define FLETCH_HAVE_FF_RUMBLE 1
#endif
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#endif

#ifndef FLETCH_HAVE_JOYSTICK
#define FLETCH_HAVE_JOYSTICK 0
#endif

#ifndef FLETCH_HAVE_FF_RUMBLE
#define FLETCH_HAVE_FF_RUMBLE 0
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

#include "fletch_linux.h"
#if FLETCH_HAVE_WAYLAND
#include "fletch_xdg_shell.h"
#endif

#define FLETCH_LINUX_EV_CAP 512u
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
#define FLETCH_EV_KEY_REPEAT 14u

#define FLETCH_BACKEND_HEADLESS 0u
#define FLETCH_BACKEND_WAYLAND 1u
#define FLETCH_BACKEND_X11 2u

#define FLETCH_VK_WIN FletchLinuxWindow
#define FLETCH_VK_TYPE(name) FletchLinux##name
#define FLETCH_VK_FN(name) fletch_linux_##name
#define FLETCH_VK_WL_SCALE(win) wl_scale_int(win)
#define FLETCH_VK_IS_ANDROID 0
#define FLETCH_VK_WANT_SC(win, phys) (((win)->vk_surface != VK_NULL_HANDLE && (win)->vk_queue_can_present && vk_has_dev_ext((phys), VK_KHR_SWAPCHAIN_EXTENSION_NAME)) ? 1 : 0)

#define FLETCH_VK_DECL_TYPES
#include "fletch_vk_core.inc"
#undef FLETCH_VK_DECL_TYPES

typedef struct FletchLinuxWindow {
    uint32_t width;
    uint32_t height;
    int32_t frame_open;
    int32_t pending_clear;
    uint8_t clear_rgba[4];
    uint32_t backend; // 0=headless, 1=wayland, 2=x11
    uint32_t vk_device_count;
    uint8_t vk_queue_can_present;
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

    FletchLinuxEvent events[FLETCH_LINUX_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    char drop_paths[32][1024];
    uint32_t drop_head;
    uint32_t drop_tail;
    uint32_t drop_count;
    char ime_preedit[512];
    uint32_t ime_cursor;
    float backing_scale;
    uint32_t cursor_id;
    int32_t cursor_hidden;
    int32_t cursor_user_hidden;
    int32_t cursor_locked;
    int32_t is_fullscreen;

#if FLETCH_HAVE_WAYLAND
    struct wl_display *wl_display;
    struct wl_registry *wl_registry;
    struct wl_compositor *wl_compositor;
    uint32_t wl_compositor_ver;
    struct wl_shm *wl_shm;
    struct wl_surface *wl_surface;
    struct xdg_wm_base *xdg_wm_base;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *xdg_toplevel;
    int32_t xdg_configured;
    struct wl_seat *wl_seat;
    struct wl_keyboard *wl_keyboard;
    struct wl_pointer *wl_pointer;
    struct wl_touch *wl_touch;
    struct wp_cursor_shape_manager_v1 *wl_cursor_shape_mgr;
    struct wp_cursor_shape_device_v1 *wl_cursor_shape_dev;
    void *wl_cursor_lib;
    void *wl_cursor_theme;
    struct wl_surface *wl_cursor_surf;
    uint32_t wl_ptr_enter_serial;
    int32_t wl_ptr_entered;
    int32_t wl_repeat_rate;
    int32_t wl_repeat_delay_ms;
    int32_t wl_rep_active;
    uint32_t wl_rep_key;
    uint32_t wl_rep_cp;
    uint64_t wl_rep_next_ns;
    uint8_t wl_key_down[256];
    struct {
        uint32_t id;
        struct wl_output *obj;
        int32_t scale;
        uint8_t entered;
    } wl_outputs[16];
    struct wl_data_device_manager *wl_dnd_mgr;
    struct wl_data_device *wl_dnd_dev;
    struct wl_data_offer *wl_dnd_offer;
    int32_t wl_dnd_has_uri;
    uint32_t wl_dnd_action;
    struct FletchWlOfferState *wl_offers;
    struct zwp_text_input_manager_v3 *wl_ti_mgr;
    struct zwp_text_input_v3 *wl_ti;
    struct zwp_pointer_constraints_v1 *wl_pc_mgr;
    struct zwp_locked_pointer_v1 *wl_locked_ptr;
    struct zwp_relative_pointer_manager_v1 *wl_rpm_mgr;
    struct zwp_relative_pointer_v1 *wl_rel_ptr;
    uint32_t wl_ptr_ver;
    int32_t wl_axis_v_disc;
    int32_t wl_axis_h_disc;
    float wl_axis_v_val;
    float wl_axis_h_val;
    int32_t wl_axis_v_seen;
    int32_t wl_axis_h_seen;
    char wl_ti_preedit_pend[512];
    uint32_t wl_ti_cursor_pend;
    char wl_ti_commit_pend[512];
    int32_t wl_ti_preedit_dirty;
    int32_t wl_ti_commit_dirty;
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
    Atom x11_xdnd_aware;
    Atom x11_xdnd_enter;
    Atom x11_xdnd_position;
    Atom x11_xdnd_status;
    Atom x11_xdnd_drop;
    Atom x11_xdnd_finished;
    Atom x11_xdnd_leave;
    Atom x11_xdnd_type_list;
    Atom x11_xdnd_selection;
    Atom x11_xdnd_action_copy;
    Atom x11_uri_list;
    Atom x11_prop_target;
    Atom x11_net_wm_name;
    Atom x11_utf8_string;
    Atom x11_net_wm_state;
    Atom x11_net_wm_state_fullscreen;
    Window x11_xdnd_source;
    int32_t x11_xdnd_accept;
    int32_t x11_xkb_detectable;
    int32_t x11_warping;
    int x11_warp_ignore_x;
    int x11_warp_ignore_y;
    uint8_t x11_key_down[256];
    XIM x11_xim;
    XIC x11_xic;
    Cursor x11_blank_cursor;
    Cursor x11_cursors[11];
    uint8_t x11_cursors_loaded[11];
#endif

#if FLETCH_HAVE_VULKAN
    VkInstance vk_instance;
    VkSurfaceKHR vk_surface;
#endif
    FLETCH_VK_WINDOW_FIELDS
#if FLETCH_HAVE_JOYSTICK
    int js_fds[4];
    int js_ev_fds[4];
    int js_ff_id[4];
    uint8_t js_ff_active[4];
    uint64_t js_ff_end_ns[4];
    uint64_t js_next_probe_ns[4];
    FletchLinuxGamepad js_state[4];
    uint8_t js_axes_count[4];
    uint8_t js_axmap[4][64];
    uint8_t js_btn_count[4];
    uint16_t js_btnmap[4][128];
#endif
} FletchLinuxWindow;

typedef struct FletchLinuxAudio {
    pthread_t worker;
    pthread_t pull_worker;
    int worker_started;
    _Atomic int32_t pull_started;
    _Atomic int32_t stop_req;
    _Atomic int32_t audio_live;
    _Atomic uint32_t pa_latency_frames;
    FletchSpscRing spsc;
    uint32_t sample_rate;
    uint32_t target_fill;
    int32_t headless;
    _Atomic int32_t had_live;
    uint64_t pull_ctx;
    fletch_audio_pull_cb_t pull_cb;
#if FLETCH_HAVE_PULSE
    pa_simple *pa;
#endif
#if FLETCH_HAVE_ALSA
    snd_pcm_t *alsa;
#endif
} FletchLinuxAudio;

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11
static void linux_push_event(
    FletchLinuxWindow *win,
    uint32_t kind,
    uint32_t code,
    float a,
    float b
) {
    if (win == NULL || win->ev_count >= FLETCH_LINUX_EV_CAP) {
        return;
    }
    FletchLinuxEvent ev = { .kind = kind, .code = code, .a = a, .b = b };
    win->events[win->ev_tail] = ev;
    win->ev_tail = (win->ev_tail + 1u) % FLETCH_LINUX_EV_CAP;
    win->ev_count += 1u;
}

static uint32_t linux_non_empty_env(const char *name) {
    const char *v = getenv(name);
    return (v != NULL && v[0] != '\0') ? 1u : 0u;
}
#endif

#if FLETCH_HAVE_VK_RENDER
static uint32_t wl_scale_int(const FletchLinuxWindow *win) {
    if (win != NULL && win->backend == FLETCH_BACKEND_WAYLAND && win->backing_scale >= 1.5f) {
        uint32_t s = (uint32_t)(win->backing_scale + 0.5f);
        if (s > 4u) s = 4u;
        return s > 0u ? s : 1u;
    }
    return 1u;
}
#endif

static size_t linux_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes) {
    size_t n = total_len < max_bytes ? total_len : max_bytes;
    if (n < total_len && n > 0u) {
        size_t back = n;
        while (back > 0u && (((uint8_t)s[back]) & 0xC0u) == 0x80u) {
            back -= 1u;
        }
        if (back < n) {
            uint8_t lead = (uint8_t)s[back];
            size_t need = 1u;
            if ((lead & 0xE0u) == 0xC0u) need = 2u;
            else if ((lead & 0xF0u) == 0xE0u) need = 3u;
            else if ((lead & 0xF8u) == 0xF0u) need = 4u;
            if (back + need > n) {
                n = back;
            }
        }
    }
    return n;
}

static uint32_t linux_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

#if FLETCH_HAVE_WAYLAND || FLETCH_HAVE_X11
static uint32_t linux_decode_utf8_one(const uint8_t *s, size_t n, size_t *pos) {
    if (*pos >= n) return 0u;
    uint8_t b0 = s[*pos];
    if (b0 < 0x80u) { *pos += 1u; return (uint32_t)b0; }
    if ((b0 & 0xE0u) == 0xC0u && *pos + 1u < n) {
        uint8_t b1 = s[*pos + 1u];
        if ((b1 & 0xC0u) == 0x80u) {
            *pos += 2u;
            uint32_t cp = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(b1 & 0x3Fu);
            return cp >= 0x80u ? cp : 0u;
        }
    } else if ((b0 & 0xF0u) == 0xE0u && *pos + 2u < n) {
        uint8_t b1 = s[*pos + 1u], b2 = s[*pos + 2u];
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            *pos += 3u;
            uint32_t cp = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(b1 & 0x3Fu) << 6) | (uint32_t)(b2 & 0x3Fu);
            return (cp >= 0x800u && (cp < 0xD800u || cp > 0xDFFFu)) ? cp : 0u;
        }
    } else if ((b0 & 0xF8u) == 0xF0u && *pos + 3u < n) {
        uint8_t b1 = s[*pos + 1u], b2 = s[*pos + 2u], b3 = s[*pos + 3u];
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            *pos += 4u;
            uint32_t cp = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(b1 & 0x3Fu) << 12) |
                          ((uint32_t)(b2 & 0x3Fu) << 6) | (uint32_t)(b3 & 0x3Fu);
            return (cp >= 0x10000u && cp <= 0x10FFFFu) ? cp : 0u;
        }
    }
    *pos += 1u;
    return 0u;
}

#if FLETCH_HAVE_X11
static size_t linux_utf8_byte_to_char(const char *s, size_t byte_len, size_t byte_off) {
    size_t lim = byte_off < byte_len ? byte_off : byte_len;
    size_t chars = 0u;
    size_t i = 0u;
    while (i < lim) {
        if ((((uint8_t)s[i]) & 0xC0u) != 0x80u) chars += 1u;
        i += 1u;
    }
    return chars;
}

static size_t linux_utf8_char_to_byte(const char *s, size_t byte_len, size_t char_idx) {
    size_t chars = 0u;
    size_t i = 0u;
    while (i < byte_len) {
        if ((((uint8_t)s[i]) & 0xC0u) != 0x80u) {
            if (chars == char_idx) return i;
            chars += 1u;
        }
        i += 1u;
    }
    return byte_len;
}
#endif

static void linux_push_utf8_chars(FletchLinuxWindow *win, const char *utf8, size_t len) {
    size_t pos = 0u;
    while (pos < len) {
        uint32_t cp = linux_decode_utf8_one((const uint8_t *)utf8, len, &pos);
        if (cp >= 32u && cp != 0x7Fu) {
            linux_push_event(win, FLETCH_EV_CHAR, cp, 0.0f, 0.0f);
        }
    }
}

static void linux_queue_uri_list_drops(FletchLinuxWindow *win, const uint8_t *raw, size_t raw_len) {
    uint8_t decoded[8192];
    int32_t dlen = fletch_linux_decode_uri_list(raw, raw_len, decoded, sizeof(decoded) - 1u);
    if (dlen <= 0) return;
    decoded[dlen] = '\0';
    char *line = (char *)decoded;
    while (*line != '\0' && win->drop_count < 32u) {
        char *nl = strchr(line, '\n');
        if (nl != NULL) *nl = '\0';
        size_t ll = strnlen(line, 1023u);
        if (ll > 0u) {
            memcpy(win->drop_paths[win->drop_tail], line, ll);
            win->drop_paths[win->drop_tail][ll] = '\0';
            win->drop_tail = (win->drop_tail + 1u) % 32u;
            win->drop_count += 1u;
        }
        if (nl == NULL) break;
        line = nl + 1;
    }
}
#endif

#if FLETCH_HAVE_WAYLAND
struct fletch_wl_cursor_image {
    uint32_t width;
    uint32_t height;
    uint32_t hotspot_x;
    uint32_t hotspot_y;
    uint32_t delay;
};
struct fletch_wl_cursor {
    unsigned int image_count;
    struct fletch_wl_cursor_image **images;
    char *name;
};
typedef void *(*fletch_wl_cursor_theme_load_fn)(const char *name, int size, struct wl_shm *shm);
typedef void (*fletch_wl_cursor_theme_destroy_fn)(void *theme);
typedef struct fletch_wl_cursor *(*fletch_wl_cursor_theme_get_fn)(void *theme, const char *name);
typedef struct wl_buffer *(*fletch_wl_cursor_img_buf_fn)(struct fletch_wl_cursor_image *image);

static uint32_t wl_cursor_shape_from_id(uint32_t cid) {
    switch (cid) {
        case 1u: return 4u;   /* pointer */
        case 2u: return 9u;   /* text */
        case 3u: return 8u;   /* crosshair */
        case 4u: return 26u;  /* ew_resize */
        case 5u: return 27u;  /* ns_resize */
        case 6u: return 28u;  /* nesw_resize */
        case 7u: return 29u;  /* nwse_resize */
        case 8u: return 16u;  /* grab */
        case 9u: return 17u;  /* grabbing */
        case 10u: return 15u; /* not_allowed */
        default: return 1u;   /* default */
    }
}

static const char *wl_cursor_name_from_id(uint32_t cid) {
    switch (cid) {
        case 1u: return "pointer";
        case 2u: return "text";
        case 3u: return "crosshair";
        case 4u: return "ew-resize";
        case 5u: return "ns-resize";
        case 6u: return "nesw-resize";
        case 7u: return "nwse-resize";
        case 8u: return "grab";
        case 9u: return "grabbing";
        case 10u: return "not-allowed";
        default: return "left_ptr";
    }
}

static void wl_apply_cursor(FletchLinuxWindow *win) {
    if (win == NULL || win->wl_pointer == NULL || !win->wl_ptr_entered) return;
    if (win->cursor_hidden) {
        wl_pointer_set_cursor(win->wl_pointer, win->wl_ptr_enter_serial, NULL, 0, 0);
        return;
    }
    if (win->wl_cursor_shape_dev != NULL) {
        fletch_wp_cursor_shape_dev_set_shape(
            win->wl_cursor_shape_dev,
            win->wl_ptr_enter_serial,
            wl_cursor_shape_from_id(win->cursor_id)
        );
        return;
    }
    if (win->wl_shm == NULL || win->wl_compositor == NULL) return;
    if (win->wl_cursor_lib == NULL) {
        win->wl_cursor_lib = dlopen("libwayland-cursor.so.0", RTLD_LAZY | RTLD_LOCAL);
    }
    if (win->wl_cursor_lib == NULL) return;
    union { void *p; fletch_wl_cursor_theme_load_fn fn; } u_load;
    union { void *p; fletch_wl_cursor_theme_get_fn fn; } u_get;
    union { void *p; fletch_wl_cursor_img_buf_fn fn; } u_buf;
    u_load.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_load");
    u_get.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_get_cursor");
    u_buf.p = dlsym(win->wl_cursor_lib, "wl_cursor_image_get_buffer");
    if (u_load.fn == NULL || u_get.fn == NULL || u_buf.fn == NULL) return;
    int32_t sc = (int32_t)(win->backing_scale >= 1.0f ? win->backing_scale : 1.0f);
    if (sc < 1) sc = 1;
    int32_t c_sc = (win->wl_compositor_ver >= 3u && sc > 1) ? sc : 1;
    if (win->wl_cursor_theme == NULL) {
        win->wl_cursor_theme = u_load.fn(NULL, 24 * c_sc, win->wl_shm);
    }
    if (win->wl_cursor_surf == NULL) {
        win->wl_cursor_surf = wl_compositor_create_surface(win->wl_compositor);
    }
    if (win->wl_cursor_theme == NULL || win->wl_cursor_surf == NULL) return;
    struct fletch_wl_cursor *cur = u_get.fn(win->wl_cursor_theme, wl_cursor_name_from_id(win->cursor_id));
    if (cur == NULL) cur = u_get.fn(win->wl_cursor_theme, "left_ptr");
    if (cur == NULL || cur->image_count == 0u || cur->images == NULL || cur->images[0] == NULL) return;
    struct fletch_wl_cursor_image *img = cur->images[0];
    struct wl_buffer *buf = u_buf.fn(img);
    if (buf == NULL) return;
    if (win->wl_compositor_ver >= 3u) {
        wl_surface_set_buffer_scale(win->wl_cursor_surf, c_sc);
    }
    wl_surface_attach(win->wl_cursor_surf, buf, 0, 0);
    wl_surface_damage(win->wl_cursor_surf, 0, 0, (int32_t)img->width, (int32_t)img->height);
    wl_surface_commit(win->wl_cursor_surf);
    wl_pointer_set_cursor(win->wl_pointer, win->wl_ptr_enter_serial, win->wl_cursor_surf,
        (int32_t)(img->hotspot_x / (uint32_t)c_sc), (int32_t)(img->hotspot_y / (uint32_t)c_sc));
}

static void wl_kb_keymap(
    void *data,
    struct wl_keyboard *kb,
    uint32_t format,
    int32_t fd,
    uint32_t size
) {
    (void)kb;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
#if FLETCH_HAVE_XKB
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && fd >= 0 && size > 0u) {
        if (win->xkb_ctx == NULL) {
            win->xkb_ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
        }
        char *map = (char *)mmap(NULL, (size_t)size, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED) {
            if (win->xkb_ctx != NULL && map[(size_t)size - 1u] == '\0') {
                struct xkb_keymap *km = xkb_keymap_new_from_string(
                    win->xkb_ctx,
                    map,
                    XKB_KEYMAP_FORMAT_TEXT_V1,
                    XKB_KEYMAP_COMPILE_NO_FLAGS
                );
                if (km != NULL) {
                    if (win->xkb_state != NULL) xkb_state_unref(win->xkb_state);
                    if (win->xkb_keymap != NULL) xkb_keymap_unref(win->xkb_keymap);
                    win->xkb_keymap = km;
                    win->xkb_state = xkb_state_new(km);
                }
            }
            (void)munmap(map, (size_t)size);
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
    (void)kb; (void)serial; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || keys == NULL || keys->data == NULL) return;
    const uint32_t *arr = (const uint32_t *)keys->data;
    size_t count = keys->size / sizeof(uint32_t);
    for (size_t i = 0u; i < count; i++) {
        uint32_t k = arr[i];
        if (k < 256u && !win->wl_key_down[k]) {
            win->wl_key_down[k] = 1u;
            linux_push_event(win, FLETCH_EV_KEY_DOWN, k, 0.0f, 0.0f);
        }
    }
}

static void linux_stop_all_rumble(FletchLinuxWindow *win);

static void wl_kb_leave(
    void *data,
    struct wl_keyboard *kb,
    uint32_t serial,
    struct wl_surface *surface
) {
    (void)kb; (void)serial; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) {
        for (uint32_t k = 0u; k < 256u; k++) {
            if (win->wl_key_down[k]) {
                win->wl_key_down[k] = 0u;
                linux_push_event(win, FLETCH_EV_KEY_UP, k, 0.0f, 0.0f);
            }
        }
        win->wl_rep_active = 0;
        linux_stop_all_rumble(win);
    }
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (key < 256u) win->wl_key_down[key] = (state != 0u) ? 1u : 0u;
    linux_push_event(win, state != 0u ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP, key, 0.0f, 0.0f);
    if (state == 0u) {
        if (win->wl_rep_active && win->wl_rep_key == key) win->wl_rep_active = 0;
        return;
    }
    uint32_t out_cp = 0u;
#if FLETCH_HAVE_XKB
    int suppressed = 0;
    if (win->xkb_state != NULL) {
        if (xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0 ||
            xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_LOGO, XKB_STATE_MODS_EFFECTIVE) > 0 ||
            xkb_state_mod_name_is_active(win->xkb_state, XKB_MOD_NAME_ALT, XKB_STATE_MODS_EFFECTIVE) > 0) {
            suppressed = 1;
        }
        uint32_t cp = xkb_state_key_get_utf32(win->xkb_state, key + 8u);
        if (!suppressed && cp >= 32u && cp != 0x7Fu) {
            out_cp = cp;
            linux_push_event(win, FLETCH_EV_CHAR, cp, 0.0f, 0.0f);
        }
    }
    int can_repeat = (win->xkb_keymap == NULL) || xkb_keymap_key_repeats(win->xkb_keymap, key + 8u);
#else
    int can_repeat = 1;
#endif
    int32_t rate = win->wl_repeat_rate > 0 ? win->wl_repeat_rate : (win->wl_repeat_rate == 0 ? 25 : 0);
    int32_t delay_ms = win->wl_repeat_delay_ms > 0 ? win->wl_repeat_delay_ms : 600;
    if (can_repeat && rate > 0) {
        win->wl_rep_active = 1;
        win->wl_rep_key = key;
        win->wl_rep_cp = out_cp;
        win->wl_rep_next_ns = fletch_linux_now_ns() + (uint64_t)delay_ms * 1000000ull;
    } else {
        win->wl_rep_active = 0;
    }
}

static void wl_kb_repeat_info(void *data, struct wl_keyboard *kb, int32_t rate, int32_t delay) {
    (void)kb;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    win->wl_repeat_rate = (rate == 0) ? -1 : rate;
    win->wl_repeat_delay_ms = delay > 0 ? delay : 600;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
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
    .repeat_info = wl_kb_repeat_info,
};

static void wl_ptr_enter(
    void *data,
    struct wl_pointer *ptr,
    uint32_t serial,
    struct wl_surface *surface,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    win->wl_ptr_enter_serial = serial;
    win->wl_ptr_entered = 1;
    wl_apply_cursor(win);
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
    (void)ptr; (void)serial; (void)surface;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) win->wl_ptr_entered = 0;
}

static void wl_ptr_motion(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    wl_fixed_t sx,
    wl_fixed_t sy
) {
    (void)ptr; (void)time_ms;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || win->cursor_locked) return;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    uint32_t code = button;
    if (button == 0x110u) code = 0u;
    else if (button == 0x111u) code = 1u;
    else if (button == 0x112u) code = 2u;
    else if (button == 0x113u) code = 3u;
    else if (button == 0x114u) code = 4u;
    linux_push_event(
        win,
        state != 0u ? FLETCH_EV_MOUSE_DOWN : FLETCH_EV_MOUSE_UP,
        code,
        0.0f,
        0.0f
    );
}

static void wl_locked_ptr_locked(void *d, struct zwp_locked_pointer_v1 *lp) { (void)d; (void)lp; }
static void wl_locked_ptr_unlocked(void *d, struct zwp_locked_pointer_v1 *lp) { (void)d; (void)lp; }
static const struct zwp_locked_pointer_v1_listener k_wl_locked_ptr_listener = {
    .locked = wl_locked_ptr_locked,
    .unlocked = wl_locked_ptr_unlocked,
};

static void wl_rel_ptr_motion(
    void *data,
    struct zwp_relative_pointer_v1 *rp,
    uint32_t utime_hi,
    uint32_t utime_lo,
    wl_fixed_t dx,
    wl_fixed_t dy,
    wl_fixed_t dx_unaccel,
    wl_fixed_t dy_unaccel
) {
    (void)rp; (void)utime_hi; (void)utime_lo; (void)dx; (void)dy;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || !win->cursor_locked) return;
    linux_push_event(win, FLETCH_EV_MOUSE_MOVE, 1u, (float)wl_fixed_to_double(dx_unaccel), (float)wl_fixed_to_double(dy_unaccel));
}

static const struct zwp_relative_pointer_v1_listener k_wl_rel_ptr_listener = {
    .relative_motion = wl_rel_ptr_motion,
};

static void wl_sync_pointer_lock(FletchLinuxWindow *win) {
    if (win == NULL || win->backend != FLETCH_BACKEND_WAYLAND) return;
    if (win->cursor_locked && win->wl_pointer != NULL && win->wl_surface != NULL) {
        if (win->wl_pc_mgr != NULL && win->wl_locked_ptr == NULL) {
            win->wl_locked_ptr = fletch_zwp_pc_lock_pointer(win->wl_pc_mgr, win->wl_surface, win->wl_pointer, NULL, 2u);
            if (win->wl_locked_ptr != NULL) {
                (void)fletch_zwp_lp_add_listener(win->wl_locked_ptr, &k_wl_locked_ptr_listener, win);
            }
        }
        if (win->wl_rpm_mgr != NULL && win->wl_rel_ptr == NULL) {
            win->wl_rel_ptr = fletch_zwp_rpm_get_relative_pointer(win->wl_rpm_mgr, win->wl_pointer);
            if (win->wl_rel_ptr != NULL) {
                (void)fletch_zwp_rp_add_listener(win->wl_rel_ptr, &k_wl_rel_ptr_listener, win);
            }
        }
    } else {
        if (win->wl_rel_ptr != NULL) { fletch_zwp_rp_destroy(win->wl_rel_ptr); win->wl_rel_ptr = NULL; }
        if (win->wl_locked_ptr != NULL) { fletch_zwp_lp_destroy(win->wl_locked_ptr); win->wl_locked_ptr = NULL; }
    }
    if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
}

static void wl_ptr_axis(
    void *data,
    struct wl_pointer *ptr,
    uint32_t time_ms,
    uint32_t axis,
    wl_fixed_t value
) {
    (void)ptr; (void)time_ms;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    float v = (float)wl_fixed_to_double(value);
    if (win->wl_ptr_ver < 5u) {
        float norm = v / 15.0f;
        if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
            linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -norm);
        } else {
            linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, norm, 0.0f);
        }
        return;
    }
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        win->wl_axis_v_val += v;
        win->wl_axis_v_seen = 1;
    } else {
        win->wl_axis_h_val += v;
        win->wl_axis_h_seen = 1;
    }
}

static void wl_ptr_frame(void *data, struct wl_pointer *p) {
    (void)p;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (win->wl_axis_v_seen || win->wl_axis_v_disc != 0) {
        float dy = (win->wl_axis_v_disc != 0) ? -(float)win->wl_axis_v_disc : -(win->wl_axis_v_val / 15.0f);
        if (dy != 0.0f) linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, dy);
        win->wl_axis_v_disc = 0;
        win->wl_axis_v_val = 0.0f;
        win->wl_axis_v_seen = 0;
    }
    if (win->wl_axis_h_seen || win->wl_axis_h_disc != 0) {
        float dx = (win->wl_axis_h_disc != 0) ? (float)win->wl_axis_h_disc : (win->wl_axis_h_val / 15.0f);
        if (dx != 0.0f) linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, dx, 0.0f);
        win->wl_axis_h_disc = 0;
        win->wl_axis_h_val = 0.0f;
        win->wl_axis_h_seen = 0;
    }
}

static void wl_ptr_axis_source(void *d, struct wl_pointer *p, uint32_t s) { (void)d; (void)p; (void)s; }
static void wl_ptr_axis_stop(void *d, struct wl_pointer *p, uint32_t t, uint32_t a) { (void)d; (void)p; (void)t; (void)a; }
static void wl_ptr_axis_discrete(void *data, struct wl_pointer *p, uint32_t axis, int32_t discrete) {
    (void)p;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
        win->wl_axis_v_disc += discrete;
    } else {
        win->wl_axis_h_disc += discrete;
    }
}

static const struct wl_pointer_listener k_wl_ptr_listener = {
    .enter = wl_ptr_enter,
    .leave = wl_ptr_leave,
    .motion = wl_ptr_motion,
    .button = wl_ptr_button,
    .axis = wl_ptr_axis,
    .frame = wl_ptr_frame,
    .axis_source = wl_ptr_axis_source,
    .axis_stop = wl_ptr_axis_stop,
    .axis_discrete = wl_ptr_axis_discrete,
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    linux_push_event(win, FLETCH_EV_TOUCH_MOVE, (uint32_t)id, (float)wl_fixed_to_double(x), (float)wl_fixed_to_double(y));
}

static void wl_touch_frame(void *data, struct wl_touch *touch) {
    (void)data; (void)touch;
}

static void wl_touch_cancel(void *data, struct wl_touch *touch) {
    (void)touch;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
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
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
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
    (void)tl;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (states != NULL) {
        int32_t fs = 0;
        uint32_t *st;
        wl_array_for_each(st, states) {
            if (*st == 2u) { fs = 1; break; }
        }
        win->is_fullscreen = fs;
    }
    if (width > 0 && height > 0 && ((uint32_t)width != win->width || (uint32_t)height != win->height)) {
        win->width = (uint32_t)width;
        win->height = (uint32_t)height;
#if FLETCH_HAVE_VK_RENDER
        win->vk_sc_dirty = 1;
#endif
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)width, (float)height);
    }
}

static void xdg_toplevel_close_cb(void *data, struct xdg_toplevel *tl) {
    (void)tl;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
}

static const struct xdg_toplevel_listener k_xdg_toplevel_listener = {
    .configure = xdg_toplevel_configure_cb,
    .close = xdg_toplevel_close_cb,
};

static void wl_recompute_scale(FletchLinuxWindow *win) {
    if (win == NULL) return;
    int32_t max_s = 1;
    int any = 0;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].entered) {
            any = 1;
            if (win->wl_outputs[i].scale > max_s) max_s = win->wl_outputs[i].scale;
        }
    }
    if (!any) {
        for (int i = 0; i < 16; i++) {
            if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].scale > max_s) {
                max_s = win->wl_outputs[i].scale;
            }
        }
    }
    if (max_s < 1) max_s = 1;
    if (max_s > 4) max_s = 4;
    float new_sc = (float)max_s;
    int changed = (fabsf(new_sc - win->backing_scale) > 0.01f);
    win->backing_scale = new_sc;
    if (win->wl_surface != NULL && win->wl_compositor_ver >= 3u) {
        wl_surface_set_buffer_scale(win->wl_surface, max_s);
    }
    if (changed) {
#if FLETCH_HAVE_VK_RENDER
        win->vk_sc_dirty = 1;
#endif
        linux_push_event(win, FLETCH_EV_RESIZE, 0u, (float)win->width, (float)win->height);
    }
}

static void wl_surf_enter(void *data, struct wl_surface *surf, struct wl_output *out) {
    (void)surf;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == out) {
            win->wl_outputs[i].entered = 1u;
            break;
        }
    }
    wl_recompute_scale(win);
}

static void wl_surf_leave(void *data, struct wl_surface *surf, struct wl_output *out) {
    (void)surf;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == out) {
            win->wl_outputs[i].entered = 0u;
            break;
        }
    }
    wl_recompute_scale(win);
}

static const struct wl_surface_listener k_wl_surf_listener = {
    .enter = wl_surf_enter,
    .leave = wl_surf_leave,
};

typedef struct FletchWlOfferState {
    FletchLinuxWindow *win;
    struct wl_data_offer *offer;
    int32_t has_uri;
    uint32_t negotiated_action;
    struct FletchWlOfferState *next;
} FletchWlOfferState;

static FletchWlOfferState *wl_find_offer_state(FletchLinuxWindow *win, struct wl_data_offer *offer, FletchWlOfferState ***out_prev) {
    FletchWlOfferState **pp = &win->wl_offers;
    while (*pp != NULL) {
        if ((*pp)->offer == offer) {
            if (out_prev != NULL) *out_prev = pp;
            return *pp;
        }
        pp = &(*pp)->next;
    }
    if (out_prev != NULL) *out_prev = NULL;
    return NULL;
}

static void wl_destroy_tracked_offer(FletchLinuxWindow *win, struct wl_data_offer *offer) {
    if (win == NULL || offer == NULL) return;
    FletchWlOfferState **pp = NULL;
    FletchWlOfferState *st = wl_find_offer_state(win, offer, &pp);
    if (st != NULL && pp != NULL) {
        *pp = st->next;
        free(st);
    }
    wl_data_offer_destroy(offer);
}

static void wl_offer_offer(void *data, struct wl_data_offer *offer, const char *mime) {
    (void)offer;
    FletchWlOfferState *st = (FletchWlOfferState *)data;
    if (st != NULL && mime != NULL && strcmp(mime, "text/uri-list") == 0) {
        st->has_uri = 1;
    }
}
static void wl_offer_source_actions(void *d, struct wl_data_offer *o, uint32_t a) { (void)d; (void)o; (void)a; }
static void wl_offer_action(void *d, struct wl_data_offer *o, uint32_t a) {
    FletchWlOfferState *st = (FletchWlOfferState *)d;
    if (st != NULL) {
        st->negotiated_action = a;
        if (st->win != NULL && st->win->wl_dnd_offer == o) {
            st->win->wl_dnd_action = a;
        }
    }
}
static const struct wl_data_offer_listener k_wl_offer_listener = {
    .offer = wl_offer_offer,
    .source_actions = wl_offer_source_actions,
    .action = wl_offer_action,
};

static void wl_dnd_data_offer(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || offer == NULL) return;
    FletchWlOfferState *st = (FletchWlOfferState *)calloc(1u, sizeof(FletchWlOfferState));
    if (st == NULL) {
        wl_data_offer_destroy(offer);
        return;
    }
    st->win = win;
    st->offer = offer;
    st->has_uri = 0;
    st->next = win->wl_offers;
    win->wl_offers = st;
    wl_data_offer_add_listener(offer, &k_wl_offer_listener, st);
}
static void wl_dnd_enter(void *data, struct wl_data_device *dev, uint32_t serial, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *offer) {
    (void)dev; (void)s; (void)x; (void)y;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (win->wl_dnd_offer != NULL && win->wl_dnd_offer != offer) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
    }
    win->wl_dnd_offer = offer;
    FletchWlOfferState *st = (offer != NULL) ? wl_find_offer_state(win, offer, NULL) : NULL;
    win->wl_dnd_has_uri = (st != NULL) ? st->has_uri : 0;
    win->wl_dnd_action = (st != NULL) ? st->negotiated_action : 0u;
    if (offer != NULL && win->wl_dnd_has_uri) {
        wl_data_offer_accept(offer, serial, "text/uri-list");
        if (wl_data_offer_get_version(offer) >= 3u) {
            wl_data_offer_set_actions(offer, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
        }
    } else if (offer != NULL) {
        wl_data_offer_accept(offer, serial, NULL);
    }
}
static void wl_dnd_leave(void *data, struct wl_data_device *dev) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win->wl_dnd_offer != NULL) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
        win->wl_dnd_offer = NULL;
    }
    win->wl_dnd_has_uri = 0;
    win->wl_dnd_action = 0u;
}
static void wl_dnd_motion(void *data, struct wl_data_device *dev, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
    (void)data; (void)dev; (void)t; (void)x; (void)y;
}
static void wl_dnd_drop(void *data, struct wl_data_device *dev) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win->wl_dnd_offer != NULL && win->wl_dnd_has_uri) {
        size_t received_total = 0u;
        int pfd[2];
        if (pipe(pfd) == 0) {
            (void)fcntl(pfd[0], F_SETFL, O_NONBLOCK);
            wl_data_offer_receive(win->wl_dnd_offer, "text/uri-list", pfd[1]);
            (void)close(pfd[1]);
            (void)wl_display_flush(win->wl_display);
            size_t cap = 4096u;
            const size_t max_cap = 262144u;
            uint8_t *buf = malloc(cap);
            size_t total = 0u;
            if (buf != NULL) {
                struct timespec t0, now;
                (void)clock_gettime(CLOCK_MONOTONIC, &t0);
                int64_t deadline_ns = (int64_t)t0.tv_sec * 1000000000LL + (int64_t)t0.tv_nsec + 250000000LL;
                struct pollfd pf = { .fd = pfd[0], .events = POLLIN, .revents = 0 };
                int eintr = 0;
                for (;;) {
                    if (total >= cap - 1u) {
                        if (cap >= max_cap) break;
                        size_t next_cap = cap * 2u;
                        if (next_cap > max_cap) next_cap = max_cap;
                        uint8_t *nbuf = realloc(buf, next_cap);
                        if (nbuf == NULL) break;
                        buf = nbuf;
                        cap = next_cap;
                    }
                    (void)clock_gettime(CLOCK_MONOTONIC, &now);
                    int64_t rem_ns = deadline_ns - ((int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec);
                    if (rem_ns <= 0) break;
                    int wait_ms = (int)(rem_ns / 1000000LL);
                    if (wait_ms <= 0) wait_ms = 1;
                    if (wait_ms > 20) wait_ms = 20;
                    int pr = poll(&pf, 1, wait_ms);
                    if (pr < 0 && errno == EINTR) {
                        if (++eintr > 32) break;
                        continue;
                    }
                    if (pr < 0) break;
                    if (pr == 0) continue;
                    ssize_t r = read(pfd[0], buf + total, cap - 1u - total);
                    if (r < 0 && errno == EINTR) {
                        if (++eintr > 32) break;
                        continue;
                    }
                    if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) continue;
                    if (r <= 0) break;
                    total += (size_t)r;
                }
            }
            (void)close(pfd[0]);
            if (buf != NULL) {
                received_total = total;
                if (total > 0u) linux_queue_uri_list_drops(win, buf, total);
                free(buf);
            }
        }
        if (wl_data_offer_get_version(win->wl_dnd_offer) >= 3u &&
            win->wl_dnd_action != 0u && received_total > 0u) {
            wl_data_offer_finish(win->wl_dnd_offer);
        }
    }
    if (win->wl_dnd_offer != NULL) {
        wl_destroy_tracked_offer(win, win->wl_dnd_offer);
        win->wl_dnd_offer = NULL;
    }
    win->wl_dnd_has_uri = 0;
    win->wl_dnd_action = 0u;
}
static void wl_dnd_selection(void *data, struct wl_data_device *dev, struct wl_data_offer *offer) {
    (void)dev;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL && offer != NULL && offer != win->wl_dnd_offer) {
        wl_destroy_tracked_offer(win, offer);
    }
}
static const struct wl_data_device_listener k_wl_dnd_listener = {
    .data_offer = wl_dnd_data_offer,
    .enter = wl_dnd_enter,
    .leave = wl_dnd_leave,
    .motion = wl_dnd_motion,
    .drop = wl_dnd_drop,
    .selection = wl_dnd_selection,
};

static void wl_ti_enter(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *s) {
    (void)s;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL && ti != NULL) { fletch_zwp_ti_enable(ti); fletch_zwp_ti_commit(ti); }
}
static void wl_ti_leave(void *data, struct zwp_text_input_v3 *ti, struct wl_surface *s) {
    (void)s;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win != NULL) {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
        win->wl_ti_preedit_dirty = 0;
        win->wl_ti_commit_dirty = 0;
    }
    if (ti != NULL) { fletch_zwp_ti_disable(ti); fletch_zwp_ti_commit(ti); }
}
static void wl_ti_preedit(void *data, struct zwp_text_input_v3 *ti, const char *text, int32_t cb, int32_t ce) {
    (void)ti; (void)ce;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (text != NULL && text[0] != '\0') {
        size_t total = strlen(text);
        size_t n = linux_utf8_trunc_len(text, total, 511u);
        memcpy(win->wl_ti_preedit_pend, text, n);
        win->wl_ti_preedit_pend[n] = '\0';
        size_t raw_cur = cb >= 0 ? (size_t)cb : n;
        win->wl_ti_cursor_pend = linux_utf8_snap_cursor(win->wl_ti_preedit_pend, n, raw_cur);
    } else {
        win->wl_ti_preedit_pend[0] = '\0';
        win->wl_ti_cursor_pend = 0u;
    }
    win->wl_ti_preedit_dirty = 1;
}
static void wl_ti_commit_str(void *data, struct zwp_text_input_v3 *ti, const char *text) {
    (void)ti;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (text != NULL && text[0] != '\0') {
        size_t total = strlen(text);
        size_t n = linux_utf8_trunc_len(text, total, 511u);
        memcpy(win->wl_ti_commit_pend, text, n);
        win->wl_ti_commit_pend[n] = '\0';
    } else {
        win->wl_ti_commit_pend[0] = '\0';
    }
    win->wl_ti_commit_dirty = 1;
}
static void wl_ti_del_surr(void *d, struct zwp_text_input_v3 *t, uint32_t b, uint32_t a) { (void)d; (void)t; (void)b; (void)a; }
static void wl_ti_done(void *data, struct zwp_text_input_v3 *ti, uint32_t serial) {
    (void)ti; (void)serial;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    if (win->wl_ti_preedit_dirty) {
        memcpy(win->ime_preedit, win->wl_ti_preedit_pend, 512u);
        win->ime_cursor = win->wl_ti_cursor_pend;
        win->wl_ti_preedit_dirty = 0;
    } else {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
    }
    if (win->wl_ti_commit_dirty) {
        size_t cl = strnlen(win->wl_ti_commit_pend, 511u);
        if (cl > 0u) linux_push_utf8_chars(win, win->wl_ti_commit_pend, cl);
        win->wl_ti_commit_pend[0] = '\0';
        win->wl_ti_commit_dirty = 0;
    }
}
static const struct zwp_text_input_v3_listener k_wl_ti_listener = {
    .enter = wl_ti_enter,
    .leave = wl_ti_leave,
    .preedit_string = wl_ti_preedit,
    .commit_string = wl_ti_commit_str,
    .delete_surrounding_text = wl_ti_del_surr,
    .done = wl_ti_done,
};

static void wl_seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) != 0u && win->wl_keyboard == NULL) {
        win->wl_keyboard = wl_seat_get_keyboard(seat);
        if (win->wl_keyboard != NULL) {
            wl_keyboard_add_listener(win->wl_keyboard, &k_wl_kb_listener, win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) == 0u && win->wl_keyboard != NULL) {
        for (uint32_t k = 0u; k < 256u; k++) {
            if (win->wl_key_down[k]) {
                win->wl_key_down[k] = 0u;
                linux_push_event(win, FLETCH_EV_KEY_UP, k, 0.0f, 0.0f);
            }
        }
        win->wl_rep_active = 0;
        wl_keyboard_destroy(win->wl_keyboard);
        win->wl_keyboard = NULL;
    }
    if ((caps & WL_SEAT_CAPABILITY_POINTER) != 0u && win->wl_pointer == NULL) {
        win->wl_pointer = wl_seat_get_pointer(seat);
        if (win->wl_pointer != NULL) {
            win->wl_ptr_ver = wl_proxy_get_version((struct wl_proxy *)win->wl_pointer);
            wl_pointer_add_listener(win->wl_pointer, &k_wl_ptr_listener, win);
            if (win->wl_cursor_shape_mgr != NULL && win->wl_cursor_shape_dev == NULL) {
                win->wl_cursor_shape_dev = fletch_wp_cursor_shape_mgr_get_pointer(win->wl_cursor_shape_mgr, win->wl_pointer);
            }
            if (win->cursor_locked) wl_sync_pointer_lock(win);
        }
    } else if ((caps & WL_SEAT_CAPABILITY_POINTER) == 0u && win->wl_pointer != NULL) {
        if (win->wl_rel_ptr != NULL) { fletch_zwp_rp_destroy(win->wl_rel_ptr); win->wl_rel_ptr = NULL; }
        if (win->wl_locked_ptr != NULL) { fletch_zwp_lp_destroy(win->wl_locked_ptr); win->wl_locked_ptr = NULL; }
        if (win->wl_cursor_shape_dev != NULL) {
            fletch_wp_cursor_shape_dev_destroy(win->wl_cursor_shape_dev);
            win->wl_cursor_shape_dev = NULL;
        }
        win->wl_ptr_entered = 0;
        win->wl_ptr_ver = 0u;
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

static void wl_seat_name(void *d, struct wl_seat *s, const char *name) { (void)d; (void)s; (void)name; }

static const struct wl_seat_listener k_wl_seat_listener = {
    .capabilities = wl_seat_caps,
    .name = wl_seat_name,
};

static void wl_output_geom(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t sp, const char *mk, const char *md, int32_t tr) {
    (void)d; (void)o; (void)x; (void)y; (void)pw; (void)ph; (void)sp; (void)mk; (void)md; (void)tr;
}
static void wl_output_mode(void *d, struct wl_output *o, uint32_t fl, int32_t w, int32_t h, int32_t ref) {
    (void)d; (void)o; (void)fl; (void)w; (void)h; (void)ref;
}
static void wl_output_done(void *data, struct wl_output *o) {
    (void)o;
    wl_recompute_scale((FletchLinuxWindow *)data);
}
static void wl_output_scale(void *data, struct wl_output *o, int32_t factor) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL || factor <= 0) return;
    if (factor > 4) factor = 4;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj == o) {
            win->wl_outputs[i].scale = factor;
            break;
        }
    }
    wl_recompute_scale(win);
}
static const struct wl_output_listener k_wl_output_listener = {
    .geometry = wl_output_geom,
    .mode = wl_output_mode,
    .done = wl_output_done,
    .scale = wl_output_scale,
};

static void wl_reg_global(
    void *data,
    struct wl_registry *reg,
    uint32_t id,
    const char *interface,
    uint32_t version
) {
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (strcmp(interface, wl_compositor_interface.name) == 0 && win->wl_compositor == NULL) {
        uint32_t cver = version < 4u ? version : 4u;
        win->wl_compositor_ver = cver;
        win->wl_compositor = wl_registry_bind(reg, id, &wl_compositor_interface, cver);
    } else if (strcmp(interface, wl_shm_interface.name) == 0 && win->wl_shm == NULL) {
        win->wl_shm = wl_registry_bind(reg, id, &wl_shm_interface, 1u);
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
    } else if (strcmp(interface, wl_output_interface.name) == 0 && version >= 2u) {
        for (int i = 0; i < 16; i++) {
            if (win->wl_outputs[i].obj == NULL) {
                uint32_t out_ver = version < 3u ? version : 3u;
                win->wl_outputs[i].id = id;
                win->wl_outputs[i].scale = 1;
                win->wl_outputs[i].entered = 0u;
                win->wl_outputs[i].obj = wl_registry_bind(reg, id, &wl_output_interface, out_ver);
                if (win->wl_outputs[i].obj != NULL) {
                    wl_output_add_listener(win->wl_outputs[i].obj, &k_wl_output_listener, win);
                }
                break;
            }
        }
    } else if (strcmp(interface, fletch_wp_cursor_shape_manager_v1_interface.name) == 0 && win->wl_cursor_shape_mgr == NULL) {
        win->wl_cursor_shape_mgr = wl_registry_bind(reg, id, &fletch_wp_cursor_shape_manager_v1_interface, 1u);
    } else if (strcmp(interface, wl_data_device_manager_interface.name) == 0 && win->wl_dnd_mgr == NULL) {
        uint32_t dver = version < 3u ? version : 3u;
        win->wl_dnd_mgr = wl_registry_bind(reg, id, &wl_data_device_manager_interface, dver);
    } else if (strcmp(interface, fletch_zwp_text_input_manager_v3_interface.name) == 0 && win->wl_ti_mgr == NULL) {
        win->wl_ti_mgr = wl_registry_bind(reg, id, &fletch_zwp_text_input_manager_v3_interface, 1u);
    } else if (strcmp(interface, fletch_zwp_pointer_constraints_v1_interface.name) == 0 && win->wl_pc_mgr == NULL) {
        win->wl_pc_mgr = wl_registry_bind(reg, id, &fletch_zwp_pointer_constraints_v1_interface, 1u);
    } else if (strcmp(interface, fletch_zwp_relative_pointer_manager_v1_interface.name) == 0 && win->wl_rpm_mgr == NULL) {
        win->wl_rpm_mgr = wl_registry_bind(reg, id, &fletch_zwp_relative_pointer_manager_v1_interface, 1u);
    }
}

static void wl_reg_global_remove(void *data, struct wl_registry *reg, uint32_t id) {
    (void)reg;
    FletchLinuxWindow *win = (FletchLinuxWindow *)data;
    if (win == NULL) return;
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL && win->wl_outputs[i].id == id) {
            wl_output_destroy(win->wl_outputs[i].obj);
            win->wl_outputs[i].obj = NULL;
            win->wl_outputs[i].id = 0u;
            win->wl_outputs[i].entered = 0u;
            win->wl_outputs[i].scale = 1;
            wl_recompute_scale(win);
            break;
        }
    }
}

static const struct wl_registry_listener k_wl_reg_listener = {
    .global = wl_reg_global,
    .global_remove = wl_reg_global_remove,
};

static void wl_cleanup(FletchLinuxWindow *win) {
#if FLETCH_HAVE_XKB
    if (win->xkb_state != NULL) { xkb_state_unref(win->xkb_state); win->xkb_state = NULL; }
    if (win->xkb_keymap != NULL) { xkb_keymap_unref(win->xkb_keymap); win->xkb_keymap = NULL; }
    if (win->xkb_ctx != NULL) { xkb_context_unref(win->xkb_ctx); win->xkb_ctx = NULL; }
#endif
    if (win->wl_rel_ptr != NULL) { fletch_zwp_rp_destroy(win->wl_rel_ptr); win->wl_rel_ptr = NULL; }
    if (win->wl_locked_ptr != NULL) { fletch_zwp_lp_destroy(win->wl_locked_ptr); win->wl_locked_ptr = NULL; }
    if (win->wl_rpm_mgr != NULL) { fletch_zwp_rpm_destroy(win->wl_rpm_mgr); win->wl_rpm_mgr = NULL; }
    if (win->wl_pc_mgr != NULL) { fletch_zwp_pc_destroy(win->wl_pc_mgr); win->wl_pc_mgr = NULL; }
    if (win->wl_ti != NULL) { fletch_zwp_ti_destroy(win->wl_ti); win->wl_ti = NULL; }
    if (win->wl_ti_mgr != NULL) { fletch_zwp_ti_mgr_destroy(win->wl_ti_mgr); win->wl_ti_mgr = NULL; }
    if (win->wl_dnd_offer != NULL) { wl_destroy_tracked_offer(win, win->wl_dnd_offer); win->wl_dnd_offer = NULL; }
    while (win->wl_offers != NULL) {
        FletchWlOfferState *st = win->wl_offers;
        win->wl_offers = st->next;
        if (st->offer != NULL) wl_data_offer_destroy(st->offer);
        free(st);
    }
    if (win->wl_dnd_dev != NULL) { wl_data_device_destroy(win->wl_dnd_dev); win->wl_dnd_dev = NULL; }
    if (win->wl_dnd_mgr != NULL) { wl_data_device_manager_destroy(win->wl_dnd_mgr); win->wl_dnd_mgr = NULL; }
    if (win->wl_cursor_shape_dev != NULL) { fletch_wp_cursor_shape_dev_destroy(win->wl_cursor_shape_dev); win->wl_cursor_shape_dev = NULL; }
    if (win->wl_cursor_shape_mgr != NULL) { fletch_wp_cursor_shape_mgr_destroy(win->wl_cursor_shape_mgr); win->wl_cursor_shape_mgr = NULL; }
    if (win->wl_cursor_surf != NULL) { wl_surface_destroy(win->wl_cursor_surf); win->wl_cursor_surf = NULL; }
    if (win->wl_cursor_theme != NULL && win->wl_cursor_lib != NULL) {
        union { void *p; fletch_wl_cursor_theme_destroy_fn fn; } u_dest;
        u_dest.p = dlsym(win->wl_cursor_lib, "wl_cursor_theme_destroy");
        if (u_dest.fn != NULL) u_dest.fn(win->wl_cursor_theme);
        win->wl_cursor_theme = NULL;
    }
    if (win->wl_cursor_lib != NULL) { (void)dlclose(win->wl_cursor_lib); win->wl_cursor_lib = NULL; }
    if (win->xdg_toplevel != NULL) { fletch_xdg_toplevel_destroy(win->xdg_toplevel); win->xdg_toplevel = NULL; }
    if (win->xdg_surface != NULL) { fletch_xdg_surface_destroy(win->xdg_surface); win->xdg_surface = NULL; }
    if (win->xdg_wm_base != NULL) { fletch_xdg_wm_base_destroy(win->xdg_wm_base); win->xdg_wm_base = NULL; }
    if (win->wl_touch != NULL) { wl_touch_destroy(win->wl_touch); win->wl_touch = NULL; }
    if (win->wl_keyboard != NULL) { wl_keyboard_destroy(win->wl_keyboard); win->wl_keyboard = NULL; }
    if (win->wl_pointer != NULL) { wl_pointer_destroy(win->wl_pointer); win->wl_pointer = NULL; }
    for (int i = 0; i < 16; i++) {
        if (win->wl_outputs[i].obj != NULL) {
            wl_output_destroy(win->wl_outputs[i].obj);
            win->wl_outputs[i].obj = NULL;
        }
    }
    if (win->wl_seat != NULL) { wl_seat_destroy(win->wl_seat); win->wl_seat = NULL; }
    if (win->wl_shm != NULL) { wl_shm_destroy(win->wl_shm); win->wl_shm = NULL; }
    if (win->wl_surface != NULL) { wl_surface_destroy(win->wl_surface); win->wl_surface = NULL; }
    if (win->wl_compositor != NULL) { wl_compositor_destroy(win->wl_compositor); win->wl_compositor = NULL; }
    if (win->wl_registry != NULL) { wl_registry_destroy(win->wl_registry); win->wl_registry = NULL; }
    if (win->wl_display != NULL) { wl_display_disconnect(win->wl_display); win->wl_display = NULL; }
}

static int try_init_wayland(FletchLinuxWindow *win, const char *title) {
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
    if (win->wl_pointer != NULL && win->wl_cursor_shape_mgr != NULL && win->wl_cursor_shape_dev == NULL) {
        win->wl_cursor_shape_dev = fletch_wp_cursor_shape_mgr_get_pointer(win->wl_cursor_shape_mgr, win->wl_pointer);
    }
    if (win->wl_seat != NULL && win->wl_dnd_mgr != NULL) {
        win->wl_dnd_dev = wl_data_device_manager_get_data_device(win->wl_dnd_mgr, win->wl_seat);
        if (win->wl_dnd_dev != NULL) {
            wl_data_device_add_listener(win->wl_dnd_dev, &k_wl_dnd_listener, win);
        }
    }
    if (win->wl_seat != NULL && win->wl_ti_mgr != NULL) {
        win->wl_ti = fletch_zwp_ti_mgr_get_text_input(win->wl_ti_mgr, win->wl_seat);
        if (win->wl_ti != NULL) {
            (void)fletch_zwp_ti_add_listener(win->wl_ti, &k_wl_ti_listener, win);
        }
    }
    win->wl_surface = wl_compositor_create_surface(win->wl_compositor);
    if (win->wl_surface == NULL) {
        wl_cleanup(win);
        return 0;
    }
    wl_surface_add_listener(win->wl_surface, &k_wl_surf_listener, win);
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
    wl_recompute_scale(win);
    win->backend = FLETCH_BACKEND_WAYLAND;
    return 1;
}
#endif

#if FLETCH_HAVE_X11
static int x11_xim_preedit_start(XIC xic, XPointer client_data, XPointer call_data) {
    (void)xic; (void)client_data; (void)call_data;
    return -1;
}

static void x11_xim_preedit_done(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim; (void)call_data;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    if (win != NULL) {
        win->ime_preedit[0] = '\0';
        win->ime_cursor = 0u;
    }
}

static void x11_xim_preedit_draw(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    XIMPreeditDrawCallbackStruct *pd = (XIMPreeditDrawCallbackStruct *)call_data;
    if (win == NULL || pd == NULL) return;
    size_t old_len = strnlen(win->ime_preedit, 511u);
    size_t old_chars = linux_utf8_byte_to_char(win->ime_preedit, old_len, old_len);
    size_t c0 = pd->chg_first < 0 ? 0u : (size_t)pd->chg_first;
    if (c0 > old_chars) c0 = old_chars;
    size_t clen = pd->chg_length < 0 ? 0u : (size_t)pd->chg_length;
    if (c0 + clen > old_chars) clen = old_chars - c0;
    size_t b0 = linux_utf8_char_to_byte(win->ime_preedit, old_len, c0);
    size_t b1 = linux_utf8_char_to_byte(win->ime_preedit, old_len, c0 + clen);

    if (pd->text != NULL &&
        ((!pd->text->encoding_is_wchar && pd->text->string.multi_byte == NULL) ||
         (pd->text->encoding_is_wchar && pd->text->string.wide_char == NULL))) {
        size_t caret_chars = pd->caret >= 0 ? (size_t)pd->caret : 0u;
        win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, old_len, caret_chars);
        return;
    }
    char ins[512];
    size_t ins_len = 0u;
    if (pd->text != NULL && pd->text->length > 0) {
        if (!pd->text->encoding_is_wchar && pd->text->string.multi_byte != NULL) {
            size_t total = strlen(pd->text->string.multi_byte);
            ins_len = linux_utf8_trunc_len(pd->text->string.multi_byte, total, 511u);
            if (ins_len > 0u) memcpy(ins, pd->text->string.multi_byte, ins_len);
        } else if (pd->text->encoding_is_wchar && pd->text->string.wide_char != NULL) {
            size_t wlen = (size_t)pd->text->length;
            for (size_t i = 0u; i < wlen && ins_len + 4u < sizeof(ins); i++) {
                uint32_t cp = (uint32_t)pd->text->string.wide_char[i];
                if (cp < 0x80u) { ins[ins_len++] = (char)cp; }
                else if (cp < 0x800u) { ins[ins_len++] = (char)(0xC0u | (cp >> 6)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
                else if (cp < 0x10000u) { ins[ins_len++] = (char)(0xE0u | (cp >> 12)); ins[ins_len++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
                else if (cp <= 0x10FFFFu) { ins[ins_len++] = (char)(0xF0u | (cp >> 18)); ins[ins_len++] = (char)(0x80u | ((cp >> 12) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); ins[ins_len++] = (char)(0x80u | (cp & 0x3Fu)); }
            }
        }
    }
    ins[ins_len] = '\0';

    char out[512];
    size_t pos = 0u;
    size_t pre_cp = linux_utf8_trunc_len(win->ime_preedit, b0, 511u);
    if (pre_cp > 0u) { memcpy(out + pos, win->ime_preedit, pre_cp); pos += pre_cp; }
    if (pos < 511u && ins_len > 0u) {
        size_t ins_cp = linux_utf8_trunc_len(ins, ins_len, 511u - pos);
        if (ins_cp > 0u) { memcpy(out + pos, ins, ins_cp); pos += ins_cp; }
    }
    if (pos < 511u && b1 < old_len) {
        size_t suf_cp = linux_utf8_trunc_len(win->ime_preedit + b1, old_len - b1, 511u - pos);
        if (suf_cp > 0u) { memcpy(out + pos, win->ime_preedit + b1, suf_cp); pos += suf_cp; }
    }
    out[pos] = '\0';
    memcpy(win->ime_preedit, out, pos + 1u);
    size_t caret_chars = pd->caret >= 0 ? (size_t)pd->caret : 0u;
    win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, pos, caret_chars);
}

static void x11_xim_preedit_caret(XIM xim, XPointer client_data, XPointer call_data) {
    (void)xim;
    FletchLinuxWindow *win = (FletchLinuxWindow *)client_data;
    XIMPreeditCaretCallbackStruct *pc = (XIMPreeditCaretCallbackStruct *)call_data;
    if (win == NULL || pc == NULL) return;
    size_t n = strnlen(win->ime_preedit, 511u);
    size_t total_chars = linux_utf8_byte_to_char(win->ime_preedit, n, n);
    size_t cur_char = linux_utf8_byte_to_char(win->ime_preedit, n, win->ime_cursor < n ? (size_t)win->ime_cursor : n);
    switch (pc->direction) {
        case XIMAbsolutePosition:
            cur_char = pc->position >= 0 ? (size_t)pc->position : 0u;
            break;
        case XIMForwardChar:
        case XIMForwardWord:
            if (cur_char < total_chars) cur_char += 1u;
            break;
        case XIMBackwardChar:
        case XIMBackwardWord:
            if (cur_char > 0u) cur_char -= 1u;
            break;
        case XIMLineStart:
            cur_char = 0u;
            break;
        case XIMLineEnd:
            cur_char = total_chars;
            break;
        case XIMDontChange:
        default:
            break;
    }
    if (cur_char > total_chars) cur_char = total_chars;
    pc->position = (int)cur_char;
    win->ime_cursor = (uint32_t)linux_utf8_char_to_byte(win->ime_preedit, n, cur_char);
}

static int try_init_x11(FletchLinuxWindow *win, const char *title, uint32_t w, uint32_t h) {
    if (!linux_non_empty_env("DISPLAY")) {
        return 0;
    }
    (void)setlocale(LC_CTYPE, "");
    (void)XSetLocaleModifiers("");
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
    win->x11_net_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    win->x11_utf8_string = XInternAtom(dpy, "UTF8_STRING", False);
    win->x11_net_wm_state = XInternAtom(dpy, "_NET_WM_STATE", False);
    win->x11_net_wm_state_fullscreen = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    if (title != NULL) {
        XStoreName(dpy, xwin, title);
        XChangeProperty(dpy, xwin, win->x11_net_wm_name, win->x11_utf8_string, 8, PropModeReplace,
            (const unsigned char *)title, (int)strlen(title));
    }
    Atom wm_delete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, xwin, &wm_delete, 1);
    win->x11_xdnd_aware = XInternAtom(dpy, "XdndAware", False);
    win->x11_xdnd_enter = XInternAtom(dpy, "XdndEnter", False);
    win->x11_xdnd_position = XInternAtom(dpy, "XdndPosition", False);
    win->x11_xdnd_status = XInternAtom(dpy, "XdndStatus", False);
    win->x11_xdnd_drop = XInternAtom(dpy, "XdndDrop", False);
    win->x11_xdnd_finished = XInternAtom(dpy, "XdndFinished", False);
    win->x11_xdnd_leave = XInternAtom(dpy, "XdndLeave", False);
    win->x11_xdnd_type_list = XInternAtom(dpy, "XdndTypeList", False);
    win->x11_xdnd_selection = XInternAtom(dpy, "XdndSelection", False);
    win->x11_xdnd_action_copy = XInternAtom(dpy, "XdndActionCopy", False);
    win->x11_uri_list = XInternAtom(dpy, "text/uri-list", False);
    win->x11_prop_target = XInternAtom(dpy, "FLETCH_XDND_DATA", False);
#if FLETCH_HAVE_X11_XATOM
    Atom xdnd_ver = 5u;
    XChangeProperty(dpy, xwin, win->x11_xdnd_aware, XA_ATOM, 32, PropModeReplace, (unsigned char *)&xdnd_ver, 1);
#endif
#if FLETCH_HAVE_X11_XKB
    Bool supported = False;
    (void)XkbSetDetectableAutoRepeat(dpy, True, &supported);
    win->x11_xkb_detectable = supported ? 1 : 0;
#endif
    XIM xim = XOpenIM(dpy, NULL, NULL, NULL);
    if (xim != NULL) {
        XIMStyles *styles = NULL;
        int has_cb = 0;
        XIMStyle cb_style = 0u;
        if (XGetIMValues(xim, XNQueryInputStyle, &styles, NULL) == NULL && styles != NULL) {
            for (unsigned short si = 0u; si < styles->count_styles; si++) {
                XIMStyle st = styles->supported_styles[si];
                if ((st & (XIMPreeditCallbacks | XIMStatusNothing)) ==
                    (XIMPreeditCallbacks | XIMStatusNothing)) {
                    cb_style = XIMPreeditCallbacks | XIMStatusNothing;
                    has_cb = 1;
                    break;
                }
                if (cb_style == 0u &&
                    (st & (XIMPreeditCallbacks | XIMStatusNone)) ==
                    (XIMPreeditCallbacks | XIMStatusNone)) {
                    cb_style = XIMPreeditCallbacks | XIMStatusNone;
                    has_cb = 1;
                }
            }
            XFree(styles);
        }
        XIC xic = NULL;
        if (has_cb) {
            XIMCallback cb_start = { (XPointer)win, (XIMProc)(void (*)(void))x11_xim_preedit_start };
            XIMCallback cb_done  = { (XPointer)win, x11_xim_preedit_done };
            XIMCallback cb_draw  = { (XPointer)win, x11_xim_preedit_draw };
            XIMCallback cb_caret = { (XPointer)win, x11_xim_preedit_caret };
            XVaNestedList pre_attr = XVaCreateNestedList(0,
                XNPreeditStartCallback, &cb_start,
                XNPreeditDoneCallback,  &cb_done,
                XNPreeditDrawCallback,  &cb_draw,
                XNPreeditCaretCallback, &cb_caret,
                NULL);
            if (pre_attr != NULL) {
                xic = XCreateIC(xim,
                    XNInputStyle, cb_style,
                    XNClientWindow, xwin,
                    XNFocusWindow, xwin,
                    XNPreeditAttributes, pre_attr,
                    NULL);
                XFree(pre_attr);
            }
        }
        if (xic == NULL) {
            xic = XCreateIC(xim,
                XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                XNClientWindow, xwin,
                XNFocusWindow, xwin,
                NULL);
        }
        win->x11_xim = xim;
        win->x11_xic = xic;
    }
    XSelectInput(
        dpy,
        xwin,
        KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
            PointerMotionMask | StructureNotifyMask | FocusChangeMask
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

static void try_init_vulkan(FletchLinuxWindow *win) {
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
    int best_present = 0;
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
                                best_present = found_present;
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
    win->vk_queue_can_present = (uint8_t)best_present;
    if (best_phys != VK_NULL_HANDLE) {
        (void)vk_init_renderer(win, best_phys, best_qfam);
    }
#else
    (void)best_phys;
    (void)best_qfam;
    (void)best_present;
    (void)best_score;
#endif
}
#endif

uint64_t fletch_linux_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    FletchLinuxWindow *win = calloc(1u, sizeof(FletchLinuxWindow));
    if (win == NULL) return 0u;
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
    win->clear_rgba[3] = 255u;
    win->pending_clear = 1;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
        win->js_ev_fds[i] = -1;
        win->js_ff_id[i] = -1;
    }
#endif
#if FLETCH_HAVE_VULKAN
    try_init_vulkan(win);
#endif
    return (uint64_t)(uintptr_t)win;
}

uint64_t fletch_linux_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    FletchLinuxWindow *win = calloc(1u, sizeof(FletchLinuxWindow));
    if (win == NULL) {
        return 0u;
    }
    win->width = w;
    win->height = h;
    win->backend = FLETCH_BACKEND_HEADLESS;
    win->clear_rgba[3] = 255u;
    win->pending_clear = 1;
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
        win->js_fds[i] = -1;
        win->js_ev_fds[i] = -1;
        win->js_ff_id[i] = -1;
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

void fletch_linux_window_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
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
        if (win->x11_blank_cursor != None) {
            XFreeCursor(win->x11_display, win->x11_blank_cursor);
            win->x11_blank_cursor = None;
        }
        for (int ci = 0; ci < 11; ci++) {
            if (win->x11_cursors_loaded[ci]) {
                XFreeCursor(win->x11_display, win->x11_cursors[ci]);
                win->x11_cursors_loaded[ci] = 0u;
            }
        }
        if (win->x11_xic != NULL) { XDestroyIC(win->x11_xic); win->x11_xic = NULL; }
        if (win->x11_xim != NULL) { XCloseIM(win->x11_xim); win->x11_xim = NULL; }
        XDestroyWindow(win->x11_display, win->x11_window);
        XCloseDisplay(win->x11_display);
        win->x11_display = NULL;
    }
#endif
#if FLETCH_HAVE_JOYSTICK
    for (int i = 0; i < 4; i++) {
#if FLETCH_HAVE_FF_RUMBLE
        if (win->js_ev_fds[i] >= 0) {
            if (win->js_ff_id[i] >= 0) {
                struct input_event stop_ev;
                memset(&stop_ev, 0, sizeof(stop_ev));
                stop_ev.type = EV_FF;
                stop_ev.code = (uint16_t)win->js_ff_id[i];
                stop_ev.value = 0;
                ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
                (void)wr;
                (void)ioctl(win->js_ev_fds[i], EVIOCRMFF, win->js_ff_id[i]);
                win->js_ff_id[i] = -1;
            }
            win->js_ff_active[i] = 0u;
            win->js_ff_end_ns[i] = 0u;
            (void)close(win->js_ev_fds[i]);
            win->js_ev_fds[i] = -1;
        }
#endif
        if (win->js_fds[i] >= 0) {
            (void)close(win->js_fds[i]);
            win->js_fds[i] = -1;
        }
    }
#endif
    free(win);
}

uint32_t fletch_linux_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->width;
}

uint32_t fletch_linux_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->height;
}

uint64_t fletch_linux_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

#if FLETCH_HAVE_X11
static int fletch_x11_ignore_error(Display *dpy, XErrorEvent *ev) {
    (void)dpy;
    (void)ev;
    return 0;
}
#endif

uint32_t fletch_linux_poll_events(uint64_t handle, FletchLinuxEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;

#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->wl_display != NULL) {
        int wl_err = (wl_display_get_error(win->wl_display) != 0);
        while (!wl_err && wl_display_prepare_read(win->wl_display) != 0) {
            if (wl_display_dispatch_pending(win->wl_display) < 0 || wl_display_get_error(win->wl_display) != 0) {
                wl_err = 1;
                break;
            }
        }
        if (wl_err) {
            linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
        } else {
            while (wl_display_flush(win->wl_display) < 0 && errno == EAGAIN) {
                struct pollfd wfd = { .fd = wl_display_get_fd(win->wl_display), .events = POLLOUT, .revents = 0 };
                if (poll(&wfd, 1, 0) <= 0) break;
            }
            struct pollfd pfd = { .fd = wl_display_get_fd(win->wl_display), .events = POLLIN, .revents = 0 };
            if (poll(&pfd, 1, 0) > 0 && (pfd.revents & POLLIN) != 0) {
                (void)wl_display_read_events(win->wl_display);
            } else {
                wl_display_cancel_read(win->wl_display);
            }
            if (wl_display_dispatch_pending(win->wl_display) < 0 || wl_display_get_error(win->wl_display) != 0) {
                linux_push_event(win, FLETCH_EV_CLOSE, 0u, 0.0f, 0.0f);
            }
        }
        if (win->wl_rep_active) {
            int32_t rate = win->wl_repeat_rate > 0 ? win->wl_repeat_rate : (win->wl_repeat_rate == 0 ? 25 : 0);
            if (rate > 0) {
                uint64_t interval_ns = 1000000000ull / (uint64_t)rate;
                uint64_t now = fletch_linux_now_ns();
                int emitted = 0;
                while (now >= win->wl_rep_next_ns && emitted < 16) {
                    linux_push_event(win, FLETCH_EV_KEY_REPEAT, win->wl_rep_key, 0.0f, 0.0f);
                    if (win->wl_rep_cp >= 32u && win->wl_rep_cp != 0x7Fu) {
                        linux_push_event(win, FLETCH_EV_CHAR, win->wl_rep_cp, 0.0f, 0.0f);
                    }
                    win->wl_rep_next_ns += interval_ns;
                    emitted += 1;
                }
            }
        }
    }
#endif

#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        while (XPending(win->x11_display) > 0) {
            XEvent xev;
            XNextEvent(win->x11_display, &xev);
            if (win->x11_xic != NULL && XFilterEvent(&xev, None)) {
                continue;
            }
            switch (xev.type) {
                case FocusIn:
                    if (win->x11_xic != NULL) XSetICFocus(win->x11_xic);
                    break;
                case FocusOut:
                    if (win->x11_xic != NULL) XUnsetICFocus(win->x11_xic);
                    win->ime_preedit[0] = '\0';
                    win->ime_cursor = 0u;
                    for (uint32_t kc = 1u; kc < 256u; kc++) {
                        if (win->x11_key_down[kc] != 0u) {
                            uint32_t evdev_kc = kc >= 8u ? kc - 8u : kc;
                            linux_push_event(win, FLETCH_EV_KEY_UP, evdev_kc, 0.0f, 0.0f);
                        }
                    }
                    memset(win->x11_key_down, 0, sizeof(win->x11_key_down));
                    linux_stop_all_rumble(win);
                    break;
                case KeyPress: {
                    uint32_t kc = xev.xkey.keycode;
                    if (kc > 0u) {
                        uint32_t evdev_kc = kc >= 8u ? kc - 8u : kc;
                        int is_rep = (kc < 256u && win->x11_key_down[kc] != 0u);
                        if (kc < 256u) win->x11_key_down[kc] = 1u;
                        linux_push_event(win, is_rep ? FLETCH_EV_KEY_REPEAT : FLETCH_EV_KEY_DOWN, evdev_kc, 0.0f, 0.0f);
                    }
#if FLETCH_HAVE_X11_XUTIL
                    if (kc == 0u || (xev.xkey.state & (ControlMask | Mod1Mask | Mod4Mask)) == 0u) {
                        if (win->x11_xic != NULL) {
                            char ch_buf[64];
                            Status st = 0;
                            KeySym ks = NoSymbol;
                            int n = Xutf8LookupString(win->x11_xic, &xev.xkey, ch_buf, (int)sizeof(ch_buf) - 1, &ks, &st);
                            if (st == XBufferOverflow && n > 0) {
                                char *big = (char *)malloc((size_t)n + 1u);
                                if (big != NULL) {
                                    n = Xutf8LookupString(win->x11_xic, &xev.xkey, big, n, &ks, &st);
                                    if (n > 0 && (st == XLookupChars || st == XLookupBoth)) {
                                        linux_push_utf8_chars(win, big, (size_t)n);
                                    }
                                    free(big);
                                }
                            } else if (n > 0 && (st == XLookupChars || st == XLookupBoth)) {
                                linux_push_utf8_chars(win, ch_buf, (size_t)n);
                            }
                        } else {
                            char ch_buf[16];
                            int n = XLookupString(&xev.xkey, ch_buf, (int)sizeof(ch_buf), NULL, NULL);
                            for (int ci = 0; ci < n; ci++) {
                                uint8_t b = (uint8_t)ch_buf[ci];
                                if (b >= 32u && b != 127u) {
                                    linux_push_event(win, FLETCH_EV_CHAR, (uint32_t)b, 0.0f, 0.0f);
                                }
                            }
                        }
                    }
#endif
                    break;
                }
                case KeyRelease: {
                    uint32_t kc = xev.xkey.keycode;
                    if (!win->x11_xkb_detectable && XEventsQueued(win->x11_display, QueuedAfterReading) > 0) {
                        XEvent next_ev;
                        XPeekEvent(win->x11_display, &next_ev);
                        if (next_ev.type == KeyPress && next_ev.xkey.time == xev.xkey.time && next_ev.xkey.keycode == kc) {
                            break;
                        }
                    }
                    if (kc < 256u) win->x11_key_down[kc] = 0u;
                    linux_push_event(win, FLETCH_EV_KEY_UP, kc >= 8u ? kc - 8u : kc, 0.0f, 0.0f);
                    break;
                }
                case ButtonPress: {
                    unsigned int b = xev.xbutton.button;
                    if (b == 4u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, 1.0f);
                    } else if (b == 5u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 0.0f, -1.0f);
                    } else if (b == 6u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, -1.0f, 0.0f);
                    } else if (b == 7u) {
                        linux_push_event(win, FLETCH_EV_MOUSE_WHEEL, 0u, 1.0f, 0.0f);
                    } else {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (b == 8u) ? 3u : (b == 9u) ? 4u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_DOWN, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case ButtonRelease: {
                    unsigned int b = xev.xbutton.button;
                    if (b != 4u && b != 5u && b != 6u && b != 7u) {
                        uint32_t code = (b == 1u) ? 0u : (b == 3u) ? 1u : (b == 2u) ? 2u : (b == 8u) ? 3u : (b == 9u) ? 4u : (uint32_t)b;
                        linux_push_event(win, FLETCH_EV_MOUSE_UP, code, (float)xev.xbutton.x, (float)xev.xbutton.y);
                    }
                    break;
                }
                case MotionNotify:
                    if (win->cursor_locked) {
                        if (win->x11_warping && xev.xmotion.x == win->x11_warp_ignore_x && xev.xmotion.y == win->x11_warp_ignore_y) {
                            win->x11_warping = 0;
                            break;
                        }
                        int cx = (int)(win->width / 2u);
                        int cy = (int)(win->height / 2u);
                        int dx = xev.xmotion.x - cx;
                        int dy = xev.xmotion.y - cy;
                        if (dx != 0 || dy != 0) {
                            linux_push_event(win, FLETCH_EV_MOUSE_MOVE, 1u, (float)dx, (float)dy);
                            win->x11_warping = 1;
                            win->x11_warp_ignore_x = cx;
                            win->x11_warp_ignore_y = cy;
                            (void)XWarpPointer(win->x11_display, None, win->x11_window, 0, 0, 0u, 0u, cx, cy);
                            XFlush(win->x11_display);
                        }
                    } else {
                        linux_push_event(win, FLETCH_EV_MOUSE_MOVE, 0u, (float)xev.xmotion.x, (float)xev.xmotion.y);
                    }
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
                    } else if (xev.xclient.message_type == win->x11_xdnd_enter) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        win->x11_xdnd_accept = 0;
                        if ((xev.xclient.data.l[1] & 1L) != 0L) {
                            Atom at = None;
                            int af = 0;
                            unsigned long ic = 0ul, ba = 0ul;
                            unsigned char *td = NULL;
                            int (*old_eh)(Display *, XErrorEvent *) = XSetErrorHandler(fletch_x11_ignore_error);
                            if (XGetWindowProperty(win->x11_display, src, win->x11_xdnd_type_list, 0L, 1024L, False, AnyPropertyType, &at, &af, &ic, &ba, &td) == Success && td != NULL) {
                                if (af == 32) {
                                    Atom *atoms = (Atom *)td;
                                    for (unsigned long ai = 0ul; ai < ic; ai++) {
                                        if (atoms[ai] == win->x11_uri_list) { win->x11_xdnd_accept = 1; break; }
                                    }
                                }
                                XFree(td);
                            }
                            XSync(win->x11_display, False);
                            (void)XSetErrorHandler(old_eh);
                        } else {
                            for (int ai = 2; ai < 5; ai++) {
                                if ((Atom)xev.xclient.data.l[ai] == win->x11_uri_list) { win->x11_xdnd_accept = 1; break; }
                            }
                        }
                    } else if (xev.xclient.message_type == win->x11_xdnd_leave) {
                        win->x11_xdnd_source = None;
                        win->x11_xdnd_accept = 0;
                    } else if (xev.xclient.message_type == win->x11_xdnd_position) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        XEvent reply;
                        memset(&reply, 0, sizeof(reply));
                        reply.xclient.type = ClientMessage;
                        reply.xclient.display = win->x11_display;
                        reply.xclient.window = src;
                        reply.xclient.message_type = win->x11_xdnd_status;
                        reply.xclient.format = 32;
                        reply.xclient.data.l[0] = (long)win->x11_window;
                        reply.xclient.data.l[1] = win->x11_xdnd_accept ? 1L : 0L;
                        reply.xclient.data.l[2] = 0L;
                        reply.xclient.data.l[3] = 0L;
                        reply.xclient.data.l[4] = win->x11_xdnd_accept ? (long)win->x11_xdnd_action_copy : 0L;
                        int (*old_eh)(Display *, XErrorEvent *) = XSetErrorHandler(fletch_x11_ignore_error);
                        XSendEvent(win->x11_display, src, False, NoEventMask, &reply);
                        XSync(win->x11_display, False);
                        (void)XSetErrorHandler(old_eh);
                    } else if (xev.xclient.message_type == win->x11_xdnd_drop) {
                        Window src = (Window)xev.xclient.data.l[0];
                        win->x11_xdnd_source = src;
                        if (!win->x11_xdnd_accept) {
                            XEvent fin;
                            memset(&fin, 0, sizeof(fin));
                            fin.xclient.type = ClientMessage;
                            fin.xclient.display = win->x11_display;
                            fin.xclient.window = src;
                            fin.xclient.message_type = win->x11_xdnd_finished;
                            fin.xclient.format = 32;
                            fin.xclient.data.l[0] = (long)win->x11_window;
                            fin.xclient.data.l[1] = 0L;
                            fin.xclient.data.l[2] = 0L;
                            int (*old_eh)(Display *, XErrorEvent *) = XSetErrorHandler(fletch_x11_ignore_error);
                            XSendEvent(win->x11_display, src, False, NoEventMask, &fin);
                            XSync(win->x11_display, False);
                            (void)XSetErrorHandler(old_eh);
                            win->x11_xdnd_source = None;
                        } else {
                            Time ts = (Time)xev.xclient.data.l[2];
                            if (ts == 0) ts = CurrentTime;
                            XConvertSelection(win->x11_display, win->x11_xdnd_selection, win->x11_uri_list, win->x11_prop_target, win->x11_window, ts);
                            XFlush(win->x11_display);
                        }
                    }
                    break;
                case SelectionNotify:
                    if (xev.xselection.selection == win->x11_xdnd_selection || xev.xselection.property == win->x11_prop_target) {
                        int ok_drop = 0;
                        if (xev.xselection.property == win->x11_prop_target && xev.xselection.property != None) {
                            Atom actual_type = None;
                            int actual_fmt = 0;
                            unsigned long item_count = 0ul, bytes_after = 0ul;
                            unsigned char *data = NULL;
                            if (XGetWindowProperty(win->x11_display, win->x11_window, win->x11_prop_target, 0L, 65536L, False, AnyPropertyType, &actual_type, &actual_fmt, &item_count, &bytes_after, &data) == Success && data != NULL) {
                                if (actual_fmt == 8 && item_count > 0ul) {
                                    uint32_t before = win->drop_count;
                                    linux_queue_uri_list_drops(win, data, (size_t)item_count);
                                    if (win->drop_count > before) ok_drop = 1;
                                }
                                XFree(data);
                            }
                            XDeleteProperty(win->x11_display, win->x11_window, win->x11_prop_target);
                        }
                        if (win->x11_xdnd_source != None) {
                            XEvent fin;
                            memset(&fin, 0, sizeof(fin));
                            fin.xclient.type = ClientMessage;
                            fin.xclient.display = win->x11_display;
                            fin.xclient.window = win->x11_xdnd_source;
                            fin.xclient.message_type = win->x11_xdnd_finished;
                            fin.xclient.format = 32;
                            fin.xclient.data.l[0] = (long)win->x11_window;
                            fin.xclient.data.l[1] = ok_drop ? 1L : 0L;
                            fin.xclient.data.l[2] = ok_drop ? (long)win->x11_xdnd_action_copy : 0L;
                            int (*old_eh)(Display *, XErrorEvent *) = XSetErrorHandler(fletch_x11_ignore_error);
                            XSendEvent(win->x11_display, win->x11_xdnd_source, False, NoEventMask, &fin);
                            XSync(win->x11_display, False);
                            (void)XSetErrorHandler(old_eh);
                            win->x11_xdnd_source = None;
                        }
                        win->x11_xdnd_accept = 0;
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
        win->ev_head = (win->ev_head + 1u) % FLETCH_LINUX_EV_CAP;
        win->ev_count -= 1u;
        n += 1u;
    }
    return n;
}


static void *linux_audio_pull_worker(void *arg) {
    FletchLinuxAudio *ac = (FletchLinuxAudio *)arg;
    (void)setpriority(PRIO_PROCESS, 0, -10);
    (void)fletch_audio_ftz_enter();
    struct timespec idle_slp = { .tv_sec = 0, .tv_nsec = 2000000L };
    struct timespec busy_slp = { .tv_sec = 0, .tv_nsec = 500000L };
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        uint32_t q = fletch_spsc_queued(&ac->spsc);
        if (q < ac->target_fill && ac->pull_cb != NULL) {
            uint32_t want = ac->target_fill - q;
            if (want > 1024u) want = 1024u;
            float *dst = NULL;
            uint32_t span = fletch_spsc_write_span(&ac->spsc, want, &dst);
            if (span > 0u && dst != NULL) {
                uint32_t got = ac->pull_cb(ac->pull_ctx, dst, (size_t)span * 2u);
                if (got > 0u) {
                    if (got > span) got = span;
                    fletch_spsc_commit_write(&ac->spsc, got);
                    if (got == span && q + got < ac->target_fill) {
                        continue;
                    }
                } else {
                    (void)nanosleep(&busy_slp, NULL);
                }
            } else {
                (void)nanosleep(&idle_slp, NULL);
            }
        } else {
            (void)nanosleep(&idle_slp, NULL);
        }
    }
    return NULL;
}

#if FLETCH_HAVE_PULSE || FLETCH_HAVE_ALSA
static void linux_audio_close_backend(FletchLinuxAudio *ac) {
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
    atomic_store_explicit(&ac->pa_latency_frames, 0u, memory_order_release);
}

static int linux_audio_open_backend(FletchLinuxAudio *ac) {
    uint32_t sr = ac->sample_rate;
#if FLETCH_HAVE_PULSE
    pa_sample_spec spec = {
        .format = PA_SAMPLE_FLOAT32LE,
        .rate = sr,
        .channels = 2,
    };
    int pa_err = 0;
    uint32_t tlen_frames = (uint32_t)(((uint64_t)sr * 512ULL) / 48000ULL);
    if (tlen_frames < 128u) tlen_frames = 128u;
    uint32_t tlength = tlen_frames * 2u * (uint32_t)sizeof(float);
    uint32_t minreq = (tlength / 2u) & ~7u;
    if (minreq < 1024u) minreq = 1024u;
    if (minreq > tlength / 2u) minreq = tlength / 2u;
    pa_buffer_attr attr = {
        .maxlength = tlength * 2u,
        .tlength = tlength,
        .prebuf = (uint32_t)-1,
        .minreq = minreq,
        .fragsize = (uint32_t)-1,
    };
    ac->pa = pa_simple_new(NULL, "fletch", PA_STREAM_PLAYBACK, NULL, "audio", &spec, NULL, &attr, &pa_err);
    if (ac->pa != NULL) {
        atomic_store_explicit(&ac->audio_live, 1, memory_order_release);
        return 1;
    }
#endif
#if FLETCH_HAVE_ALSA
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
            return 1;
        }
        snd_pcm_close(pcm);
    }
#endif
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
    return 0;
}

static int linux_audio_recover(FletchLinuxAudio *ac) {
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
    linux_audio_close_backend(ac);
    fletch_spsc_clear_consumer(&ac->spsc);
    if (!atomic_load_explicit(&ac->had_live, memory_order_acquire)) {
        return 0;
    }
    struct timespec tick = { .tv_sec = 0, .tv_nsec = 10000000L };
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        for (int i = 0; i < 10; i++) {
            if (atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
                return 0;
            }
            (void)nanosleep(&tick, NULL);
        }
        if (linux_audio_open_backend(ac)) {
            return 1;
        }
    }
    return 0;
}

static void *linux_audio_worker(void *arg) {
    FletchLinuxAudio *ac = (FletchLinuxAudio *)arg;
    float buf[512];
    struct timespec slp = { .tv_sec = 0, .tv_nsec = 2000000L };
#if FLETCH_HAVE_PULSE
    int pa_has_written = 0;
    uint32_t idle_ticks = 0u;
    uint32_t pa_lat_ticks = 0u;
    uint32_t pa_nodata_streak = 0u;
    uint32_t last_lat_frames = 0u;
#endif
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        uint32_t avail = fletch_spsc_queued(&ac->spsc);
        uint32_t take = avail < 256u ? avail : 256u;
        if (take > 0u) {
            take = fletch_spsc_pop(&ac->spsc, buf, take);
        }
        if (take == 0u) {
#if FLETCH_HAVE_PULSE
            if (ac->pa != NULL && pa_has_written && last_lat_frames > 0u) {
                idle_ticks += 1u;
                if (idle_ticks >= 10u) {
                    idle_ticks = 0u;
                    int lat_err = 0;
                    pa_usec_t lat = pa_simple_get_latency(ac->pa, &lat_err);
                    if (lat == (pa_usec_t)-1 && lat_err != 0 && lat_err != PA_ERR_NODATA) {
                        pa_has_written = 0;
                        last_lat_frames = 0u;
                        pa_nodata_streak = 0u;
                        if (!linux_audio_recover(ac)) break;
                        continue;
                    }
                    if (lat != (pa_usec_t)-1) {
                        uint64_t lf = ((uint64_t)lat * (uint64_t)ac->sample_rate) / 1000000ULL;
                        uint32_t lat_frames = (lf > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)lf;
                        pa_nodata_streak = 0u;
                        last_lat_frames = lat_frames;
                        atomic_store_explicit(&ac->pa_latency_frames, lat_frames, memory_order_release);
                    } else {
                        pa_nodata_streak += 1u;
                        if (pa_nodata_streak >= 25u) {
                            pa_nodata_streak = 0u;
                            last_lat_frames = 0u;
                            atomic_store_explicit(&ac->pa_latency_frames, 0u, memory_order_release);
                        }
                    }
                }
            }
#endif
            (void)nanosleep(&slp, NULL);
            continue;
        }
#if FLETCH_HAVE_PULSE
        if (ac->pa != NULL) {
            int pa_err = 0;
            if (pa_simple_write(ac->pa, buf, (size_t)take * 2u * sizeof(float), &pa_err) < 0) {
                pa_has_written = 0;
                pa_lat_ticks = 0u;
                last_lat_frames = 0u;
                pa_nodata_streak = 0u;
                if (!linux_audio_recover(ac)) break;
                continue;
            }
            int need_lat = (!pa_has_written || pa_lat_ticks >= 16u);
            pa_has_written = 1;
            idle_ticks = 0u;
            if (need_lat) {
                pa_lat_ticks = 0u;
                int lat_err = 0;
                pa_usec_t lat = pa_simple_get_latency(ac->pa, &lat_err);
                if (lat == (pa_usec_t)-1 && lat_err != 0 && lat_err != PA_ERR_NODATA) {
                    pa_has_written = 0;
                    last_lat_frames = 0u;
                    pa_nodata_streak = 0u;
                    if (!linux_audio_recover(ac)) break;
                    continue;
                }
                if (lat != (pa_usec_t)-1) {
                    pa_nodata_streak = 0u;
                    uint64_t lf = ((uint64_t)lat * (uint64_t)ac->sample_rate) / 1000000ULL;
                    uint32_t lat_frames = (lf > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)lf;
                    last_lat_frames = lat_frames;
                    atomic_store_explicit(&ac->pa_latency_frames, lat_frames, memory_order_release);
                } else {
                    if (pa_nodata_streak < 25u) pa_nodata_streak += 1u;
                    if (pa_nodata_streak >= 25u) {
                        last_lat_frames = 0u;
                        atomic_store_explicit(&ac->pa_latency_frames, 0u, memory_order_release);
                    }
                }
            } else {
                pa_lat_ticks += 1u;
            }
            continue;
        }
#endif
#if FLETCH_HAVE_ALSA
        if (ac->alsa != NULL) {
            uint32_t off = 0u;
            int fatal = 0;
            while (off < take && !atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
                snd_pcm_sframes_t written = snd_pcm_writei(ac->alsa, buf + (size_t)off * 2u, (snd_pcm_uframes_t)(take - off));
                if (written == -EINTR) {
                    continue;
                }
                if (written == -EPIPE) {
                    if (snd_pcm_prepare(ac->alsa) < 0) {
                        fatal = 1;
                        break;
                    }
                    continue;
                }
                if (written == -ESTRPIPE) {
                    int r = snd_pcm_resume(ac->alsa);
                    if (r == -EAGAIN) {
                        (void)nanosleep(&slp, NULL);
                        continue;
                    }
                    if (r < 0 && snd_pcm_prepare(ac->alsa) < 0) {
                        fatal = 1;
                        break;
                    }
                    continue;
                }
                if (written == -EAGAIN || written == 0) {
                    (void)snd_pcm_wait(ac->alsa, 10);
                    continue;
                }
                if (written < 0) {
                    fatal = 1;
                    break;
                }
                off += (uint32_t)written;
            }
            if (fatal) {
                if (!linux_audio_recover(ac)) break;
            }
        }
#endif
    }
    return NULL;
}
#endif

uint64_t fletch_linux_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)fletch_aligned64_calloc(sizeof(FletchLinuxAudio));
    if (ac == NULL) {
        return 0u;
    }
    atomic_init(&ac->pull_started, 0);
    atomic_init(&ac->stop_req, 0);
    atomic_init(&ac->audio_live, 0);
    atomic_init(&ac->had_live, 0);
    atomic_init(&ac->pa_latency_frames, 0u);
    ac->sample_rate = sr;
    ac->headless = headless_null;
    uint32_t usable_cap = headless_null ? sr : 4096u;
    ac->target_fill = (usable_cap < 1024u) ? (usable_cap / 2u) : 1024u;
    if (ac->target_fill < 128u) ac->target_fill = usable_cap;
    if (!fletch_spsc_init(&ac->spsc, usable_cap)) {
        fletch_aligned64_free(ac);
        return 0u;
    }

    if (!headless_null) {
#if FLETCH_HAVE_PULSE || FLETCH_HAVE_ALSA
        if (linux_audio_open_backend(ac)) {
            atomic_store_explicit(&ac->had_live, 1, memory_order_release);
            if (pthread_create(&ac->worker, NULL, linux_audio_worker, ac) == 0) {
                ac->worker_started = 1;
            } else {
                atomic_store_explicit(&ac->had_live, 0, memory_order_release);
                linux_audio_close_backend(ac);
                atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
            }
        }
#endif
    }
    return (uint64_t)(uintptr_t)ac;
}

__attribute__((weak)) extern uint32_t fletch_linux_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);

int32_t fletch_linux_audio_start_pull(uint64_t handle, uint64_t ctx) {
    if (handle == 0u || ctx == 0u || fletch_linux_audio_pull_cb == NULL) {
        return 0;
    }
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    int expected = 0;
    if (!atomic_compare_exchange_strong_explicit(&ac->pull_started, &expected, 1, memory_order_acq_rel, memory_order_acquire)) {
        return 1;
    }
    ac->pull_ctx = ctx;
    ac->pull_cb = fletch_linux_audio_pull_cb;
    if (pthread_create(&ac->pull_worker, NULL, linux_audio_pull_worker, ac) == 0) {
        return 1;
    }
    ac->pull_ctx = 0u;
    ac->pull_cb = NULL;
    atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    return 0;
}

void fletch_linux_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    atomic_store_explicit(&ac->stop_req, 1, memory_order_release);
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        (void)pthread_join(ac->pull_worker, NULL);
        atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
    }
    if (ac->worker_started) {
        (void)pthread_join(ac->worker, NULL);
        ac->worker_started = 0;
    }
#if FLETCH_HAVE_PULSE || FLETCH_HAVE_ALSA
    linux_audio_close_backend(ac);
#endif
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
    fletch_spsc_destroy(&ac->spsc);
    fletch_aligned64_free(ac);
}

uint32_t fletch_linux_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    if (atomic_load_explicit(&ac->pull_started, memory_order_acquire)) {
        return 0u;
    }
    if (!ac->headless && atomic_load_explicit(&ac->had_live, memory_order_acquire) && !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_push(&ac->spsc, pcm, req);
}

uint32_t fletch_linux_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) return 0u;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    if (!ac->headless) return 0u;
    size_t req_sz = sample_count / 2u;
    uint32_t frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_pop(&ac->spsc, out_pcm, frames);
}

uint32_t fletch_linux_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    if (!ac->headless && atomic_load_explicit(&ac->had_live, memory_order_acquire) && !atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
        return 0u;
    }
    uint64_t q = (uint64_t)fletch_spsc_queued(&ac->spsc) +
        (uint64_t)atomic_load_explicit(&ac->pa_latency_frames, memory_order_acquire);
    return (q > (uint64_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)q;
}

int32_t fletch_linux_audio_is_live(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchLinuxAudio *ac = (FletchLinuxAudio *)(uintptr_t)handle;
    return atomic_load_explicit(&ac->audio_live, memory_order_acquire);
}

int32_t fletch_linux_has_wayland(void) { return FLETCH_HAVE_WAYLAND; }
int32_t fletch_linux_has_x11(void) { return FLETCH_HAVE_X11; }
int32_t fletch_linux_has_vulkan(void) { return FLETCH_HAVE_VULKAN; }
int32_t fletch_linux_has_pulse(void) { return FLETCH_HAVE_PULSE; }
int32_t fletch_linux_has_alsa(void) { return FLETCH_HAVE_ALSA; }

uint32_t fletch_linux_window_backend(uint64_t handle) {
    if (handle == 0u) return FLETCH_BACKEND_HEADLESS;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->backend;
}

uint32_t fletch_linux_vulkan_devices(uint64_t handle) {
    if (handle == 0u) return 0u;
    return ((FletchLinuxWindow *)(uintptr_t)handle)->vk_device_count;
}

#if FLETCH_HAVE_JOYSTICK && FLETCH_HAVE_FF_RUMBLE
static int linux_open_evdev_for_js(size_t js_idx) {
    char dirpath[64];
    (void)snprintf(dirpath, sizeof(dirpath), "/sys/class/input/js%zu/device", js_idx);
    DIR *dir = opendir(dirpath);
    if (dir == NULL) return -1;
    int found_fd = -1;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "event", 5u) != 0) continue;
        char evpath[96];
        (void)snprintf(evpath, sizeof(evpath), "/dev/input/%s", ent->d_name);
        int fd = open(evpath, O_RDWR | O_NONBLOCK);
        if (fd < 0) continue;
        unsigned long ff_bits[(FF_MAX / (sizeof(unsigned long) * 8u)) + 1u];
        memset(ff_bits, 0, sizeof(ff_bits));
        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ff_bits)), ff_bits) >= 0) {
            size_t bit_w = (size_t)FF_RUMBLE / (sizeof(unsigned long) * 8u);
            size_t bit_b = (size_t)FF_RUMBLE % (sizeof(unsigned long) * 8u);
            if ((ff_bits[bit_w] & (1UL << bit_b)) != 0UL) {
                found_fd = fd;
                break;
            }
        }
        (void)close(fd);
    }
    closedir(dir);
    return found_fd;
}
#endif

static void linux_stop_all_rumble(FletchLinuxWindow *win) {
#if FLETCH_HAVE_JOYSTICK && FLETCH_HAVE_FF_RUMBLE
    if (win == NULL) return;
    for (size_t i = 0u; i < 4u; i++) {
        if (win->js_ev_fds[i] >= 0 && win->js_ff_id[i] >= 0 && win->js_ff_active[i] != 0u) {
            struct input_event stop_ev;
            memset(&stop_ev, 0, sizeof(stop_ev));
            stop_ev.type = EV_FF;
            stop_ev.code = (uint16_t)win->js_ff_id[i];
            stop_ev.value = 0;
            ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
            if (wr == (ssize_t)sizeof(stop_ev) || (wr < 0 && (errno == ENODEV || errno == EBADF))) {
                win->js_ff_active[i] = 0u;
                win->js_ff_end_ns[i] = 0u;
            } else {
                /* Transient EAGAIN/EINTR/short write: expire deadline so next poll retries stop. */
                win->js_ff_active[i] = 1u;
                win->js_ff_end_ns[i] = 0u;
            }
        } else {
            win->js_ff_active[i] = 0u;
            win->js_ff_end_ns[i] = 0u;
        }
    }
#else
    (void)win;
#endif
}

int32_t fletch_linux_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
#if FLETCH_HAVE_JOYSTICK && FLETCH_HAVE_FF_RUMBLE
    if (handle == 0u || pad >= 4u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    size_t i = (size_t)pad;
    if (win->js_fds[i] < 0) return 0;
    float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
    float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
    float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
    if ((dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) && win->js_ev_fds[i] < 0) {
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 1;
    }
    if (win->js_ev_fds[i] < 0) {
        win->js_ev_fds[i] = linux_open_evdev_for_js(i);
    }
    if (win->js_ev_fds[i] < 0) return 0;
    if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
        if (win->js_ff_id[i] >= 0) {
            struct input_event stop_ev;
            memset(&stop_ev, 0, sizeof(stop_ev));
            stop_ev.type = EV_FF;
            stop_ev.code = (uint16_t)win->js_ff_id[i];
            stop_ev.value = 0;
            ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
            (void)wr;
        }
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 1;
    }
    struct ff_effect eff;
    memset(&eff, 0, sizeof(eff));
    eff.type = FF_RUMBLE;
    eff.id = (int16_t)win->js_ff_id[i];
    eff.u.rumble.strong_magnitude = (uint16_t)(lm * 65535.0f + 0.5f);
    eff.u.rumble.weak_magnitude = (uint16_t)(rm * 65535.0f + 0.5f);
    uint32_t dur_ms = (uint32_t)(dur * 1000.0f + 0.5f);
    if (dur_ms == 0u) dur_ms = 1u;
    if (dur_ms > 60000u) dur_ms = 60000u;
    eff.replay.length = (uint16_t)dur_ms;
    eff.replay.delay = 0u;
    if (ioctl(win->js_ev_fds[i], EVIOCSFF, &eff) < 0) {
        return 0;
    }
    win->js_ff_id[i] = (int)eff.id;
    struct input_event play_ev;
    memset(&play_ev, 0, sizeof(play_ev));
    play_ev.type = EV_FF;
    play_ev.code = (uint16_t)eff.id;
    play_ev.value = 1;
    if (write(win->js_ev_fds[i], &play_ev, sizeof(play_ev)) != (ssize_t)sizeof(play_ev)) {
        struct input_event stop_ev;
        memset(&stop_ev, 0, sizeof(stop_ev));
        stop_ev.type = EV_FF;
        stop_ev.code = (uint16_t)eff.id;
        stop_ev.value = 0;
        ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
        (void)wr;
        win->js_ff_active[i] = 0u;
        win->js_ff_end_ns[i] = 0u;
        return 0;
    }
    win->js_ff_active[i] = 1u;
    win->js_ff_end_ns[i] = fletch_linux_now_ns() + (uint64_t)((double)dur * 1000000000.0);
    return 1;
#else
    (void)handle; (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
    return 0;
#endif
}

uint32_t fletch_linux_poll_gamepads(uint64_t handle, FletchLinuxGamepad *out_pads, size_t cap) {
    if (handle == 0u || out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchLinuxGamepad));
#if FLETCH_HAVE_JOYSTICK
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    uint32_t count = 0u;
    for (size_t i = 0u; i < max_pads; i++) {
        if (win->js_fds[i] < 0) {
            uint64_t now_p = fletch_linux_now_ns();
            if (now_p < win->js_next_probe_ns[i]) continue;
            char path[32];
            (void)snprintf(path, sizeof(path), "/dev/input/js%zu", i);
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd < 0) {
                win->js_next_probe_ns[i] = now_p + 500000000ULL;
            } else {
                win->js_fds[i] = fd;
                memset(&win->js_state[i], 0, sizeof(FletchLinuxGamepad));
                win->js_state[i].connected = 1u;
                char namebuf[64];
                memset(namebuf, 0, sizeof(namebuf));
                if (ioctl(fd, JSIOCGNAME(63), namebuf) >= 0) {
                    namebuf[63] = '\0';
                    size_t nlen = strnlen(namebuf, 63u);
                    size_t cp = linux_utf8_trunc_len(namebuf, nlen, 63u);
                    if (cp > 0u) memcpy(win->js_state[i].name, namebuf, cp);
                    win->js_state[i].name[cp] = 0u;
                }
                uint8_t naxes = 0u, nbtns = 0u;
                win->js_axes_count[i] = 0u;
                win->js_btn_count[i] = 0u;
                if (ioctl(fd, JSIOCGAXES, &naxes) >= 0 && naxes > 0u) {
                    uint8_t tmp_ax[256];
                    memset(tmp_ax, 0xFF, sizeof(tmp_ax));
                    if (ioctl(fd, JSIOCGAXMAP, tmp_ax) >= 0) {
                        uint8_t cap_a = naxes < 64u ? naxes : 64u;
                        memcpy(win->js_axmap[i], tmp_ax, cap_a);
                        win->js_axes_count[i] = cap_a;
                    }
                }
                if (ioctl(fd, JSIOCGBUTTONS, &nbtns) >= 0 && nbtns > 0u) {
                    uint16_t tmp_bn[512];
                    memset(tmp_bn, 0, sizeof(tmp_bn));
                    if (ioctl(fd, JSIOCGBTNMAP, tmp_bn) >= 0) {
                        uint8_t cap_b = nbtns < 128u ? nbtns : 128u;
                        memcpy(win->js_btnmap[i], tmp_bn, (size_t)cap_b * sizeof(uint16_t));
                        win->js_btn_count[i] = cap_b;
                    }
                }
            }
        }
        if (win->js_fds[i] >= 0) {
            struct js_event ev;
            errno = 0;
            ssize_t n = 0;
            while ((n = read(win->js_fds[i], &ev, sizeof(ev))) == (ssize_t)sizeof(ev)) {
                uint8_t t = ev.type & (uint8_t)~JS_EVENT_INIT;
                if (t == JS_EVENT_BUTTON) {
                    int b_idx = -1;
                    if (ev.number < win->js_btn_count[i]) {
                        uint16_t code = win->js_btnmap[i][ev.number];
                        switch (code) {
                            case 0x130u: b_idx = 0; break;  /* BTN_SOUTH / A */
                            case 0x131u: b_idx = 1; break;  /* BTN_EAST / B */
                            case 0x133u: b_idx = 2; break;  /* BTN_NORTH / X on xpad */
                            case 0x134u: b_idx = 3; break;  /* BTN_WEST / Y on xpad */
                            case 0x136u: b_idx = 4; break;  /* BTN_TL */
                            case 0x137u: b_idx = 5; break;  /* BTN_TR */
                            case 0x13au: b_idx = 6; break;  /* BTN_SELECT */
                            case 0x13bu: b_idx = 7; break;  /* BTN_START */
                            case 0x13cu: b_idx = 8; break;  /* BTN_MODE */
                            case 0x13du: b_idx = 9; break;  /* BTN_THUMBL */
                            case 0x13eu: b_idx = 10; break; /* BTN_THUMBR */
                            case 0x220u: b_idx = 11; break; /* BTN_DPAD_UP */
                            case 0x223u: b_idx = 12; break; /* BTN_DPAD_RIGHT */
                            case 0x221u: b_idx = 13; break; /* BTN_DPAD_DOWN */
                            case 0x222u: b_idx = 14; break; /* BTN_DPAD_LEFT */
                            default: break;
                        }
                    } else if (ev.number < 16u) {
                        b_idx = (int)ev.number;
                    }
                    if (b_idx >= 0 && b_idx < 16) {
                        win->js_state[i].buttons[b_idx] = ev.value != 0 ? 1u : 0u;
                    }
                } else if (t == JS_EVENT_AXIS) {
                    uint8_t acode = (ev.number < win->js_axes_count[i]) ? win->js_axmap[i][ev.number] : 0xFFu;
                    if (acode == 0xFFu) {
                        /* Fallback standard xpad / Steam Deck joydev axis order */
                        static const uint8_t kXpadAxes[8] = { 0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x10u, 0x11u };
                        if (ev.number < 8u) acode = kXpadAxes[ev.number];
                    }
                    float v = (float)ev.value / 32767.0f;
                    if (v < -1.0f) v = -1.0f;
                    if (v > 1.0f) v = 1.0f;
                    switch (acode) {
                        case 0x00u: win->js_state[i].axes[0] = v; break; /* ABS_X */
                        case 0x01u: win->js_state[i].axes[1] = v; break; /* ABS_Y */
                        case 0x03u: win->js_state[i].axes[2] = v; break; /* ABS_RX */
                        case 0x04u: win->js_state[i].axes[3] = v; break; /* ABS_RY */
                        case 0x02u: /* ABS_Z (LT) */
                        case 0x0au: /* ABS_BRAKE */ {
                            float tr = (v + 1.0f) * 0.5f;
                            if (tr < 0.0f) tr = 0.0f;
                            if (tr > 1.0f) tr = 1.0f;
                            win->js_state[i].axes[4] = tr;
                            break;
                        }
                        case 0x05u: /* ABS_RZ (RT) */
                        case 0x09u: /* ABS_GAS */ {
                            float tr = (v + 1.0f) * 0.5f;
                            if (tr < 0.0f) tr = 0.0f;
                            if (tr > 1.0f) tr = 1.0f;
                            win->js_state[i].axes[5] = tr;
                            break;
                        }
                        case 0x10u: /* ABS_HAT0X */
                            win->js_state[i].buttons[14] = (ev.value < -16384) ? 1u : 0u; /* DpadLeft */
                            win->js_state[i].buttons[12] = (ev.value >  16384) ? 1u : 0u; /* DpadRight */
                            break;
                        case 0x11u: /* ABS_HAT0Y */
                            win->js_state[i].buttons[11] = (ev.value < -16384) ? 1u : 0u; /* DpadUp */
                            win->js_state[i].buttons[13] = (ev.value >  16384) ? 1u : 0u; /* DpadDown */
                            break;
                        default: break;
                    }
                }
                errno = 0;
            }
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
#if FLETCH_HAVE_FF_RUMBLE
                if (win->js_ev_fds[i] >= 0) {
                    if (win->js_ff_id[i] >= 0) {
                        (void)ioctl(win->js_ev_fds[i], EVIOCRMFF, win->js_ff_id[i]);
                        win->js_ff_id[i] = -1;
                    }
                    win->js_ff_active[i] = 0u;
                    win->js_ff_end_ns[i] = 0u;
                    (void)close(win->js_ev_fds[i]);
                    win->js_ev_fds[i] = -1;
                }
#endif
                (void)close(win->js_fds[i]);
                win->js_fds[i] = -1;
                win->js_next_probe_ns[i] = fletch_linux_now_ns() + 500000000ULL;
                win->js_state[i].connected = 0u;
            }
#if FLETCH_HAVE_FF_RUMBLE
            if (win->js_ff_active[i] && win->js_ev_fds[i] >= 0 && win->js_ff_id[i] >= 0) {
                uint64_t now_ns = fletch_linux_now_ns();
                if (now_ns >= win->js_ff_end_ns[i]) {
                    struct input_event stop_ev;
                    memset(&stop_ev, 0, sizeof(stop_ev));
                    stop_ev.type = EV_FF;
                    stop_ev.code = (uint16_t)win->js_ff_id[i];
                    stop_ev.value = 0;
                    ssize_t wr = write(win->js_ev_fds[i], &stop_ev, sizeof(stop_ev));
                    (void)wr;
                    win->js_ff_active[i] = 0u;
                    win->js_ff_end_ns[i] = 0u;
                }
            }
#endif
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

static pthread_mutex_t g_fletch_clip_mu = PTHREAD_MUTEX_INITIALIZER;
static uint8_t g_fletch_clip_buf[65536];
static size_t g_fletch_clip_len = 0u;

static int32_t fletch_linux_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`') return 0;
    }
    if (n > 7u && strncasecmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && strncasecmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && strncasecmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_linux_is_safe_app_name(const char *name) {
    if (name == NULL) return 0;
    size_t n = strnlen(name, 129u);
    if (n == 0u || n > 128u) return 0;
    if ((n == 1u && name[0] == '.') || (n == 2u && name[0] == '.' && name[1] == '.')) return 0;
    if (name[0] == ' ' || name[n - 1u] == ' ') return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)name[i];
        int ok = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')
            || b == '.' || b == '_' || b == '-' || b == ' ';
        if (!ok) return 0;
    }
    return 1;
}

static int32_t fletch_linux_has_display(void) {
    const char *wl = getenv("WAYLAND_DISPLAY");
    const char *x11 = getenv("DISPLAY");
    return (wl != NULL && wl[0] != '\0') || (x11 != NULL && x11[0] != '\0');
}

static int64_t fletch_linux_mono_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (int64_t)ts.tv_sec * 1000 + (int64_t)(ts.tv_nsec / 1000000);
}

static int32_t fletch_linux_wait_child(pid_t pid, int64_t deadline_ms, int *out_status) {
    *out_status = 0;
    for (;;) {
        pid_t r = waitpid(pid, out_status, WNOHANG);
        if (r == pid) return 1;
        if (r < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        int64_t now = fletch_linux_mono_ms();
        if (deadline_ms > 0 && now >= deadline_ms) {
            (void)kill(pid, SIGKILL);
            while (waitpid(pid, out_status, 0) < 0 && errno == EINTR) {}
            return 0;
        }
        struct timespec slp = { 0, 10000000 }; /* 10ms */
        (void)nanosleep(&slp, NULL);
    }
}

static size_t linux_utf8_trim_trailing_incomplete(const uint8_t *buf, size_t len) {
    if (len == 0u) return 0u;
    size_t i = len;
    size_t cont = 0u;
    while (i > 0u && cont < 3u && (buf[i - 1u] & 0xC0u) == 0x80u) {
        i -= 1u;
        cont += 1u;
    }
    if (i == 0u) return 0u;
    uint8_t lead = buf[i - 1u];
    size_t need = 1u;
    if ((lead & 0x80u) == 0x00u) need = 1u;
    else if ((lead & 0xE0u) == 0xC0u) need = 2u;
    else if ((lead & 0xF0u) == 0xE0u) need = 3u;
    else if ((lead & 0xF8u) == 0xF0u) need = 4u;
    else return i - 1u;
    size_t have = len - (i - 1u);
    if (have < need) return i - 1u;
    return len;
}

static int32_t fletch_linux_run_capture(char *const argv[], uint8_t *out, size_t cap, int32_t *out_len) {
    *out_len = 0;
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[0]);
        (void)dup2(pfd[1], STDOUT_FILENO);
        (void)close(pfd[1]);
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            (void)dup2(dn, STDERR_FILENO);
            (void)close(dn);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    (void)close(pfd[1]);
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);
    int64_t deadline_ms = fletch_linux_mono_ms() + 2000;
    size_t got = 0u;
    int timed_out = 0;
    int truncated = 0;
    while (got < cap) {
        int64_t rem = deadline_ms - fletch_linux_mono_ms();
        if (rem <= 0) { timed_out = 1; break; }
        struct pollfd p = { .fd = pfd[0], .events = POLLIN, .revents = 0 };
        int pr = poll(&p, 1, (int)rem);
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (pr == 0) { timed_out = 1; break; }
        ssize_t n = read(pfd[0], out + got, cap - got);
        if (n > 0) {
            got += (size_t)n;
        } else if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        } else {
            break;
        }
    }
    if (!timed_out && got == cap && cap > 0u) {
        int64_t rem = deadline_ms - fletch_linux_mono_ms();
        if (rem > 0) {
            struct pollfd p = { .fd = pfd[0], .events = POLLIN, .revents = 0 };
            int pr = poll(&p, 1, (int)(rem > 100 ? 100 : rem));
            if (pr > 0) {
                uint8_t probe = 0u;
                ssize_t pn = read(pfd[0], &probe, 1u);
                if (pn > 0) truncated = 1;
            }
        }
    }
    (void)close(pfd[0]);
    int status = 0;
    if (timed_out) {
        (void)kill(pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        return 0;
    }
    if (!fletch_linux_wait_child(pid, deadline_ms, &status)) {
        if (!truncated) return 0;
    }
    if (!truncated) {
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return 0;
    } else {
        /* Early pipe close after filling cap may terminate child with SIGPIPE or EPIPE exit. */
        if (WIFEXITED(status) && WEXITSTATUS(status) == 127) return 0;
        got = linux_utf8_trim_trailing_incomplete(out, got);
    }
    *out_len = (got > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)got;
    return 1;
}

static int32_t fletch_linux_run_stdin(char *const argv[], const uint8_t *data, size_t len) {
    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[1]);
        if (pfd[0] != STDIN_FILENO) {
            (void)dup2(pfd[0], STDIN_FILENO);
            (void)close(pfd[0]);
        }
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            if (dn != STDOUT_FILENO) (void)dup2(dn, STDOUT_FILENO);
            if (dn != STDERR_FILENO) (void)dup2(dn, STDERR_FILENO);
            if (dn != STDOUT_FILENO && dn != STDERR_FILENO) (void)close(dn);
        }
        execvp(argv[0], argv);
        _exit(127);
    }
    (void)close(pfd[0]);
    int fl = fcntl(pfd[1], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[1], F_SETFL, fl | O_NONBLOCK);
    sigset_t sp_set, sp_old, sp_pend;
    sigemptyset(&sp_set);
    sigaddset(&sp_set, SIGPIPE);
    int sp_masked = (pthread_sigmask(SIG_BLOCK, &sp_set, &sp_old) == 0);
    int sp_was_pending = 0;
    if (sp_masked) {
        sigemptyset(&sp_pend);
        if (sigpending(&sp_pend) == 0 && sigismember(&sp_pend, SIGPIPE)) sp_was_pending = 1;
    }
    int64_t deadline_ms = fletch_linux_mono_ms() + 2000;
    size_t sent = 0u;
    int timed_out = 0;
    while (sent < len) {
        int64_t rem = deadline_ms - fletch_linux_mono_ms();
        if (rem <= 0) { timed_out = 1; break; }
        struct pollfd p = { .fd = pfd[1], .events = POLLOUT, .revents = 0 };
        int pr = poll(&p, 1, (int)rem);
        if (pr < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (pr == 0) { timed_out = 1; break; }
        ssize_t n = write(pfd[1], data + sent, len - sent);
        if (n > 0) {
            sent += (size_t)n;
        } else if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        } else {
            break;
        }
    }
    (void)close(pfd[1]);
    if (sp_masked) {
        if (!sp_was_pending) {
            struct timespec ts = { 0, 0 };
            (void)sigtimedwait(&sp_set, NULL, &ts);
        }
        (void)pthread_sigmask(SIG_SETMASK, &sp_old, NULL);
    }
    int status = 0;
    if (timed_out) {
        (void)kill(pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        return 0;
    }
    if (!fletch_linux_wait_child(pid, deadline_ms, &status)) return 0;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int32_t fletch_linux_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    if (fletch_linux_has_display()) {
        int32_t n = 0;
        const char *wl = getenv("WAYLAND_DISPLAY");
        if (wl != NULL && wl[0] != '\0') {
            char *argv[] = { (char *)"wl-paste", (char *)"--no-newline", NULL };
            if (fletch_linux_run_capture(argv, out_utf8, cap, &n)) return n;
        }
        char *xargv[] = { (char *)"xclip", (char *)"-selection", (char *)"clipboard", (char *)"-o", NULL };
        if (fletch_linux_run_capture(xargv, out_utf8, cap, &n)) return n;
        char *sargv[] = { (char *)"xsel", (char *)"--clipboard", (char *)"--output", NULL };
        if (fletch_linux_run_capture(sargv, out_utf8, cap, &n)) return n;
    }
    (void)pthread_mutex_lock(&g_fletch_clip_mu);
    size_t cp = linux_utf8_trunc_len((const char *)g_fletch_clip_buf, g_fletch_clip_len, cap);
    if (cp > 0u) memcpy(out_utf8, g_fletch_clip_buf, cp);
    (void)pthread_mutex_unlock(&g_fletch_clip_mu);
    return (int32_t)cp;
}

int32_t fletch_linux_clipboard_set(const uint8_t *utf8, size_t len) {
    if (utf8 == NULL) len = 0u;
    const uint8_t *src = (utf8 != NULL) ? utf8 : (const uint8_t *)"";
    int ok = 1;
    if (fletch_linux_has_display()) {
        ok = 0;
        const char *wl = getenv("WAYLAND_DISPLAY");
        if (wl != NULL && wl[0] != '\0') {
            char *argv[] = { (char *)"wl-copy", NULL };
            if (fletch_linux_run_stdin(argv, src, len)) ok = 1;
        }
        if (!ok) {
            char *xargv[] = { (char *)"xclip", (char *)"-selection", (char *)"clipboard", NULL };
            if (fletch_linux_run_stdin(xargv, src, len)) ok = 1;
        }
        if (!ok) {
            char *sargv[] = { (char *)"xsel", (char *)"--clipboard", (char *)"--input", NULL };
            if (fletch_linux_run_stdin(sargv, src, len)) ok = 1;
        }
    }
    (void)pthread_mutex_lock(&g_fletch_clip_mu);
    size_t cp = linux_utf8_trunc_len((const char *)src, len, sizeof(g_fletch_clip_buf));
    if (cp > 0u) memcpy(g_fletch_clip_buf, src, cp);
    g_fletch_clip_len = cp;
    (void)pthread_mutex_unlock(&g_fletch_clip_mu);
    return ok ? 1 : 0;
}

static int fletch_linux_hex_digit(uint8_t b) {
    if (b >= '0' && b <= '9') return (int)(b - '0');
    if (b >= 'a' && b <= 'f') return 10 + (int)(b - 'a');
    if (b >= 'A' && b <= 'F') return 10 + (int)(b - 'A');
    return -1;
}

int32_t fletch_linux_decode_uri_list(const uint8_t *in_bytes, size_t in_len, uint8_t *out_utf8, size_t cap) {
    if (in_bytes == NULL || out_utf8 == NULL || cap == 0u) return 0;
    size_t pos = 0u, wpos = 0u;
    while (pos < in_len && wpos < cap) {
        while (pos < in_len && (in_bytes[pos] == '\r' || in_bytes[pos] == '\n' || in_bytes[pos] == ' ' || in_bytes[pos] == '\t')) pos++;
        if (pos >= in_len) break;
        size_t lend = pos;
        while (lend < in_len && in_bytes[lend] != '\r' && in_bytes[lend] != '\n') lend++;
        if (in_bytes[pos] == '#') { pos = lend; continue; }
        size_t start = pos;
        if (lend - start > 16u && strncasecmp((const char *)(in_bytes + start), "file://localhost", 16u) == 0 &&
            in_bytes[start + 16u] == '/') {
            start += 16u;
        } else if (lend - start >= 7u && strncasecmp((const char *)(in_bytes + start), "file://", 7u) == 0) {
            if (lend - start == 7u || in_bytes[start + 7u] != '/') {
                pos = lend;
                continue;
            }
            start += 7u;
        }
        if (wpos > 0u && wpos < cap) out_utf8[wpos++] = '\n';
        for (size_t i = start; i < lend && wpos < cap; i++) {
            if (in_bytes[i] == '%' && i + 2u < lend) {
                int h0 = fletch_linux_hex_digit(in_bytes[i + 1u]);
                int h1 = fletch_linux_hex_digit(in_bytes[i + 2u]);
                if (h0 >= 0 && h1 >= 0) {
                    uint8_t dec = (uint8_t)((h0 << 4) | h1);
                    if (dec != 0u) out_utf8[wpos++] = dec;
                    i += 2u;
                    continue;
                }
            }
            if (in_bytes[i] != 0u) out_utf8[wpos++] = in_bytes[i];
        }
        if (wpos == cap && (pos < in_len && lend < in_len)) {
            wpos = linux_utf8_trunc_len((const char *)out_utf8, wpos, cap - 1u);
        }
        pos = lend;
    }
    return (wpos > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)wpos;
}

int32_t fletch_linux_format_dialog_filter(int32_t kind, const char *filter_spec, uint8_t *out_utf8, size_t cap) {
    if (filter_spec == NULL || filter_spec[0] == '\0' || out_utf8 == NULL || cap == 0u) return 0;
    size_t wpos = 0u;
    const char *p = filter_spec;
    int wrote_any = 0;
    while (*p != '\0' && wpos + 8u < cap) {
        const char *semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        const char *bar = (const char *)memchr(p, '|', len);
        if (bar != NULL) {
            size_t nlen = (size_t)(bar - p);
            const char *exts = bar + 1;
            size_t elen = len - nlen - 1u;
            if (nlen > 0u && elen > 0u) {
                if (wrote_any) {
                    if (kind == 1) {
                        if (wpos + 2u >= cap) break;
                        out_utf8[wpos++] = ';'; out_utf8[wpos++] = ';';
                    } else {
                        out_utf8[wpos++] = '\n';
                    }
                }
                size_t nc = nlen < (cap - wpos - 4u) ? nlen : (cap - wpos - 4u);
                memcpy(out_utf8 + wpos, p, nc);
                wpos += nc;
                if (kind == 1) {
                    if (wpos + 2u < cap) { out_utf8[wpos++] = ' '; out_utf8[wpos++] = '('; }
                } else {
                    if (wpos + 3u < cap) { out_utf8[wpos++] = ' '; out_utf8[wpos++] = '|'; out_utf8[wpos++] = ' '; }
                }
                const char *ep = exts;
                const char *eend = exts + elen;
                int wrote_ext = 0;
                while (ep < eend && wpos + 4u < cap) {
                    const char *cm = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    size_t tok = cm ? (size_t)(cm - ep) : (size_t)(eend - ep);
                    if (tok > 0u) {
                        if (wrote_ext && wpos + 1u < cap) out_utf8[wpos++] = ' ';
                        if (ep[0] != '*' && wpos + 2u < cap) { out_utf8[wpos++] = '*'; out_utf8[wpos++] = '.'; }
                        size_t tc = tok < (cap - wpos - 1u) ? tok : (cap - wpos - 1u);
                        memcpy(out_utf8 + wpos, ep, tc);
                        wpos += tc;
                        wrote_ext = 1;
                    }
                    if (!cm) break;
                    ep = cm + 1;
                }
                if (kind == 1 && wpos + 1u < cap) out_utf8[wpos++] = ')';
                wrote_any = 1;
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    return (int32_t)wpos;
}

static int fletch_linux_exe_in_path(const char *name, char *out_path, size_t out_cap) {
    if (name == NULL || name[0] == '\0') return 0;
    const char *path_env = getenv("PATH");
    if (path_env == NULL || path_env[0] == '\0') return 0;
    char cand[2048];
    const char *p = path_env;
    while (*p != '\0') {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        if (len > 0u && len + strlen(name) + 2u < sizeof(cand)) {
            memcpy(cand, p, len);
            cand[len] = '/';
            strcpy(cand + len + 1u, name);
            if (access(cand, X_OK) == 0) {
                if (out_path != NULL && out_cap > 0u) {
                    size_t cl = strnlen(cand, sizeof(cand) - 1u);
                    if (cl >= out_cap) return 0;
                    memcpy(out_path, cand, cl + 1u);
                }
                return 1;
            }
        }
        if (!colon) break;
        p = colon + 1;
    }
    return 0;
}

typedef struct FletchDBusError { uint64_t _opaque[16]; } FletchDBusError;
typedef struct FletchDBusIter  { uint64_t _opaque[16]; } FletchDBusIter;
typedef struct FletchDBusApi {
    void *lib;
    int (*threads_init_default)(void);
    void (*error_init)(FletchDBusError *);
    int (*error_is_set)(const FletchDBusError *);
    void (*error_free)(FletchDBusError *);
    void *(*bus_get_private)(int, FletchDBusError *);
    void (*conn_set_exit_on_disconnect)(void *, int);
    void (*conn_close)(void *);
    void (*conn_unref)(void *);
    void (*bus_add_match)(void *, const char *, FletchDBusError *);
    void (*bus_remove_match)(void *, const char *, FletchDBusError *);
    void *(*msg_new_method_call)(const char *, const char *, const char *, const char *);
    void (*msg_unref)(void *);
    void (*iter_init_append)(void *, FletchDBusIter *);
    int (*iter_append_basic)(FletchDBusIter *, int, const void *);
    int (*iter_append_fixed_array)(FletchDBusIter *, int, const void *, int);
    int (*iter_open_container)(FletchDBusIter *, int, const char *, FletchDBusIter *);
    int (*iter_close_container)(FletchDBusIter *, FletchDBusIter *);
    void *(*conn_send_with_reply_and_block)(void *, void *, int, FletchDBusError *);
    int (*msg_get_args)(void *, FletchDBusError *, int, ...);
    int (*conn_read_write)(void *, int);
    void *(*conn_pop_message)(void *);
    int (*msg_is_signal)(void *, const char *, const char *);
    const char *(*msg_get_path)(void *);
    int (*iter_init)(void *, FletchDBusIter *);
    int (*iter_get_arg_type)(FletchDBusIter *);
    void (*iter_get_basic)(FletchDBusIter *, void *);
    int (*iter_next)(FletchDBusIter *);
    void (*iter_recurse)(FletchDBusIter *, FletchDBusIter *);
} FletchDBusApi;

static pthread_once_t g_dbus_once = PTHREAD_ONCE_INIT;
static FletchDBusApi g_dbus;
static int g_dbus_ok = 0;

static void fletch_load_dbus_once(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if (lib == NULL) return;
    FletchDBusApi a;
    memset(&a, 0, sizeof(a));
    a.lib = lib;
#define LOAD_DBUS(field, sym) do { \
    union { void *p; __typeof__(a.field) fn; } u_; \
    u_.p = dlsym(lib, sym); \
    a.field = u_.fn; \
    if (a.field == NULL) { (void)dlclose(lib); return; } \
} while (0)
    LOAD_DBUS(threads_init_default, "dbus_threads_init_default");
    LOAD_DBUS(error_init, "dbus_error_init");
    LOAD_DBUS(error_is_set, "dbus_error_is_set");
    LOAD_DBUS(error_free, "dbus_error_free");
    LOAD_DBUS(bus_get_private, "dbus_bus_get_private");
    LOAD_DBUS(conn_set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect");
    LOAD_DBUS(conn_close, "dbus_connection_close");
    LOAD_DBUS(conn_unref, "dbus_connection_unref");
    LOAD_DBUS(bus_add_match, "dbus_bus_add_match");
    LOAD_DBUS(bus_remove_match, "dbus_bus_remove_match");
    LOAD_DBUS(msg_new_method_call, "dbus_message_new_method_call");
    LOAD_DBUS(msg_unref, "dbus_message_unref");
    LOAD_DBUS(iter_init_append, "dbus_message_iter_init_append");
    LOAD_DBUS(iter_append_basic, "dbus_message_iter_append_basic");
    LOAD_DBUS(iter_append_fixed_array, "dbus_message_iter_append_fixed_array");
    LOAD_DBUS(iter_open_container, "dbus_message_iter_open_container");
    LOAD_DBUS(iter_close_container, "dbus_message_iter_close_container");
    LOAD_DBUS(conn_send_with_reply_and_block, "dbus_connection_send_with_reply_and_block");
    LOAD_DBUS(msg_get_args, "dbus_message_get_args");
    LOAD_DBUS(conn_read_write, "dbus_connection_read_write");
    LOAD_DBUS(conn_pop_message, "dbus_connection_pop_message");
    LOAD_DBUS(msg_is_signal, "dbus_message_is_signal");
    LOAD_DBUS(msg_get_path, "dbus_message_get_path");
    LOAD_DBUS(iter_init, "dbus_message_iter_init");
    LOAD_DBUS(iter_get_arg_type, "dbus_message_iter_get_arg_type");
    LOAD_DBUS(iter_get_basic, "dbus_message_iter_get_basic");
    LOAD_DBUS(iter_next, "dbus_message_iter_next");
    LOAD_DBUS(iter_recurse, "dbus_message_iter_recurse");
#undef LOAD_DBUS
    (void)a.threads_init_default();
    g_dbus = a;
    g_dbus_ok = 1;
}

/* DBus type ASCII codes per dbus-protocol.h */
#define FDBUS_TYPE_BYTE        ((int)'y')
#define FDBUS_TYPE_UINT32      ((int)'u')
#define FDBUS_TYPE_STRING      ((int)'s')
#define FDBUS_TYPE_OBJECT_PATH ((int)'o')
#define FDBUS_TYPE_ARRAY       ((int)'a')
#define FDBUS_TYPE_STRUCT      ((int)'r')
#define FDBUS_TYPE_VARIANT     ((int)'v')
#define FDBUS_TYPE_DICT_ENTRY  ((int)'e')
#define FDBUS_TYPE_INVALID     ((int)'\0')

static int32_t fletch_linux_try_portal_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    (void)pthread_once(&g_dbus_once, fletch_load_dbus_once);
    if (!g_dbus_ok) return -1;
    FletchDBusError err;
    g_dbus.error_init(&err);
    void *conn = g_dbus.bus_get_private(0 /* DBUS_BUS_SESSION */, &err);
    if (conn == NULL || g_dbus.error_is_set(&err)) {
        g_dbus.error_free(&err);
        if (conn != NULL) { g_dbus.conn_close(conn); g_dbus.conn_unref(conn); }
        return -1;
    }
    g_dbus.conn_set_exit_on_disconnect(conn, 0);
    const char *match_rule = "type='signal',interface='org.freedesktop.portal.Request',member='Response'";
    int match_added = 0;
    const char *method = is_save ? "SaveFile" : "OpenFile";
    void *msg = g_dbus.msg_new_method_call(
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.FileChooser",
        method
    );
    if (msg == NULL) { g_dbus.conn_close(conn); g_dbus.conn_unref(conn); return -1; }
    const char *parent = "";
    const char *ttl = (title != NULL && title[0] != '\0') ? title : (is_save ? "Save File" : "Open File");
    FletchDBusIter it, arr;
    g_dbus.iter_init_append(msg, &it);
    g_dbus.iter_append_basic(&it, FDBUS_TYPE_STRING, &parent);
    g_dbus.iter_append_basic(&it, FDBUS_TYPE_STRING, &ttl);
    g_dbus.iter_open_container(&it, FDBUS_TYPE_ARRAY, "{sv}", &arr);
    if (is_save && default_name != NULL && default_name[0] != '\0') {
        FletchDBusIter ent, val;
        const char *k = "current_name";
        g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
        g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
        g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "s", &val);
        g_dbus.iter_append_basic(&val, FDBUS_TYPE_STRING, &default_name);
        g_dbus.iter_close_container(&ent, &val);
        g_dbus.iter_close_container(&arr, &ent);
    }
    if (default_dir != NULL && default_dir[0] != '\0') {
        FletchDBusIter ent, val, bytes_arr;
        const char *k = "current_folder";
        const char *dir_ptr = default_dir;
        int dir_len = (int)strlen(default_dir) + 1; /* include trailing NUL per Portal spec */
        g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
        g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
        g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "ay", &val);
        g_dbus.iter_open_container(&val, FDBUS_TYPE_ARRAY, "y", &bytes_arr);
        g_dbus.iter_append_fixed_array(&bytes_arr, FDBUS_TYPE_BYTE, &dir_ptr, dir_len);
        g_dbus.iter_close_container(&val, &bytes_arr);
        g_dbus.iter_close_container(&ent, &val);
        g_dbus.iter_close_container(&arr, &ent);
    }
    if (filter_spec != NULL && filter_spec[0] != '\0') {
        int any_filter = 0;
        const char *fp_scan = filter_spec;
        while (*fp_scan != '\0') {
            const char *semi = strchr(fp_scan, ';');
            size_t gl = semi != NULL ? (size_t)(semi - fp_scan) : strlen(fp_scan);
            const char *bar = (const char *)memchr(fp_scan, '|', gl);
            if (bar != NULL && bar > fp_scan) {
                const char *ep = bar + 1;
                const char *eend = fp_scan + gl;
                while (ep < eend) {
                    const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    const char *ts = ep;
                    const char *te = comma != NULL ? comma : eend;
                    while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                    while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                    if (te > ts && (size_t)(te - ts) < 60u) { any_filter = 1; break; }
                    if (comma == NULL) break;
                    ep = comma + 1;
                }
                if (any_filter) break;
            }
            if (semi == NULL) break;
            fp_scan = semi + 1;
        }
        if (any_filter) {
            FletchDBusIter ent, val, farr;
            const char *k = "filters";
            g_dbus.iter_open_container(&arr, FDBUS_TYPE_DICT_ENTRY, NULL, &ent);
            g_dbus.iter_append_basic(&ent, FDBUS_TYPE_STRING, &k);
            g_dbus.iter_open_container(&ent, FDBUS_TYPE_VARIANT, "a(sa(us))", &val);
            g_dbus.iter_open_container(&val, FDBUS_TYPE_ARRAY, "(sa(us))", &farr);
            const char *fp = filter_spec;
            while (*fp != '\0') {
                const char *semi = strchr(fp, ';');
                size_t gl = semi != NULL ? (size_t)(semi - fp) : strlen(fp);
                const char *bar = (const char *)memchr(fp, '|', gl);
                if (bar != NULL && bar > fp) {
                    const char *ep = bar + 1;
                    const char *eend = fp + gl;
                    int has_pat = 0;
                    while (ep < eend) {
                        const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                        const char *ts = ep;
                        const char *te = comma != NULL ? comma : eend;
                        while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                        while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                        if (te > ts && (size_t)(te - ts) < 60u) { has_pat = 1; break; }
                        if (comma == NULL) break;
                        ep = comma + 1;
                    }
                    if (has_pat) {
                        char lbl[128];
                        size_t ll = (size_t)(bar - fp);
                        if (ll > 127u) ll = 127u;
                        memcpy(lbl, fp, ll);
                        lbl[ll] = '\0';
                        const char *lbl_p = lbl;
                        FletchDBusIter fstruct, parr;
                        g_dbus.iter_open_container(&farr, FDBUS_TYPE_STRUCT, NULL, &fstruct);
                        g_dbus.iter_append_basic(&fstruct, FDBUS_TYPE_STRING, &lbl_p);
                        g_dbus.iter_open_container(&fstruct, FDBUS_TYPE_ARRAY, "(us)", &parr);
                        ep = bar + 1;
                        while (ep < eend) {
                            const char *comma = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                            const char *ts = ep;
                            const char *te = comma != NULL ? comma : eend;
                            while (ts < te && (*ts == ' ' || *ts == '\t')) ts++;
                            while (te > ts && (te[-1] == ' ' || te[-1] == '\t')) te--;
                            size_t el = (size_t)(te - ts);
                            if (el > 0u && el < 60u) {
                                char pat[64];
                                if (ts[0] == '*') {
                                    memcpy(pat, ts, el);
                                    pat[el] = '\0';
                                } else if (ts[0] == '.') {
                                    pat[0] = '*';
                                    memcpy(pat + 1, ts, el);
                                    pat[1u + el] = '\0';
                                } else {
                                    pat[0] = '*'; pat[1] = '.';
                                    memcpy(pat + 2, ts, el);
                                    pat[2u + el] = '\0';
                                }
                                const char *pat_p = pat;
                                uint32_t kind_glob = 0u;
                                FletchDBusIter pstruct;
                                g_dbus.iter_open_container(&parr, FDBUS_TYPE_STRUCT, NULL, &pstruct);
                                g_dbus.iter_append_basic(&pstruct, FDBUS_TYPE_UINT32, &kind_glob);
                                g_dbus.iter_append_basic(&pstruct, FDBUS_TYPE_STRING, &pat_p);
                                g_dbus.iter_close_container(&parr, &pstruct);
                            }
                            if (comma == NULL) break;
                            ep = comma + 1;
                        }
                        g_dbus.iter_close_container(&fstruct, &parr);
                        g_dbus.iter_close_container(&farr, &fstruct);
                    }
                }
                if (semi == NULL) break;
                fp = semi + 1;
            }
            g_dbus.iter_close_container(&val, &farr);
            g_dbus.iter_close_container(&ent, &val);
            g_dbus.iter_close_container(&arr, &ent);
        }
    }
    g_dbus.iter_close_container(&it, &arr);
    g_dbus.bus_add_match(conn, match_rule, &err);
    if (g_dbus.error_is_set(&err)) {
        g_dbus.msg_unref(msg);
        g_dbus.error_free(&err);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    match_added = 1;
    void *reply = g_dbus.conn_send_with_reply_and_block(conn, msg, 5000, &err);
    g_dbus.msg_unref(msg);
    if (reply == NULL || g_dbus.error_is_set(&err)) {
        if (reply != NULL) g_dbus.msg_unref(reply);
        g_dbus.error_free(&err);
        if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    const char *req_path = NULL;
    if (!g_dbus.msg_get_args(reply, &err, FDBUS_TYPE_OBJECT_PATH, &req_path, FDBUS_TYPE_INVALID) || req_path == NULL) {
        g_dbus.msg_unref(reply);
        g_dbus.error_free(&err);
        if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    char expected_path[256];
    int ep_n = snprintf(expected_path, sizeof(expected_path), "%s", req_path);
    if (ep_n < 0 || (size_t)ep_n >= sizeof(expected_path)) {
        g_dbus.msg_unref(reply);
        if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
        g_dbus.conn_close(conn);
        g_dbus.conn_unref(conn);
        return -1;
    }
    g_dbus.msg_unref(reply);
    int32_t out_len = 0;
    for (int wait_i = 0; wait_i < 6000; wait_i++) {
        (void)g_dbus.conn_read_write(conn, 50);
        void *sig = g_dbus.conn_pop_message(conn);
        if (sig == NULL) continue;
        if (g_dbus.msg_is_signal(sig, "org.freedesktop.portal.Request", "Response")) {
            const char *sp = g_dbus.msg_get_path(sig);
            if (sp != NULL && strcmp(sp, expected_path) == 0) {
                FletchDBusIter si, darr;
                uint32_t code = 1u;
                if (g_dbus.iter_init(sig, &si) && g_dbus.iter_get_arg_type(&si) == FDBUS_TYPE_UINT32) {
                    g_dbus.iter_get_basic(&si, &code);
                    if (code == 0u && g_dbus.iter_next(&si) && g_dbus.iter_get_arg_type(&si) == FDBUS_TYPE_ARRAY) {
                        g_dbus.iter_recurse(&si, &darr);
                        while (g_dbus.iter_get_arg_type(&darr) == FDBUS_TYPE_DICT_ENTRY) {
                            FletchDBusIter de, dv, uarr;
                            const char *dk = NULL;
                            g_dbus.iter_recurse(&darr, &de);
                            if (g_dbus.iter_get_arg_type(&de) != FDBUS_TYPE_STRING) {
                                (void)g_dbus.iter_next(&darr);
                                continue;
                            }
                            g_dbus.iter_get_basic(&de, &dk);
                            if (dk != NULL && strcmp(dk, "uris") == 0 && g_dbus.iter_next(&de) && g_dbus.iter_get_arg_type(&de) == FDBUS_TYPE_VARIANT) {
                                g_dbus.iter_recurse(&de, &dv);
                                if (g_dbus.iter_get_arg_type(&dv) == FDBUS_TYPE_ARRAY) {
                                    g_dbus.iter_recurse(&dv, &uarr);
                                    if (g_dbus.iter_get_arg_type(&uarr) == FDBUS_TYPE_STRING) {
                                        const char *uri = NULL;
                                        g_dbus.iter_get_basic(&uarr, &uri);
                                        if (uri != NULL) {
                                            out_len = fletch_linux_decode_uri_list((const uint8_t *)uri, strlen(uri), out_utf8, cap);
                                        }
                                    }
                                }
                            }
                            (void)g_dbus.iter_next(&darr);
                        }
                    }
                }
                g_dbus.msg_unref(sig);
                if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
                g_dbus.conn_close(conn);
                g_dbus.conn_unref(conn);
                return out_len;
            }
        }
        g_dbus.msg_unref(sig);
    }
    if (match_added) g_dbus.bus_remove_match(conn, match_rule, NULL);
    g_dbus.conn_close(conn);
    g_dbus.conn_unref(conn);
    return 0;
}

static pthread_mutex_t g_fletch_dlg_mu = PTHREAD_MUTEX_INITIALIZER;
static pid_t g_fletch_dlg_pid = -1;
static int g_fletch_dlg_fd = -1;
static int32_t g_fletch_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static uint64_t g_fletch_dlg_gen = 0u;
static uint8_t g_fletch_dlg_buf[4096];
static size_t g_fletch_dlg_len = 0u;

static int fletch_linux_spawn_cli_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    pid_t *out_pid,
    int *out_fd
) {
    const char *desktop = getenv("XDG_CURRENT_DESKTOP");
    const int is_kde = (desktop != NULL && (strstr(desktop, "KDE") != NULL || strstr(desktop, "kde") != NULL));
    char kpath[2048];
    char zpath[2048];
    char ypath[2048];
    kpath[0] = '\0';
    zpath[0] = '\0';
    ypath[0] = '\0';
    const int has_kdialog = fletch_linux_exe_in_path("kdialog", kpath, sizeof(kpath));
    const int has_zenity = fletch_linux_exe_in_path("zenity", zpath, sizeof(zpath));
    const int has_yad = fletch_linux_exe_in_path("yad", ypath, sizeof(ypath));
    if (!has_kdialog && !has_zenity && !has_yad) return 0;

    /* Format all argv strings strictly in parent before fork() for async-signal-safety. */
    char start_path[1024];
    start_path[0] = '\0';
    if (default_dir != NULL && default_dir[0] != '\0' && default_name != NULL && default_name[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s/%s", default_dir, default_name);
    } else if (default_dir != NULL && default_dir[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s/", default_dir);
    } else if (default_name != NULL && default_name[0] != '\0') {
        (void)snprintf(start_path, sizeof(start_path), "%s", default_name);
    }

    char kf[2048];
    char kfilt_safe[2050];
    char kstart_safe[1028];
    char ktitle_arg[256];
    int32_t kfl = 0;
    char *kargv[12];
    int use_kdialog = (has_kdialog && (is_kde || !has_zenity));
    if (use_kdialog) {
        kfl = fletch_linux_format_dialog_filter(1, filter_spec, (uint8_t *)kf, sizeof(kf) - 1u);
        kf[kfl > 0 ? kfl : 0] = '\0';
        const char *kstart = (start_path[0] != '\0') ? start_path : ".";
        if (kstart[0] == '-') {
            (void)snprintf(kstart_safe, sizeof(kstart_safe), "./%s", kstart);
            kstart = kstart_safe;
        }
        int ka = 0;
        kargv[ka++] = (char *)"kdialog";
        if (title != NULL && title[0] != '\0') {
            (void)snprintf(ktitle_arg, sizeof(ktitle_arg), "--title=%s", title);
            kargv[ka++] = ktitle_arg;
        }
        kargv[ka++] = (char *)(is_save ? "--getsavefilename" : "--getopenfilename");
        kargv[ka++] = (char *)kstart;
        if (kfl > 0) {
            if (kf[0] == '-') {
                (void)snprintf(kfilt_safe, sizeof(kfilt_safe), " %s", kf);
                kargv[ka++] = kfilt_safe;
            } else {
                kargv[ka++] = kf;
            }
        }
        kargv[ka] = NULL;
    }

    char zf[2048];
    char filt_args[8][300];
    char title_arg[256];
    char file_arg[1100];
    char *zargv[24];
    int use_zenity = (has_zenity || has_yad);
    if (use_zenity) {
        int32_t zfl = fletch_linux_format_dialog_filter(0, filter_spec, (uint8_t *)zf, sizeof(zf) - 1u);
        zf[zfl > 0 ? zfl : 0] = '\0';
        int za = 0;
        zargv[za++] = (char *)(has_zenity ? "zenity" : "yad");
        zargv[za++] = (char *)"--file-selection";
        if (is_save) {
            zargv[za++] = (char *)"--save";
            zargv[za++] = (char *)"--confirm-overwrite";
        }
        if (title != NULL && title[0] != '\0') {
            (void)snprintf(title_arg, sizeof(title_arg), "--title=%s", title);
            zargv[za++] = title_arg;
        }
        if (start_path[0] != '\0') {
            (void)snprintf(file_arg, sizeof(file_arg), "--filename=%s", start_path);
            zargv[za++] = file_arg;
        }
        int fc = 0;
        char *lp = zf;
        while (zfl > 0 && *lp != '\0' && fc < 8 && za < 22) {
            char *nl = strchr(lp, '\n');
            if (nl != NULL) *nl = '\0';
            if (lp[0] != '\0') {
                (void)snprintf(filt_args[fc], sizeof(filt_args[fc]), "--file-filter=%s", lp);
                zargv[za++] = filt_args[fc++];
            }
            if (nl == NULL) break;
            lp = nl + 1;
        }
        zargv[za] = NULL;
    }

    int pfd[2];
    if (pipe(pfd) != 0) return 0;
    pid_t pid = fork();
    if (pid < 0) {
        (void)close(pfd[0]);
        (void)close(pfd[1]);
        return 0;
    }
    if (pid == 0) {
        (void)close(pfd[0]);
        if (pfd[1] != STDOUT_FILENO) {
            (void)dup2(pfd[1], STDOUT_FILENO);
            (void)close(pfd[1]);
        }
        int dn = open("/dev/null", O_WRONLY);
        if (dn >= 0) {
            if (dn != STDERR_FILENO) {
                (void)dup2(dn, STDERR_FILENO);
                (void)close(dn);
            }
        }
        if (use_kdialog) execv(kpath, kargv);
        if (use_zenity) execv(has_zenity ? zpath : ypath, zargv);
        _exit(127);
    }
    (void)close(pfd[1]);
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);
    *out_pid = pid;
    *out_fd = pfd[0];
    return 1;
}

typedef struct FletchLinuxPortalJob {
    int32_t is_save;
    uint64_t gen;
    char title[256];
    char default_dir[1024];
    char default_name[512];
    char filter_spec[1024];
} FletchLinuxPortalJob;

static void *fletch_linux_portal_thread(void *arg) {
    FletchLinuxPortalJob *job = (FletchLinuxPortalJob *)arg;
    uint8_t pbuf[4096];
    int32_t pn = fletch_linux_try_portal_dialog(
        job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec, pbuf, sizeof(pbuf)
    );
    uint64_t gen = job->gen;
    if (pn < 0) {
        /* Portal unavailable/failed — fall back to kdialog/zenity/yad cleanly. */
        pid_t fpid = -1;
        int ffd = -1;
        int spawned = fletch_linux_spawn_cli_dialog(
            job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec, &fpid, &ffd
        );
        free(job);
        (void)pthread_mutex_lock(&g_fletch_dlg_mu);
        if (g_fletch_dlg_gen == gen && g_fletch_dlg_status == 1) {
            if (spawned) {
                g_fletch_dlg_pid = fpid;
                g_fletch_dlg_fd = ffd;
                (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
                return NULL;
            }
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        } else if (spawned) {
            (void)kill(fpid, SIGKILL);
            (void)waitpid(fpid, NULL, 0);
            (void)close(ffd);
        }
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return NULL;
    }
    free(job);
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_gen == gen && g_fletch_dlg_status == 1) {
        if (pn > 0) {
            size_t cp = (size_t)pn < sizeof(g_fletch_dlg_buf) ? (size_t)pn : sizeof(g_fletch_dlg_buf);
            memcpy(g_fletch_dlg_buf, pbuf, cp);
            g_fletch_dlg_len = cp;
            g_fletch_dlg_status = 2;
        } else {
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        }
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return NULL;
}

int32_t fletch_linux_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    if (!fletch_linux_has_display()) return 0;
    const int has_kdialog = fletch_linux_exe_in_path("kdialog", NULL, 0u);
    const int has_zenity = fletch_linux_exe_in_path("zenity", NULL, 0u);
    const int has_yad = fletch_linux_exe_in_path("yad", NULL, 0u);
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_status == 1) {
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return 0;
    }
    if (getenv("FLATPAK_ID") != NULL || (!has_kdialog && !has_zenity && !has_yad)) {
        FletchLinuxPortalJob *job = (FletchLinuxPortalJob *)calloc(1u, sizeof(FletchLinuxPortalJob));
        if (job != NULL) {
            uint64_t next_gen = g_fletch_dlg_gen + 1u;
            job->is_save = is_save;
            job->gen = next_gen;
            if (title != NULL) { size_t l = linux_utf8_trunc_len(title, strnlen(title, sizeof(job->title)), sizeof(job->title) - 1u); if (l > 0u) memcpy(job->title, title, l); job->title[l] = '\0'; }
            if (default_dir != NULL) { size_t l = linux_utf8_trunc_len(default_dir, strnlen(default_dir, sizeof(job->default_dir)), sizeof(job->default_dir) - 1u); if (l > 0u) memcpy(job->default_dir, default_dir, l); job->default_dir[l] = '\0'; }
            if (default_name != NULL) { size_t l = linux_utf8_trunc_len(default_name, strnlen(default_name, sizeof(job->default_name)), sizeof(job->default_name) - 1u); if (l > 0u) memcpy(job->default_name, default_name, l); job->default_name[l] = '\0'; }
            if (filter_spec != NULL) { size_t l = linux_utf8_trunc_len(filter_spec, strnlen(filter_spec, sizeof(job->filter_spec)), sizeof(job->filter_spec) - 1u); if (l > 0u) memcpy(job->filter_spec, filter_spec, l); job->filter_spec[l] = '\0'; }
            pthread_t th;
            pthread_attr_t attr;
            (void)pthread_attr_init(&attr);
            (void)pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
            if (pthread_create(&th, &attr, fletch_linux_portal_thread, job) == 0) {
                (void)pthread_attr_destroy(&attr);
                g_fletch_dlg_gen = next_gen;
                g_fletch_dlg_pid = -1;
                g_fletch_dlg_fd = -1;
                g_fletch_dlg_len = 0u;
                g_fletch_dlg_status = 1;
                (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
                return 1;
            }
            (void)pthread_attr_destroy(&attr);
            free(job);
        }
    }
    pid_t pid = -1;
    int fd = -1;
    if (!fletch_linux_spawn_cli_dialog(is_save, title, default_dir, default_name, filter_spec, &pid, &fd)) {
        (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
        return 0;
    }
    g_fletch_dlg_gen += 1u;
    g_fletch_dlg_pid = pid;
    g_fletch_dlg_fd = fd;
    g_fletch_dlg_len = 0u;
    g_fletch_dlg_status = 1;
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return 1;
}

int32_t fletch_linux_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    if (g_fletch_dlg_status == 1 && g_fletch_dlg_fd >= 0 && g_fletch_dlg_pid > 0) {
        while (g_fletch_dlg_len < sizeof(g_fletch_dlg_buf)) {
            ssize_t r = read(g_fletch_dlg_fd, g_fletch_dlg_buf + g_fletch_dlg_len, sizeof(g_fletch_dlg_buf) - g_fletch_dlg_len);
            if (r > 0) { g_fletch_dlg_len += (size_t)r; }
            else break;
        }
        int status = 0;
        pid_t wp;
        do {
            wp = waitpid(g_fletch_dlg_pid, &status, WNOHANG);
        } while (wp < 0 && errno == EINTR);
        if (wp == g_fletch_dlg_pid) {
            while (g_fletch_dlg_len < sizeof(g_fletch_dlg_buf)) {
                ssize_t r = read(g_fletch_dlg_fd, g_fletch_dlg_buf + g_fletch_dlg_len, sizeof(g_fletch_dlg_buf) - g_fletch_dlg_len);
                if (r > 0) { g_fletch_dlg_len += (size_t)r; }
                else break;
            }
            (void)close(g_fletch_dlg_fd);
            g_fletch_dlg_fd = -1;
            g_fletch_dlg_pid = -1;
            int dlg_trunc = (g_fletch_dlg_len == sizeof(g_fletch_dlg_buf) &&
                g_fletch_dlg_buf[g_fletch_dlg_len - 1u] != '\n' &&
                g_fletch_dlg_buf[g_fletch_dlg_len - 1u] != '\r');
            while (g_fletch_dlg_len > 0u && (g_fletch_dlg_buf[g_fletch_dlg_len - 1u] == '\n' || g_fletch_dlg_buf[g_fletch_dlg_len - 1u] == '\r')) {
                g_fletch_dlg_len -= 1u;
            }
            if (dlg_trunc) {
                fprintf(stderr, "fletch_linux: file dialog path exceeds %zu-byte internal buffer\n", sizeof(g_fletch_dlg_buf) - 1u);
                g_fletch_dlg_len = 0u;
                g_fletch_dlg_status = 3;
            } else {
                g_fletch_dlg_status = (WIFEXITED(status) && WEXITSTATUS(status) == 0 && g_fletch_dlg_len > 0u) ? 2 : 3;
            }
        } else if (wp < 0) {
            (void)close(g_fletch_dlg_fd);
            g_fletch_dlg_fd = -1;
            g_fletch_dlg_pid = -1;
            g_fletch_dlg_len = 0u;
            g_fletch_dlg_status = 3;
        }
    }
    int32_t st = g_fletch_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        if (out_utf8 != NULL && g_fletch_dlg_len <= cap) {
            memcpy(out_utf8, g_fletch_dlg_buf, g_fletch_dlg_len);
            wrote = (int32_t)g_fletch_dlg_len;
        } else if (g_fletch_dlg_len > cap) {
            fprintf(stderr, "fletch_linux: file dialog path (%zu bytes) exceeds caller buffer (%zu bytes)\n", g_fletch_dlg_len, cap);
            st = 3;
        }
        g_fletch_dlg_status = 0;
        g_fletch_dlg_len = 0u;
    } else if (st == 3) {
        g_fletch_dlg_status = 0;
        g_fletch_dlg_len = 0u;
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_linux_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u || !fletch_linux_has_display()) return 0;
    if (!fletch_linux_file_dialog_begin(is_save, title, default_dir, default_name, filter_spec)) return 0;
    struct timespec ts = { .tv_sec = 0, .tv_nsec = 10000000L };
    for (int i = 0; i < 60000; i++) {
        int32_t st = 0;
        int32_t n = fletch_linux_file_dialog_poll(out_utf8, cap, &st, 1u);
        if (st == 2) return n;
        if (st != 1) return 0;
        (void)nanosleep(&ts, NULL);
    }
    (void)pthread_mutex_lock(&g_fletch_dlg_mu);
    (void)g_fletch_dlg_gen;
    if (g_fletch_dlg_status == 1) {
        if (g_fletch_dlg_pid > 0) {
            (void)kill(g_fletch_dlg_pid, SIGKILL);
            int st = 0;
            pid_t wp;
            do {
                wp = waitpid(g_fletch_dlg_pid, &st, 0);
            } while (wp < 0 && errno == EINTR);
        }
        if (g_fletch_dlg_fd >= 0) (void)close(g_fletch_dlg_fd);
        g_fletch_dlg_pid = -1;
        g_fletch_dlg_fd = -1;
        g_fletch_dlg_len = 0u;
        g_fletch_dlg_gen += 1u;
        g_fletch_dlg_status = 0;
    }
    (void)pthread_mutex_unlock(&g_fletch_dlg_mu);
    return 0;
}

void fletch_linux_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    uint32_t cid = cursor_id < 11u ? cursor_id : 0u;
    win->cursor_id = cid;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        wl_apply_cursor(win);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11 && FLETCH_HAVE_X11_CURSORFONT
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL && !win->cursor_hidden) {
        if (!win->x11_cursors_loaded[cid]) {
            unsigned int shape = XC_left_ptr;
            switch (cid) {
                case 1u: shape = XC_hand2; break;
                case 2u: shape = XC_xterm; break;
                case 3u: shape = XC_crosshair; break;
                case 4u: shape = XC_sb_h_double_arrow; break;
                case 5u: shape = XC_sb_v_double_arrow; break;
                case 6u: shape = XC_top_right_corner; break;
                case 7u: shape = XC_top_left_corner; break;
                case 8u: shape = XC_hand1; break;
                case 9u: shape = XC_fleur; break;
                case 10u: shape = XC_X_cursor; break;
                default: shape = XC_left_ptr; break;
            }
            win->x11_cursors[cid] = XCreateFontCursor(win->x11_display, shape);
            win->x11_cursors_loaded[cid] = 1u;
        }
        XDefineCursor(win->x11_display, win->x11_window, win->x11_cursors[cid]);
        XFlush(win->x11_display);
    }
#endif
}

static void fletch_linux_sync_cursor_visibility(uint64_t handle, FletchLinuxWindow *win) {
    if (win == NULL) return;
    win->cursor_hidden = (win->cursor_user_hidden || win->cursor_locked) ? 1 : 0;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        wl_apply_cursor(win);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        if (win->cursor_hidden) {
            if (win->x11_blank_cursor == None) {
                char zero = 0;
                Pixmap pm = XCreateBitmapFromData(win->x11_display, win->x11_window, &zero, 1u, 1u);
                if (pm != None) {
                    XColor black;
                    memset(&black, 0, sizeof(black));
                    win->x11_blank_cursor = XCreatePixmapCursor(win->x11_display, pm, pm, &black, &black, 0u, 0u);
                    XFreePixmap(win->x11_display, pm);
                }
            }
            if (win->x11_blank_cursor != None) {
                XDefineCursor(win->x11_display, win->x11_window, win->x11_blank_cursor);
            }
        } else {
            XUndefineCursor(win->x11_display, win->x11_window);
            fletch_linux_set_mouse_cursor(handle, win->cursor_id);
        }
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_set_cursor_hidden(uint64_t handle, int32_t hidden) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    win->cursor_user_hidden = hidden ? 1 : 0;
    fletch_linux_sync_cursor_visibility(handle, win);
}

void fletch_linux_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    int32_t want = locked ? 1 : 0;
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        if (want) {
            int gr = XGrabPointer(win->x11_display, win->x11_window, True,
                ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                GrabModeAsync, GrabModeAsync, win->x11_window, None, CurrentTime);
            if (gr == GrabSuccess) {
                win->cursor_locked = 1;
                int cx = (int)(win->width / 2u);
                int cy = (int)(win->height / 2u);
                win->x11_warping = 1;
                win->x11_warp_ignore_x = cx;
                win->x11_warp_ignore_y = cy;
                (void)XWarpPointer(win->x11_display, None, win->x11_window, 0, 0, 0u, 0u, cx, cy);
            } else {
                win->cursor_locked = 0;
                win->x11_warping = 0;
            }
        } else {
            win->cursor_locked = 0;
            win->x11_warping = 0;
            XUngrabPointer(win->x11_display, CurrentTime);
        }
        XFlush(win->x11_display);
        fletch_linux_sync_cursor_visibility(handle, win);
        return;
    }
#endif
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        win->cursor_locked = (want && win->wl_pc_mgr != NULL && win->wl_rpm_mgr != NULL) ? 1 : 0;
        wl_sync_pointer_lock(win);
    } else {
        win->cursor_locked = want;
    }
#else
    win->cursor_locked = want;
#endif
    fletch_linux_sync_cursor_visibility(handle, win);
}

void fletch_linux_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    (void)win;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->xdg_toplevel != NULL) {
        fletch_xdg_toplevel_set_title(win->xdg_toplevel, title);
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        XStoreName(win->x11_display, win->x11_window, title);
        XChangeProperty(win->x11_display, win->x11_window, win->x11_net_wm_name, win->x11_utf8_string, 8, PropModeReplace,
            (const unsigned char *)title, (int)strlen(title));
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND) {
        // Wayland compositors govern toplevel size; wait for xdg_toplevel.configure.
        return;
    }
#endif
    win->width = w;
    win->height = h;
#if FLETCH_HAVE_VK_RENDER
    win->vk_sc_dirty = 1;
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        XResizeWindow(win->x11_display, win->x11_window, w, h);
        XFlush(win->x11_display);
    }
#endif
}

void fletch_linux_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    (void)win;
#if FLETCH_HAVE_WAYLAND
    if (win->backend == FLETCH_BACKEND_WAYLAND && win->xdg_toplevel != NULL) {
        if (win->is_fullscreen) {
            fletch_xdg_toplevel_unset_fullscreen(win->xdg_toplevel);
            win->is_fullscreen = 0;
        } else {
            fletch_xdg_toplevel_set_fullscreen(win->xdg_toplevel, NULL);
            win->is_fullscreen = 1;
        }
        if (win->wl_display != NULL) (void)wl_display_flush(win->wl_display);
        return;
    }
#endif
#if FLETCH_HAVE_X11
    if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
        win->is_fullscreen = win->is_fullscreen ? 0 : 1;
        XEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.xclient.type = ClientMessage;
        ev.xclient.window = win->x11_window;
        ev.xclient.message_type = win->x11_net_wm_state;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = win->is_fullscreen ? 1L : 0L;
        ev.xclient.data.l[1] = (long)win->x11_net_wm_state_fullscreen;
        ev.xclient.data.l[2] = 0L;
        ev.xclient.data.l[3] = 1L;
        XSendEvent(win->x11_display, DefaultRootWindow(win->x11_display), False,
            SubstructureRedirectMask | SubstructureNotifyMask, &ev);
        XFlush(win->x11_display);
    }
#endif
}

float fletch_linux_backing_scale(uint64_t handle) {
    if (handle != 0u) {
        FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
        if (win->backing_scale >= 0.5f && win->backing_scale <= 4.0f) {
            return win->backing_scale;
        }
#if FLETCH_HAVE_X11
        if (win->backend == FLETCH_BACKEND_X11 && win->x11_display != NULL) {
            char *rms = XResourceManagerString(win->x11_display);
            if (rms != NULL) {
                const char *line = rms;
                while (*line != '\0') {
                    if (strncmp(line, "Xft.dpi:", 8u) == 0) {
                        float dpi = strtof(line + 8, NULL);
                        if (dpi >= 48.0f && dpi <= 480.0f) {
                            float sc = dpi / 96.0f;
                            if (sc < 0.5f) sc = 0.5f;
                            if (sc > 4.0f) sc = 4.0f;
                            win->backing_scale = sc;
                            return sc;
                        }
                        break;
                    }
                    const char *nl = strchr(line, '\n');
                    if (nl == NULL) break;
                    line = nl + 1;
                }
            }
        }
#endif
    }
    const char *gdk = getenv("GDK_SCALE");
    if (gdk != NULL && gdk[0] != '\0') {
        float sc = strtof(gdk, NULL);
        if (sc >= 0.5f && sc <= 4.0f) return sc;
    }
    const char *qt = getenv("QT_SCALE_FACTOR");
    if (qt != NULL && qt[0] != '\0') {
        float sc = strtof(qt, NULL);
        if (sc >= 0.5f && sc <= 4.0f) return sc;
    }
    return 1.0f;
}

int32_t fletch_linux_shell_open_url(const char *url) {
    if (!fletch_linux_is_safe_url(url)) return 0;
    if (!fletch_linux_has_display()) return 0;
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        pid_t gp = fork();
        if (gp == 0) {
            int dn = open("/dev/null", O_RDWR);
            if (dn >= 0) {
                (void)dup2(dn, STDIN_FILENO);
                (void)dup2(dn, STDOUT_FILENO);
                (void)dup2(dn, STDERR_FILENO);
                (void)close(dn);
            }
            char *argv[] = { (char *)"xdg-open", (char *)url, NULL };
            execvp(argv[0], argv);
            _exit(127);
        }
        _exit(0);
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int32_t fletch_linux_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_linux_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    char full[4096];
    const char *xdg = getenv("XDG_DATA_HOME");
    int wrote = 0;
    if (xdg != NULL && xdg[0] == '/') {
        wrote = snprintf(full, sizeof(full), "%s/%s", xdg, app_name);
    } else {
        const char *home = getenv("HOME");
        if (home == NULL || home[0] == '\0') return 0;
        wrote = snprintf(full, sizeof(full), "%s/.local/share/%s", home, app_name);
    }
    if (wrote <= 0 || (size_t)wrote >= sizeof(full) || (size_t)wrote > cap) return 0;
    memcpy(out_utf8, full, (size_t)wrote);
    return (int32_t)wrote;
}

int32_t fletch_linux_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    if (win->drop_count == 0u) return 0;
    const char *p = win->drop_paths[win->drop_head];
    size_t len = strnlen(p, 1023u);
    size_t cp = linux_utf8_trunc_len(p, len, cap);
    if (cp > 0u) memcpy(out_utf8, p, cp);
    win->drop_head = (win->drop_head + 1u) % 32u;
    win->drop_count -= 1u;
    return (int32_t)cp;
}

int32_t fletch_linux_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchLinuxWindow *win = (FletchLinuxWindow *)(uintptr_t)handle;
    size_t len = strnlen(win->ime_preedit, sizeof(win->ime_preedit) - 1u);
    if (len == 0u) return 0;
    size_t cp = linux_utf8_trunc_len(win->ime_preedit, len, cap);
    if (cp > 0u) memcpy(out_utf8, win->ime_preedit, cp);
    if (cursor_out != NULL && cursor_out_len > 0u) {
        *cursor_out = linux_utf8_snap_cursor(win->ime_preedit, cp, (size_t)win->ime_cursor);
    }
    return (int32_t)cp;
}
