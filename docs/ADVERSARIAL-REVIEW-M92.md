# Adversarial Review #27 — M92 (`90326a7e..8f37cdae`)

Four parallel read-only audit axes reviewed all M92A–M92C changes (`c_shared/`, Vulkan 3-frame ring + linear staging arena, zero-mutex 2D staging rings, Metal `activeEnc` coalescing + async staging blits + iOS `FletchEpoch` mesh ring, streaming `OggStream`, priority voice stealing, lock-free SPSC pull audio + hot-plug recovery across 5 OS shims, Web AudioWorklet latency, CI, Wasm32 isolation, and external consumer compatibility).

- **Scope:** `90326a7e..8f37cdae`
- **Severity tally:** `2` P0, `10` P1, `17` P2, `17` P3
- **Status:** Remediated in M92D before PR / `v0.1.0-beta.11` (deferred/accepted-by-design items noted explicitly).

## Summary Table

| ID | Axis | Severity | Finding | Resolution |
|---|---|---|---|---|
| `A2-01` | Metal/iOS | **P0** | `metal_fmt_is_bc` unreferenced when `FLETCH_MTL_IS_IOS == 1` breaks iOS CI under `-Werror,-Wunused-function` | **Fixed:** Guarded BC formats, `metal_fmt_is_bc`, and BC check with `#if !FLETCH_MTL_IS_IOS && !TARGET_OS_IPHONE` (aligned with `A2-05`). |
| `A4-01` | Compat | **P0** | External `.Git` consumers (`super-mango-whimsy` `apps/mango_{mac,linux,win}`) need `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` | **Documented:** Required Blood `0.0.22` external-dep contract (workspace members reject `allow_callbacks`). Highlighted in `CHANGELOG.md`, PR #15 notes, and SMW Round 12 handback. |
| `A1-01` | Vulkan/Win | **P1** | `Offscreen`/`Window` 2D calls bypass `Shared<Mutex<*Context>>` and call raw `handle` | **Accepted by design (documented):** Matches `pkg/fletch_mac/renderer.blood` (M20B zero-mutex direct-to-GPU 2D staging ring; `Shared<Mutex<...>>` satisfies Blood layer capture rules, `Draw` contract is single-threaded). |
| `A1-02` | Vulkan | **P1** | `vk_drain_gpu` swallows `vk_submit_frame_cb` errors and destroys/resets resources even if `vkDeviceWaitIdle` fails | **Fixed:** Propagate submit failure and skip `vkResetCommandPool` / `vk_reclaim_frame` / `vk_sc_img_seq` clear unless `wr == VK_SUCCESS`. |
| `A1-03` | Vulkan | **P1** | `vk_submit_frame_cb` omits `vk_lost = 1` and `staged_2d_*` reset on `vkEndCommandBuffer` / `vkResetFences` failure | **Fixed:** Mark `vk_ready = 0; vk_lost = 1;` on `vkResetFences` failure (and `VK_ERROR_DEVICE_LOST` on `vkEndCommandBuffer`) and reset `staged_2d_*` + `f->vb2d_off`/`ib2d_off`. |
| `A1-04` | Win D3D11 | **P1** | `fletch_win_clear_2d` leaves `cam2d_active` set across `clear()`/`begin_frame()`/`rt_pop_discard()` | **Fixed:** Split `win_clear_2d_geometry(c)` (used by `fletch_win_flush_2d`) from `fletch_win_clear_2d` (also resets `cam2d_active = 0`). |
| `A1-05` | Vulkan | **P1** | GCC `-Werror=type-limits` on `(size_t)w > SIZE_MAX / 4u` in `fletch_vk_core.inc` (`1944, 4485, 5776`) | **Fixed:** Cast operands to `uint64_t` in all three checks. |
| `A2-02` | Metal/iOS | **P1** | `submit_batch` omits `flush_2d(handle)`, inverting draw order and letting `clear_2d` overwrite live vertices | **Fixed:** Flush staged 2D draws at the top of `submit_batch` (clearing on failure). |
| `A2-03` | Metal/iOS | **P1** | `tex_gen_mipmaps` swaps `s->tex = target` before in-frame command buffer commits | **Fixed:** Track pending mipmap swap or defer commit; wait/flush pending blit safely before leaving `s->tex` pointing at an uninitialized private texture on `abort_frame`/failure. |
| `A3-01` | Win Audio | **P1** | UAF on `FletchWinAudio` in `IMMNotificationClient::OnDefaultDeviceChanged` during teardown | **Fixed:** Guard `FletchWinNotifClient.audio` with an `SRWLOCK` embedded in the ref-counted COM client; worker nulls `audio` under exclusive lock before teardown. |
| `A3-02` | Android | **P1** | Data race / UB on `ac->had_live` & `ac->audio_live` clobber during AAudio open/reopen | **Fixed:** Made `had_live` `_Atomic int32_t`, set `audio_live = 1` + stream generation before `AAudioStream_requestStart` (clearing only on failure), guarded `error_cb` by generation, and tracked `recover_started` safely. |
| `A3-03` | Audio | **P1** | Unenforced SPSC single-producer (`audio_push` while pull worker runs) & single-consumer (`audio_pull_test` when `!headless`) invariants across 5 OS shims | **Fixed:** Reject `fletch_<os>_audio_push` when `pull_started` / `pull_worker` is active, and reject `fletch_<os>_audio_pull_test` when `!ac->headless` (and atomic-guard `pull_started`). |
| `A4-02` | CI | **P1** | `.github/workflows/ci.yml` missing `bash scripts/sync_shims.sh --check` | **Fixed:** Added to `linux` job before build/test. |
| `A4-03` | CI | **P1** | `.github/workflows/ci.yml` still proves `90` kernels (missing `fletch.audio_select_steal_victim`, `fletch.ogg_overlap_add_stereo`) | **Fixed:** Added both kernels identically to `linux`, `macos`, and `windows` CI (`92/92`). |
| `A4-04` | API | **P1** | Breaking backend struct removals (`mixer`, `batch`, `v2_scratch`) and 4 new `fletch.Audio` service methods | **Documented:** Listed explicitly under Breaking Changes in `CHANGELOG.md` and release notes (`super-mango-whimsy` unaffected). |

## P2 Findings & Resolutions

| ID | Axis | Finding | Resolution |
|---|---|---|---|
| `A1-06` | Vulkan/Win | 32-bit `size_t` / `vk_align_up` / D3D11 ring offset overflow guards missing | **Fixed:** Added `SIZE_MAX / sizeof(...)` guards, subtraction-based cap checks, and overflow-safe `vk_align_up` / D3D11 align-16 rounding. |
| `A1-07` | Vulkan | Partial `vk_recreate_sc_semaphores` failure can leave `sem_acq = VK_NULL_HANDLE` passed to `vkAcquireNextImageKHR` | **Fixed:** Guard/recreate null `vk_frames[i].sem_acq` before `vkAcquireNextImageKHR`. |
| `A1-08` | Vulkan | `end_frame` swallows `vk_submit_frame_cb` failure on `VK_ERROR_OUT_OF_DATE_KHR` | **Fixed:** Return `0` when `vk_submit_frame_cb` fails. |
| `A1-09` | Win D3D11 | `fletch_win_tex_destroy` & `fletch_win_rt_destroy` do not flush pending 2D draws | **Fixed:** Call `(void)fletch_win_flush_2d(handle)` at entry to `win_tex_destroy_internal` and `fletch_win_rt_destroy`. |
| `A1-10` | Win D3D11 | `push_mesh_2d` accepts `index_count % 3 != 0` and returns `0` on OOB index (diverges from Vulkan) | **Fixed:** Match Vulkan (`index_count < 3u || (index_count % 3u) != 0u` returns `1`; OOB index returns `1`). |
| `A2-04` | Metal/iOS | `offscreen_readback` ends active encoder before `end_frame`, lacks `rtDepth > 0` & `SIZE_MAX` guards | **Fixed:** Guard `rtDepth > 0` and `SIZE_MAX` overflow, call `end_frame` before `end_active_encoder`. |
| `A2-05` | Metal/iOS | BC/ASTC guards key on `FLETCH_MTL_IS_IOS` instead of `TARGET_OS_IPHONE` | **Fixed:** Guard BC format definitions/policy with `#if !FLETCH_MTL_IS_IOS && !TARGET_OS_IPHONE` (preserving iOS ASTC-only policy on macOS-hosted `fletch_ios` tests and avoiding `-Werror,-Wunused-function` on iOS SDK builds) while keeping `@available(macOS 11.0, *)` in the ASTC family check keyed on `#if TARGET_OS_IPHONE`. |
| `A2-06` | Metal/iOS | `frameEncoderCount` omits `encode_empty_clear`, `rt_end` MSAA resolve, `shadow_end` empty clear | **Fixed:** Increment `ctx->frameEncoderCount += 1u` on all three render encoders. |
| `A2-07` | Metal/iOS | Texture/sampler setters ignore `flush_2d` failure | **Fixed:** Propagate/abort mutation on `flush_2d` failure in `tex_update`, `tex_update_rec`, `tex_gen_mipmaps`; document best-effort void setters. |
| `A3-04` | Audio | Unbounded tight busy-wait spin loop in `acquire_*_mixer` across all 5 OS wrappers | **Fixed:** Add bounded backoff (spin -> fence) — note Blood `0.0.22` pure layer avoids extra FFI; yield hook kept minimal in `std.thread.yield_now` if present, otherwise capped spin + `std.sync.fence(.Acquire)` / documented. |
| `A3-05` | Audio | `load_music_qoa` / `load_music_wav` decode inside `Mixer` lease | **Fixed:** Move `QoaStream` / `SoundClip.from_wav_bytes` decode outside `acquire_*_mixer` across all 5 OS audio wrappers (insert pre-decoded stream/clip under lease). |
| `A3-06` | Ogg | `parse_ogg_packets` latches `last_granule = 0` from header pages | **Fixed:** Only latch `last_granule` when `granule > 0i64` (never overwrite with `0`). |
| `A3-07` | Audio | `fletch_win.c` lacks non-MSVC weak fallback and returns `1` from `start_pull` when bound to fallback; macOS/iOS `weak_import` static-link note | **Fixed:** Added `#else __attribute__((weak))` branch + `fletch_win_audio_pull_cb != fletch_win_audio_pull_cb_fallback` check on Windows; macOS/iOS CI verifies `libfletch_ios.a` links cleanly. |
| `A3-08` | Web | `bridge.mjs` `onCtxStateChange` lacks in-flight `resuming` latch / retry cap | **Fixed:** Added `resuming` latch + max consecutive resume attempts (reset on `"running"`). |
| `A3-09` | Win Audio | `fletch_win.c` pops SPSC frames before `IAudioRenderClient_GetBuffer` succeeds | **Fixed:** Call `GetBuffer` before `fletch_spsc_pop` (pop only after `SUCCEEDED(buf_hr) && dst != NULL`, releasing with `AUDCLNT_BUFFERFLAGS_SILENT` if `0` popped). |
| `A4-05` | iOS CI | `ios_dev_link_smoke` / `ios_link_smoke` rely on `libfletch_ios.a` retaining `fletch_ios_audio_pull_cb` | **Verified on CI:** Add `nm -g /tmp/libfletch_ios.a | grep fletch_ios_audio_pull_cb` check in macOS CI job. |
| `A4-06` | Audio | `pub mixer_box: u64` exposed on all 5 `*AudioState` structs | **Fixed:** Removed `pub` from `mixer_box` on all 5 `*AudioState` structs (`mixer_box: u64` private). |
| `A4-07` | C Shims | Unguarded doubling `realloc` in `fletch_win.c` (`win_reserve_2d_cpu`, `win_append_2d_cmd`) | **Fixed:** Added `SIZE_MAX / elem_size` overflow guards. (Pre-existing `c_shared/` `realloc` sites noted as P3 follow-up for CodeQL.) |
| `A4-08` | Win Audio | Duplicate of `A3-09` + `A3-07` | **Fixed** (see `A3-07`, `A3-09`). |
| `A4-09` | Ogg | `OggStream.decode_next_frame` silently truncates & desyncs when `out_stereo.len() < OGG_MAX_FRAME_LEN * 2u64` | **Fixed:** Guard at entry and return `0u64` without advancing `st.packet_idx` if `out_stereo.len() < OGG_MAX_FRAME_LEN * 2u64`. |

## Selected P3 Hygiene Fixes & Deferred Items

- **Fixed in M92D:**
  - `scripts/sync_shims.sh`: fail hard if any listed `$src` file under `c_shared/` is missing (instead of `continue`).
  - `c_shared/fletch_spsc_audio.h`: removed `const`-discarding cast in `fletch_spsc_load_acq` (now clean under `-Wcast-qual`).
  - `c_shared/fletch_metal_core.inc`: fixed `clear_active` (`rtDepth > 0`) to call `clear_2d(handle)`, incremented `frameSeq` in windowed `end_frame`, used `ctx->texStagePtr[slot]` & `copy_len = 0` + `maxBufferLength` clamp + `texStageOff` rollback in `metal_encode_tex_blit`, checked `ctx->frameSem == nil`, cleaned stray indentation.
  - `c_shared/fletch_vk_core.inc`: reset `staged_2d_vstart`/`istart` in `vk_submit_frame_cb`, guard `clear_2d` rewind on `vk_frame_recording`, rewind on `vk_flush_2d_internal` early exits, append cmd before committing vertex/index counts where practical.
  - `pkg/fletch_win/win/fletch_win.c`: propagated `fletch_win_rt_end` flush error, aligned non-`_WIN32` stubs to return `1` matching Vulkan.
  - `pkg/fletch_linux/linux/fletch_linux.c`: capped `minreq <= tlength / 2u` at low sample rates.
  - `pkg/fletch_linux/audio_linux.blood`: unified `move lease` style across all 5 OS audio wrappers.
  - `pkg/fletch_android/android/fletch_android.c`: explicitly set `vk_sc_dirty = 1` on `vkCreateAndroidSurfaceKHR` failure after destroying previous swapchain.
- **Deferred (low-risk, pre-existing, or post-M92 package split):**
  - Pre-existing `c_shared/` `realloc` sites outside M92 2D staging (`A4-07`), `fletch_linux.c:3276` length-guarded `strcpy` -> `memcpy`, `Audio` double-steal de-click summation (`A3` P3), `crossfade_music` decode-before-fade ordering (`A3` P3), `render_interleaved` wrap seek via `music_stream_seek_and_fill`, `AVAudioSessionInterruptionOptionShouldResume` check (`A3` P3), `AudioUnit` `mNumberChannels == 2` assert, `fletch_win.audio_win.blood` `pull_test_frames` trim vs zero-pad.
