---
title: Backends & Web Deployment
description: Platform support tiers, native linking requirements, zero-import Wasm32 builds with WebGPU/WebGL2/Canvas2D fallback, AudioWorklet host assets, and ThinLTO commands.
section: Audio, Platform & Proof
order: 10
---

All OS, GPU, and audio FFI lives strictly inside thin backend packages. Every backend keeps `caps: []` and `test_caps: []`, and [`pkg/fletch_web`](/fletch/api/fletch_web/) requires zero `--allow-ffi`, zero callbacks, and zero JS host imports.

## Support Matrix

| Package | Target | Graphics | Audio | Input | Tier |
|---|---|---|---|---|---|
| [`fletch`](/fletch/api/fletch/) | Headless | Pure-Blood RGBA8 + depth + 2×2 MSAA + CPU WGSL | `Headless.Audio` | Synthetic / `"FRPL"` | Tier 1 (Linux, macOS, Windows CI) |
| [`fletch_mac`](/fletch/api/fletch_mac/) | macOS arm64 | Metal (`CAMetalLayer`, `activeEnc`, async blits) | CoreAudio `AudioUnit` pull | `NSEvent` + `GameController` | Tier 1 (CI + ASan) |
| [`fletch_linux`](/fletch/api/fletch_linux/) | Linux x64 | Vulkan 1.0 + `shaderc` (Wayland/X11, 3-frame ring) | PulseAudio / ALSA pull | `xdg-shell` / `X11` + `evdev` | Tier 1 (Lavapipe + Weston ASan) |
| [`fletch_win`](/fletch/api/fletch_win/) | Windows x64 | Direct3D 11 (WARP fallback, 2D staging ring) | WASAPI event pull | Win32 + XInput | Tier 1 (CI WARP) |
| [`fletch_web`](/fletch/api/fletch_web/) | Wasm32 | WebGPU · WebGL2 · Canvas2D | `AudioWorklet` (`1024`-frame) | DOM KB/Mouse/Touch/Gamepad | Tier 1 (ThinLTO + verify.mjs; `--ci-software` in CI, WebGPU on GPU hosts) |
| [`fletch_ios`](/fletch/api/fletch_ios/) | iOS arm64 / Sim | Metal (`UIKit` staticlib) | CoreAudio `AudioUnit` pull | `UITouch` (10) + `GCController` | Tier 2 Experimental (compile/link + ASan) |
| [`fletch_android`](/fletch/api/fletch_android/) | Android arm64 | Vulkan 1.0 + `shaderc` (NDK) | `AAudio` pull | `AMotionEvent` + `AKeyEvent` | Tier 2 Experimental (NDK compile + host ASan) |

All six hardware GPU backends (Tier 1 CI + Tier 2 Experimental) support `PbrMaterialMaps` with dedicated per-map samplers, Cook-Torrance GGX / clearcoat / wrap-SSS, distance + height fog, 16 local lights, 2-cascade CSM / PCSS soft shadows, custom WGSL `Shader3D`, hardware GPU skeletal skinning (`64` bones), procedural skyboxes and IBL, GPU instancing, KTX2 compressed textures, linear HDR `RGBA16F` + readable `Depth32F` targets, `4×` MSAA offscreen targets, all 16 `PostFxKind` presets, and 2D indie craft primitives (`ShaderQuad2D`, `BlendMode.Screen`/`.Subtract`, stencil masking, `sample_screen`, and `sample_aux(0..3)`).

## Installing a Backend

```sh
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_mac --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_linux --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_win --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_ios --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_android --allow-ffi
blood pkg add github:jonathanperis/fletch@v0.1.0-beta.20 --path pkg/fletch_web
```

External `.Git` consumers of native OS backends must declare `allow_callbacks: ["fletch_<os>_audio_pull_cb"]` alongside `allow_ffi: true` in `package.blood`.

- **iOS host linking:** emit a staticlib (`--emit staticlib --emit-header`) and compile `ios/fletch_ios.m` in Xcode against `Metal`, `UIKit`, `QuartzCore`, `GameController`, `AudioToolbox`, and `Foundation`.
- **Android host linking:** compile `android/fletch_android.c` inside your NDK Gradle/CMake project (`aarch64-linux-android28+`) with Vulkan and `shaderc`.

> **Tier 2 Experimental note:** `fletch_ios` and `fletch_android` are host-embedded FFI shims requiring external Xcode (`UIKit`/`CADisplayLink`) or Gradle (`NativeActivity`/`ALooper`) app entrypoints until mobile runtime CI is added. Blood `0.0.22` currently supports `Ffi.{common,macos,linux,windows}` manifest `Link` blocks and `@target(os: "linux" | "macos" | "windows" | "wasm")` (with `--emit staticlib --target ios-arm64`, no direct Android target or `ios:`/`android:` manifest blocks yet).

## Zero-Import Wasm32 Deployment (`fletch_web`)

`fletch_web.GpuPassCanvas` (and smaller `GpuPassCanvasLite`, which omits `Shader3DSlotMap`) record compact ABI-verified GPU command streams with zero CPU rasterizer or shader compiler linked in:

- Instantiates every `.wasm` module with `{}` (**0 imports**).
- Prefers **WebGPU**, lazy-loads **WebGL2** only if WebGPU is unavailable, and supports Canvas2D fallback on basic scenes.
- Vendors modular JS assets from `pkg/fletch_web/web/`: `bridge.mjs`, `host.mjs`, `wgsl.mjs`, `audio_worklet.js` (initial WebGPU path), plus lazy `webgl2.mjs` and optional `demos.mjs`.
- Streams stereo `f32` audio through a 16,384-frame `AudioWorklet` ring buffer with `AudioBufferSourceNode` fallback.
- Provides `createWebHostHelpers()` for `fetchBytes`, `localStorage`, URL params/hashes, clipboard, external link opening, file drop, and blob downloads.
- Supports persistent caller-owned handles across multiple Wasm `@export` `provide` scopes via `WebGpuPassHandle` + `GpuPassCanvasFromHandle`, `WebInputHandle` + `InputFromHandle`, and `WebPlatformHandle` + `PlatformFromHandle` (zero teardown on scope exit; explicit idempotent `.destroy()`).
- Exposes `FrameControl.resize(width, height)` (ignores zero dimensions), `FrameControl.invalidate_gpu_caches()` (forces re-export of retained meshes, tangents, skins, and shader sources on context loss/fallback), and `PlatformControl.{is_clipboard_dirty, take_dirty_clipboard}` so hosts sync guest clipboard writes to `navigator.clipboard.writeText`.

## Building the Web Demos

Release Wasm32 uses LLVM ThinLTO and requires **matching Clang and LLD major versions** (for example `clang 18` + `lld 18`):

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
BLOOD_CC=clang BLOOD_WASM_LD=wasm-ld \
  blood build lantern_hollow_web.root --target wasm32-unknown-unknown --emit cdylib --release --opt z -o /tmp/lantern_hollow_web.wasm

node pkg/fletch_web/web/verify.mjs /tmp/fletch_web.wasm \
  --nebula /tmp/nebula_drift_web.wasm \
  --terra /tmp/terra_bot_web.wasm \
  --arena /tmp/collision_arena_web.wasm \
  --lantern /tmp/lantern_hollow_web.wasm
```

To rebuild the 3 public flagship demos (`collision_arena_web`, `terra_bot_web`, `lantern_hollow_web`), the 2 internal CI verification harnesses (`fletch_web_demo`, `nebula_drift_web`), and JS host assets together, run `./scripts/build-site-wasm.sh`.
