# Fletch Roadmap

Fletch focuses on a clear product lane: **lean immediate-mode ergonomics, a pure `caps: []` Blood core, statically proved deterministic hot loops, and a fast native + zero-import Wasm32 runtime.** New engine work is driven by concrete friction from real playable games rather than speculative feature checklists.

## Current Capabilities (`v0.1.0-beta.20`)

- **Modular pure-core DAG:** 10 `caps: []` packages (`fletch_core`, `fletch_audio`, `fletch_physics2d`, `fletch_2d`, `fletch_ui`, `fletch_3d`, `fletch_vk`, `fletch_metal_core`, `fletch_physics3d`, thin `fletch` umbrella) with zero FFI and zero `std.*` effect leaks.
- **2D & 3D rendering:** Immediate-mode 2D `Batcher`, KTX2 BC3/BC7/ASTC with `KTXorientation`, analytic AA `Path2D`, instanced `ShaderQuad2D`, multi-texture 2D aux bindings (`sample_aux(0..3)`), `BlendMode.Screen`/`.Subtract`, 2D stencil masking, `sample_screen` / `copy_render_texture_color`, 16 `PostFxKind` passes (`AgxTonemap`, Dual-Kawase bloom, 12–16 tap Golden-Angle Vogel `tilt_shift_dof`, SSAO, mist, SSR, CAS, FXAA), 16-light PBR GGX/clearcoat/SSS/Charlie velvet sheen, CSM/PCSS soft shadows, `Skybox3D`/IBL, retained `GpuMeshId`, instancing, hardware GPU skeletal skinning (`64` bones), glTF 2.0/OBJ, QEM LOD, and single-source WGSL `Shader3D`.
- **Collision & physics:** Separate trace/sweep `CollisionWorld2D/3D` and rigid-body `PhysicsWorld2D/3D` (3-DOF 2D and full 3D), dual-tree SIMD BVHs, anti-ghost `Chain2D`/`TriMesh`, GJK/EPA, bullet CCD, sleep islands, pure 3-phase parallel island stepping, `Ragdoll3D`, XPBD `Cloth3D`, character movers, and `"FPS2"`/`"FPS3"` rollback snapshots.
- **UI, typography, world & AI:** Zero-global `UiContext` and Studio widgets, pure-Blood TTF/TTC/CFF1/SDF/OpenType (`GSUB`/`GPOS`/bidi) text, `TerrainField` DDA heightfields, prop scatter, decals, `Bvh3D`, `NavMesh3D` funnel pathing, `TileMap2D`, `GridAStar`, `FlowField2D`, flocking, and IK.
- **Audio, input & replays:** Standalone WAV/FLAC/QOA/streaming Ogg Vorbis I & MP3 codecs, priority voice stealing, 3D spatial audio, DSP (`Reverb`, `Chorus`, `Delay`, `LowPassQ`, `HighShelf`, `SoftClip`), lock-free OS pull-thread audio with hot-plug recovery, 82-key input/IME/gamepad/multi-touch/gestures, OS utilities (`Clipboard`, `FileDialog`, `Shell`), and `"FRPL"` binary replays.
- **Cross-platform runtime & verification:** 7 targets sharing `c_shared/` Metal/Vulkan/SPSC cores, zero-import Wasm32 WebGPU/WebGL2/Canvas2D + `AudioWorklet`, and `105` CI-enforced `--prove` kernels (`0 checked`).

## Near-Term Priorities

1. **Product-grade documentation & API reference:** Keep `site/src/content/docs/` and `site/scripts/gen-api-docs.mjs` as the single source of truth with thorough `///` doc coverage across all public symbols and drift checks in CI.
2. **Real-game-driven PBR & post-FX polish:** Prioritize any further rendering, shader, or bridge refinements strictly from concrete friction in shipping games (*Super Mango Whimsy*) rather than speculative features.
3. **Mobile runtime CI:** Graduate iOS and Android from Tier-2 Experimental once Simulator/Emulator runtime CI is funded.
4. **Rigid-body solver speed:** Narrow remaining active rigid-body pile gaps against Box2D and Jolt Physics without sacrificing pure `caps: []` safety or bit-exact `IslandJob3D` determinism.
5. **Blood `0.0.22` pre-alpha toolchain risk:** Track upstream Blood compiler upgrades deliberately (pinned `toolchain: "0.0.22"` in `workspace.blood`) because Blood carries no pre-`1.0` backwards-compatibility guarantee and known ownership soundness gaps; keep FFI shims minimal and verified with `--asan`.

## Explicit Non-Goals

To keep Fletch small, maintainable, and fast across platforms, the following are intentionally **out of scope**:

- Hand-rolling a `@compute` WGSL-to-MSL/GLSL/HLSL/WebGPU/CPU transpiler.
- Speculative SSBO, indirect draw, 4-target MRT, HDR swapchain, multi-window, or `AssetWatch` infrastructure unless a real shipping game requires it.
- Adding new physics shapes, joints, or soft-body features before optimizing and simplifying the existing split-world stack.
- Vendor-specific or external C runtime dependencies inside the 10 pure packages.

## Structural Decisions & Constraints

- **Physics scope freeze & pure-Blood trade-off:** Fletch intentionally retains its pure-Blood (`caps: []`, zero-import Wasm32) split-world `CollisionWorld`/`PhysicsWorld` stack rather than wrapping Box2D or Jolt in C++. Active rigid-body pile throughput trails mature C/C++ solvers (see `docs/BENCHMARKS.md` and `benchmarks/README.md`), so new physics shapes, joints, and soft-body features are frozen in favor of modular splits, reproducible benchmarking, and solver polish.
- **Blood `0.0.22` pre-alpha toolchain & mobile manifests:** `toolchain: "0.0.22"` carries no pre-`1.0` backwards-compatibility guarantee and currently lacks standalone `ios:`/`android:` FFI manifest targets; `fletch_ios` and `fletch_android` maintain strict C23/Objective-C shims, NDK/iOS staticlib checks, and host stub coverage so manifest wiring can land directly when upstream Blood adds mobile FFI keys. Maintenance currently rests on a single primary author; keep shims small, documented, and verified by CI (`--asan`, `--prove`, pixel parity) to minimize contributor onboarding cost.

## Support Tiers

- **Tier 1 (fully tested in CI):** Headless Software, macOS arm64 (Metal), Linux x64 (Vulkan/Lavapipe), Windows x64 (D3D11/WARP), and Web (Wasm32 WebGPU/WebGL2/Canvas2D).
- **Tier 2 Experimental (compile/link + host stub checks only):** iOS arm64/Simulator (Metal staticlib) and Android arm64 (NDK Vulkan). No Simulator/Emulator runtime CI yet.
