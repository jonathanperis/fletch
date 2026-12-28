---
title: Backends & Wasm32
description: Seven hardware targets sharing one pure-Blood core, c_shared/ shim cores, allow_callbacks rules, GpuPassCanvas, 1024-frame AudioWorklet, and zero-import Wasm32 ThinLTO builds.
section: Audio, Platform & Proof
order: 10
---

All OS, GPU, and audio FFI lives strictly inside thin backend packages. Every one of the 14 packages (8 pure modular packages + 6 backends) declares `version: "0.1.0-beta.14"`, `caps: []`, and `test_caps: []` with zero `pkg/audio` dependency (`pkg/fletch_web` is a pure library with zero `ffi:`). Canonical C/Obj-C cores live in `c_shared/` (`9/9` mirrors CI-checked via `scripts/sync_shims.sh --check`).

## Adding a Backend (`v0.1.0-beta.14`)

```sh
# macOS (Metal + CoreAudio)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_mac --allow-ffi
# Linux (Vulkan 1.0 + shaderc + Wayland/X11 + Pulse/ALSA)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_linux --allow-ffi
# Windows (D3D11 + WASAPI + XInput)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_win --allow-ffi
# iOS (staticlib linked by Xcode host)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_ios --allow-ffi
# Android (NDK Vulkan host)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_android --allow-ffi
# Wasm32 (pure library, zero JS host imports, zero --allow-ffi)
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.14 --path pkg/fletch_web
```

> **External `.Git` consumer requirement:** Native backends register `@c_fn("fletch_<os>_audio_pull_cb")` for OS pull-thread audio. Add `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` alongside `allow_ffi: true` on each external native `Dep` in `package.blood` (for example `"fletch_mac_audio_pull_cb"`, `"fletch_linux_audio_pull_cb"`, `"fletch_win_audio_pull_cb"`). Workspace-member deps omit `allow_callbacks`.

- **iOS & Android host linking:** `pkg/fletch_ios` emits a staticlib (`--emit staticlib --emit-header`); compile and link `ios/fletch_ios.m` inside Xcode against `Metal`, `UIKit`, `QuartzCore`, `GameController`, `AudioToolbox`, and `Foundation`. Compile `android/fletch_android.c` inside your Android NDK Gradle/CMake build (`aarch64-linux-android28+`) with Vulkan and `shaderc`.
- **Wasm32 JS runtime:** Vendor `pkg/fletch_web/web/bridge.mjs` and `pkg/fletch_web/web/audio_worklet.js` alongside your `.wasm` artifact. Showcase demo exports live under `examples/fletch_web_demo/`.

## Target Matrix

| Package | OS / Host | Graphics API | Audio | Input | Verified In CI |
|---|---|---|---|---|---|
| [`pkg/fletch`](/fletch/api/fletch/) | Headless | Pure-Blood RGBA8 + ZO depth + 2×2 MSAA + CPU WGSL | `fletch_audio.Headless.Audio` | Synthetic / `"FRPL"` | macOS · Linux · Windows |
| [`pkg/fletch_mac`](/fletch/api/fletch_mac/) | macOS arm64 | Metal (`CAMetalLayer`, 3-slot ring + `activeEnc`, async blits) | CoreAudio `AudioUnit` pull + hot-plug | `NSEvent` + `GameController` | `macos-15` + ASan |
| [`pkg/fletch_ios`](/fletch/api/fletch_ios/) | iOS arm64 / Sim *(Tier-2 Exp.)* | Metal (`UIKit`, `FletchEpoch` 3-slot ring, async blits) | CoreAudio `AudioUnit` pull + route/int | `UITouch` (10) + `GCController` | `iphoneos`/`sim` compile/link + host ASan |
| [`pkg/fletch_linux`](/fletch/api/fletch_linux/) | Linux x64 | Vulkan 1.0 + `shaderc` (3-frame ring + linear arena) | PulseAudio / ALSA pull + hot-plug | `xdg-shell` / `X11` + `evdev` | `ubuntu-24.04` Lavapipe + Weston ASan |
| [`pkg/fletch_android`](/fletch/api/fletch_android/) | Android arm64 *(Tier-2 Exp.)* | Vulkan 1.0/1.1 + `shaderc` (3-frame ring + linear arena) | `AAudio` pull + disconnect recovery | `AMotionEvent` + `AKeyEvent` | NDK C23 compile + host Lavapipe ASan |
| [`pkg/fletch_win`](/fletch/api/fletch_win/) | Windows x64 | Direct3D 11 (WARP fallback, 2D staging ring) | WASAPI event pull + `IMMNotificationClient` | Win32 + XInput | `windows-2022` WARP |
| [`pkg/fletch_web`](/fletch/api/fletch_web/) | Wasm32 | WebGPU · WebGL2 · Canvas2D | `AudioWorklet` (`1024`-frame low-water) | DOM KB/Mouse/Touch/Gamepad | ThinLTO + `verify.mjs` |

> **Tier-1 vs Tier-2 support:** macOS Metal, Linux Vulkan, Windows D3D11, and Web (WebGPU/WebGL2/Canvas2D) are Tier-1 CI-verified targets. `fletch_ios` and `fletch_android` are **Tier-2 Experimental** (compile/link + host stub ASan in CI only; no Simulator/Emulator runtime CI yet).

All 6 hardware GPU backends implement identical `PbrMaterialMaps` shading with dedicated per-map samplers, Cook-Torrance GGX / clearcoat / wrap-SSS (`ShadingModel3D`, `Material3DExt`), distance + height fog (`Fog3D`), 16 local lights (`LightRig` + `ExtraLights3D`), 2-cascade CSM / PCSS soft shadows (`CsmShadowConfig`, `begin_shadow_cascade_3d`), custom 3D vertex/fragment WGSL shaders (`Shader3DId` across MSL, GLSL 450, HLSL 5.0, WGSL, and GLSL ES 3.00), hardware GPU skeletal skinning (`MAX_BONES = 64`, `20 B/vert` `u8x4`/`f32x4` attribute stream across main, shadow, and custom `Shader3D` passes), procedural skybox IBL, GPU instancing, blend/scissor modes, and all 16 `PostFxKind` presets. Linear HDR `RGBA16F` render targets, readable `Depth32F` textures, automatic mip regeneration, and `4×` MSAA offscreen render targets work across all 5 native GPU backends (with HDR/depth fallback and `2×2` supersampled resolve in `Headless.Software`, plus WebGPU/WebGL2 HDR/depth with `RGBA8` fallback where float attachments are unavailable).

## Zero-Import Wasm32 Architecture (`pkg/fletch_web`)

`fletch_web.GpuPassCanvas` records compact GPU command streams (`WebUniforms3D` 400 B, `WebEnvShadowUniforms` 144 B, `WebSkyboxUniforms` 80 B, `WebInstance3D` 80 B, `WebPostFxCmd` 64 B, `WebRtDesc` 32 B) with zero CPU rasterizer or shader compiler linked in:

- Instantiates every `.wasm` module with `{}` (**literally 0 imports**).
- Runs WebGPU by default, with seamless WebGL2 fallback and Canvas2D fallback on basic scenes.
- Supports dynamic growable GPU staging buffers, opt-in `GpuPassCanvasLite` (excluding `Shader3DSlotMap` to trim Wasm footprint), GPU compressed texture uploads (`BC3`/`BC7`/`ASTC4x4` with `sRGB` variants), upload-once retained `GpuMeshId` caching with in-place `update_mesh_gpu`, and `createWebHostHelpers()` (`fetchBytes`, `storageGet`/`Set`/`Remove`, `urlParams`, `clipboardReadText`/`WriteText`, `openUrl`, `attachFileDrop`, `downloadBlob`).
- Streams stereo `f32` audio through a 16,384-frame `AudioWorklet` ring buffer (`1024`-frame low-water) with graceful `AudioBufferSourceNode` fallback.

## Building All 4 Zero-Import Wasm32 Demos

Release Wasm32 uses LLVM ThinLTO and requires **matching Clang and LLD major versions** (for example `clang 18` + `lld 18` or `clang 23` + `lld 23`):

```sh
export PATH="$HOME/.blood/bin:$PATH"

BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build collision_arena_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/collision_arena_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build fletch_web_demo.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/fletch_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build nebula_drift_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/nebula_drift_web.wasm
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build terra_bot_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/terra_bot_web.wasm

node pkg/fletch_web/web/verify.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm \
  --arena /tmp/collision_arena_web.wasm
```

To rebuild all 4 Wasm modules plus the JS bridge assets for this site, run:

```sh
./scripts/build-site-wasm.sh
```
