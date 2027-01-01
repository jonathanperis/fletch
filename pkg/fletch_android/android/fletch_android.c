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
#include <sys/resource.h>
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
#ifndef FLETCH_HAVE_VULKAN
#if __has_include(<vulkan/vulkan.h>)
#define FLETCH_HAVE_VULKAN 1
#else
#define FLETCH_HAVE_VULKAN 0
#endif
#endif
#if FLETCH_HAVE_VULKAN
#if defined(FLETCH_HAVE_ANDROID_NDK) && FLETCH_HAVE_ANDROID_NDK
#define VK_USE_PLATFORM_ANDROID_KHR 1
#endif
#include <vulkan/vulkan.h>
FLETCH_ANDROID_DEP_LIB("vulkan");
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
FLETCH_ANDROID_DEP_LIB("shaderc");
#endif
#endif

#ifndef FLETCH_HAVE_VULKAN
#define FLETCH_HAVE_VULKAN 0
#endif
#ifndef FLETCH_HAVE_SHADERC
#define FLETCH_HAVE_SHADERC 0
#endif
#define FLETCH_HAVE_VK_RENDER (FLETCH_HAVE_VULKAN && FLETCH_HAVE_SHADERC)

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
#define FLETCH_EV_KEY_REPEAT 14u

#define FLETCH_BACKEND_HEADLESS 0u
#define FLETCH_BACKEND_WAYLAND 1u
#define FLETCH_BACKEND_X11 2u
#define FLETCH_BACKEND_ANDROID 3u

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


#if FLETCH_HAVE_VULKAN
    VkInstance vk_instance;
    VkSurfaceKHR vk_surface;
#endif
    FLETCH_VK_WINDOW_FIELDS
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
    (void)setpriority(PRIO_PROCESS, 0, -16);
    (void)fletch_audio_ftz_enter();
    struct timespec idle_slp = { .tv_sec = 0, .tv_nsec = 2000000L };
    struct timespec busy_slp = { .tv_sec = 0, .tv_nsec = 500000L };
    while (!atomic_load_explicit(&ac->stop_req, memory_order_acquire)) {
        uint32_t q = fletch_spsc_queued(&ac->spsc);
        if (q < ac->target_fill && fletch_android_audio_pull_cb != NULL) {
            uint32_t want = ac->target_fill - q;
            if (want > 1024u) want = 1024u;
            float *dst = NULL;
            uint32_t span = fletch_spsc_write_span(&ac->spsc, want, &dst);
            if (span > 0u && dst != NULL) {
                uint32_t got = fletch_android_audio_pull_cb(ac->pull_ctx, dst, (size_t)span * 2u);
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
            if (!is_reopen) {
                atomic_store_explicit(&ac->had_live, 0, memory_order_release);
            }
            atomic_store_explicit(&ac->active_stream, (uintptr_t)0u, memory_order_release);
            atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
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

#if FLETCH_HAVE_ANDROID_NDK
static void android_push_event(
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
    if (vk_has_inst_ext(VK_KHR_SURFACE_EXTENSION_NAME)) {
#if FLETCH_HAVE_ANDROID_NDK
        if (vk_has_inst_ext(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME)) {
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
    // Host-embedded contract: Android apps supply an ANativeWindow via the host bridge.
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
    win->clear_rgba[3] = 255u;
    win->pending_clear = 1;
    (void)title;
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
    FletchAndroidAudio *ac = (FletchAndroidAudio *)fletch_aligned64_calloc(sizeof(FletchAndroidAudio));
    if (ac == NULL) {
        return 0u;
    }
    atomic_init(&ac->pull_started, 0);
    atomic_init(&ac->stop_req, 0);
    atomic_init(&ac->audio_live, 0);
    atomic_init(&ac->had_live, 0);
#if FLETCH_HAVE_AAUDIO
    atomic_init(&ac->need_reopen, 0);
    atomic_init(&ac->active_stream, (uintptr_t)0u);
#endif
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
#if FLETCH_HAVE_AAUDIO
        if (!atomic_load_explicit(&ac->audio_live, memory_order_acquire)) {
            if (fletch_android_aaudio_open(ac, 0)) {
                if (pthread_create(&ac->recover_worker, NULL, fletch_android_aaudio_recover_worker, ac) == 0) {
                    ac->recover_started = 1;
                } else {
                    fprintf(stderr, "fletch_android: failed to create AAudio recovery thread\n");
                    if (ac->aaudio != NULL) {
                        atomic_store_explicit(&ac->active_stream, (uintptr_t)0u, memory_order_release);
                        (void)AAudioStream_requestStop(ac->aaudio);
                        (void)AAudioStream_close(ac->aaudio);
                        ac->aaudio = NULL;
                    }
                    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
                    atomic_store_explicit(&ac->had_live, 0, memory_order_release);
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
    int expected = 0;
    if (!atomic_compare_exchange_strong_explicit(&ac->pull_started, &expected, 1, memory_order_acq_rel, memory_order_acquire)) {
        return 1;
    }
    ac->pull_ctx = ctx;
    if (pthread_create(&ac->pull_worker, NULL, fletch_android_audio_pull_worker, ac) == 0) {
        return 1;
    }
    ac->pull_ctx = 0u;
    atomic_store_explicit(&ac->pull_started, 0, memory_order_release);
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
    atomic_store_explicit(&ac->audio_live, 0, memory_order_release);
    fletch_spsc_destroy(&ac->spsc);
    fletch_aligned64_free(ac);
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

int32_t fletch_android_has_wayland(void) { return 0; }
int32_t fletch_android_has_x11(void) { return 0; }
int32_t fletch_android_has_vulkan(void) { return FLETCH_HAVE_VULKAN; }
int32_t fletch_android_has_pulse(void) { return 0; }
int32_t fletch_android_has_alsa(void) { return 0; }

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
    (void)handle;
    return 0u;
}

uint64_t fletch_android_app_create(uint32_t w, uint32_t h) {
    return fletch_android_offscreen_create(w, h);
}

void fletch_android_app_destroy(uint64_t handle) {
    fletch_android_window_destroy(handle);
}

#if FLETCH_HAVE_ANDROID_NDK
void fletch_android_unbind_window(uint64_t handle) {
    if (handle == 0u) return;
#if FLETCH_HAVE_VULKAN
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
    if (win->vk_instance == VK_NULL_HANDLE || win->vk_surface == VK_NULL_HANDLE) return;
#if FLETCH_HAVE_VK_RENDER
    if (win->vk_dev != VK_NULL_HANDLE) {
        (void)vk_drain_gpu(win);
        vk_destroy_swapchain(win);
    }
#endif
    vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
    win->vk_surface = VK_NULL_HANDLE;
    win->backend = FLETCH_BACKEND_HEADLESS;
#if FLETCH_HAVE_VK_RENDER
    win->vk_sc_dirty = 1;
#endif
#else
    (void)handle;
#endif
}

int32_t fletch_android_bind_window(uint64_t handle, ANativeWindow *nw) {
    if (handle == 0u) return 0;
    if (nw == NULL) {
        fletch_android_unbind_window(handle);
        return 1;
    }
    FletchAndroidWindow *win = (FletchAndroidWindow *)(uintptr_t)handle;
    int32_t w = ANativeWindow_getWidth(nw);
    int32_t h = ANativeWindow_getHeight(nw);
    uint32_t prev_w = win->width;
    uint32_t prev_h = win->height;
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
            win->backend = FLETCH_BACKEND_HEADLESS;
            return 0;
        }
#endif
        VkAndroidSurfaceCreateInfoKHR sci;
        memset(&sci, 0, sizeof(sci));
        sci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        sci.window = nw;
        if (vkCreateAndroidSurfaceKHR(win->vk_instance, &sci, NULL, &win->vk_surface) != VK_SUCCESS) {
            win->vk_surface = VK_NULL_HANDLE;
            win->backend = FLETCH_BACKEND_HEADLESS;
#if FLETCH_HAVE_VK_RENDER
            win->vk_sc_dirty = 1;
#endif
            return 0;
        }
        if (w > 0 && h > 0) {
            win->width = (uint32_t)w;
            win->height = (uint32_t)h;
        }
#if FLETCH_HAVE_VK_RENDER
        if (win->vk_ready && !win->vk_lost && w > 0 && h > 0) {
            if (!vk_resize_main_target(win, win->width, win->height)) {
                vk_drain_gpu(win);
                if (win->vk_surface != VK_NULL_HANDLE) {
                    vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
                    win->vk_surface = VK_NULL_HANDLE;
                }
                win->vk_sc_dirty = 1;
                bind_ok = 0;
            }
        }
        if (bind_ok && win->vk_ready && !win->vk_lost && win->vk_sc_enabled && win->vk_dev != VK_NULL_HANDLE && win->vk_phys != VK_NULL_HANDLE) {
            VkBool32 sup = VK_FALSE;
            VkResult sup_r = vkGetPhysicalDeviceSurfaceSupportKHR(win->vk_phys, win->vk_qfam, win->vk_surface, &sup);
            if (sup_r == VK_ERROR_DEVICE_LOST) {
                win->vk_ready = 0;
                win->vk_lost = 1;
                bind_ok = 0;
            } else if (sup_r == VK_SUCCESS && sup == VK_TRUE) {
                if (vk_create_swapchain(win) < 0) {
                    vk_drain_gpu(win);
                    vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
                    win->vk_surface = VK_NULL_HANDLE;
                    win->vk_sc_dirty = 1;
                    bind_ok = 0;
                }
            } else {
                vkDestroySurfaceKHR(win->vk_instance, win->vk_surface, NULL);
                win->vk_surface = VK_NULL_HANDLE;
                bind_ok = 0;
            }
        }
        if (bind_ok && !win->vk_lost && win->vk_surface != VK_NULL_HANDLE) {
            win->backend = FLETCH_BACKEND_ANDROID;
            if (w > 0 && h > 0) {
                android_push_event(win, FLETCH_EV_RESIZE, 0u, (float)w, (float)h);
            }
        } else {
            win->backend = FLETCH_BACKEND_HEADLESS;
            win->width = prev_w;
            win->height = prev_h;
        }
#else
        if (w > 0 && h > 0) {
            android_push_event(win, FLETCH_EV_RESIZE, 0u, (float)w, (float)h);
        }
#endif
    } else if (w > 0 && h > 0) {
        win->width = (uint32_t)w;
        win->height = (uint32_t)h;
        android_push_event(win, FLETCH_EV_RESIZE, 0u, (float)w, (float)h);
    }
#if FLETCH_HAVE_VK_RENDER
    return (bind_ok && !win->vk_lost && win->vk_surface != VK_NULL_HANDLE) ? 1 : 0;
#else
    (void)prev_w;
    (void)prev_h;
    return win->vk_surface != VK_NULL_HANDLE ? 1 : 0;
#endif
#else
    (void)prev_w;
    (void)prev_h;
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
            uint32_t kind = (AKeyEvent_getRepeatCount(ev) > 0) ? FLETCH_EV_KEY_REPEAT : FLETCH_EV_KEY_DOWN;
            android_push_event(win, kind, (uint32_t)code, 0.0f, 0.0f);
            return 1;
        }
        if (action == AKEY_EVENT_ACTION_UP) {
            android_push_event(win, FLETCH_EV_KEY_UP, (uint32_t)code, 0.0f, 0.0f);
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
            android_push_event(win, FLETCH_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
            return 1;
        }
        if (masked == AMOTION_EVENT_ACTION_MOVE) {
            for (size_t i = 0u; i < count; i++) {
                int32_t pid = AMotionEvent_getPointerId(ev, i);
                if (pid >= 0 && pid < INT32_MAX) {
                    android_push_event(win, FLETCH_EV_TOUCH_MOVE, (uint32_t)pid + 1u, AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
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
                android_push_event(win, FLETCH_EV_TOUCH_DOWN, (uint32_t)pid + 1u, x, y);
                return 1;
            }
            if (masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_POINTER_UP) {
                android_push_event(win, FLETCH_EV_TOUCH_UP, (uint32_t)pid + 1u, x, y);
                return 1;
            }
        }
    }
    return 0;
}
#endif
