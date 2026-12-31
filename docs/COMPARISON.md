# Fletch Engine & Physics Comparison

An objective engineering comparison of Fletch (`v0.1.0-beta.20`) against established game engines and physics libraries (late-2026 baselines). Quantitative numbers come from reproducible runs documented in [BENCHMARKS.md](BENCHMARKS.md).

## Structural Strengths

- **Pure-core isolation (`caps: []`, zero FFI):** Unlike C/C++ engines where game code links directly against platform libraries, Fletch keeps rendering graphs, physics, terrain, navigation, typography, UI, and audio codecs strictly pure. Headless golden-frame CI and deterministic replays require no display server or GPU.
- **Static bounds-check elimination:** `105` hot-loop kernels compile with zero residual bounds checks verified via `blood profile <fn> --prove` (`[1-9][0-9]* proved`, `0 checked`) on every Linux CI run.
- **Zero-import Wasm32:** Freestanding browser builds instantiate with `{}` (zero JS host imports), smaller than typical Emscripten/C#/Godot/Unity web exports — while lean JS-only WebGL libraries (Three.js) or minimal Rust Wasm starters avoid an engine physics/codec bundle. Fletch reports its lean floor (`nebula_drift_web.wasm`: `267 KB` raw / `119 KB` gz, `1 KB = 1,000 B`) and larger bundles (`0.81–0.93 MB` raw flagship demos, `1.50 MB` raw CI harness) alongside the modular JS host payload (`bridge.mjs` + `host.mjs` + `wgsl.mjs` + `audio_worklet.js`).
- **Built-in pure-Blood typography, vector paths & codecs:** TrueType/TTC/CFF1/SDF/OpenType (`GSUB`/`GPOS`/bidi), analytic AA `Path2D`, KTX2 (BC3/BC7/ASTC), and 5 audio codecs (WAV, FLAC, QOA, streaming Ogg Vorbis I, MP3) ship with zero external C dependencies.
- **Single-source WGSL shaders:** One WGSL shader targets CPU, Metal, Vulkan, D3D11, WebGPU, and WebGL2 without external offline shader compilation pipelines.
- **Production proof point:** [Super Mango Whimsy](https://jonathanperis.dev/super-mango-whimsy/) (7-world, 35-stage 3D platformer + live editor) runs pure Blood on Fletch on Apple M1 Chrome 159 Metal (`1280×720`) at `60.15 fps` WebGPU, `55.1 fps` WebGL2, zero-import Wasm32, and `7/7` native M1 Metal worlds (`w5_p1` `|ΔmeanY| <= 0.46` vs WebGPU; exact commit pins and payload figures in [BENCHMARKS.md §6](BENCHMARKS.md#6-production-application-workload-super-mango-whimsy)).
- **When to choose Fletch physics vs C/C++ solvers:** Choose Fletch's pure-Blood physics when you need zero-import Wasm32, `caps: []` determinism, and `0 checked` static bounds proofs. For native-only dense rigid-body piles or high-body-count simulations, embed Box2D or Jolt directly.

## Game Engine Comparison

| Area | Fletch | SDL 3.4/3.5 (`SDL_GPU`) | Raylib 6.2 | LÖVE 12 *(prerelease)* | Godot 4.7/4.8 | Bevy 0.20 |
|---|---|---|---|---|---|---|
| Core safety & purity | Pure `caps: []`, checked + `--prove` | C, manual safety | C, manual safety | LuaJIT (GC) | C++/GDScript | Rust, zero GC |
| Wasm32 model | `0` imports, WebGPU→WebGL2→Canvas2D | Emscripten glue | Emscripten glue | `love.js` | Large WASM + COOP/COEP | `wasm-bindgen` |
| 2D sprite throughput | Metal BunnyMark: 250k / 4.69 ms bulk (8.15 ms per_quad); CPU batcher `1.42×` slower than raw C | Transfer buffers + SSBO | Thread-local `rlgl` | Retained `SpriteBatch` + arrays | Node overhead | GPU-instanced |
| Batched 2D custom shaders | Instanced `ShaderQuad2D` + 1-draw SDF text | Full custom pipelines | `BeginShaderMode` on batches | Custom vertex+pixel shaders | `ShaderMaterial` per item | `Material2d` WGSL |
| Blend modes & stencil | 6 blends (`Screen`/`Subtract`) + 2D stencil + `sample_screen` | Full | Extended blends + stencil | Full blends + stencil + MRT | Full + stencil + screen texture | Full `wgpu` |
| User compute / SSBO / MRT | Not supported (explicit non-goal) | Native | None | Native | Native | Native |
| Audio | 5 pure codecs + pull threads + hot-plug + DSP | Gold-standard streams & capture | Background thread + callbacks | OpenAL EFX + disk decode | Bus/send graph + streams | Ecosystem crates |
| Input / windowing | 82 keys, 4 pads, rumble, touch, IME, OS dialogs; single-window | Gold-standard multi-window, HDR, HID/DB | Good desktop defaults | SDL3-backed | Full editor & multi-window | Multi-window |
| Typography & UI | Pure TTF/CFF1/SDF/OpenType + `UiContext` | External (`SDL_ttf`) | Basic built-in | Basic built-in | HarfBuzz/FreeType + Control | `cosmic-text` + `bevy_ui` |

### Additional Lightweight Engines

- **MonoGame / FNA:** Mature C# cross-platform frameworks with broad console/tooling ecosystems and strong 2D/3D batching; require a .NET runtime/GC (larger web exports) compared to Fletch's zero-import Wasm32 and pure `caps: []` simulation core.
- **Sokol (`sokol_gfx` / `sokol_app`):** Minimal single-header C libraries with tiny binaries and direct Metal/D3D11/Vulkan/WebGPU/GL ergonomics. Sokol intentionally stops at thin OS/GFX wrappers, whereas Fletch bundles physics, collision, UI, typography, codecs, and single-source WGSL translation.
- **Three.js:** The standard JavaScript/TypeScript WebGL2/WebGPU 3D scene library with a vast ecosystem, mature glTF/PBR materials, and a smaller initial runtime download for pure-browser 3D scenes. Three.js leaves physics, collision, audio codecs, deterministic replays, and native desktop binaries to separate libraries, whereas Fletch runs one pure `caps: []` simulation across native Metal/Vulkan/D3D11 and zero-import Wasm32.
- **Macroquad:** Ergonomic single-crate Rust 2D/3D engine with zero-setup native + Wasm32 builds; lightweight rendering scope without Fletch's split physics/collision stack, CSM/PBR/skinning pipeline, or `--prove` static bounds verification.
- **Bones (`spacemandev-git/bones-games-engine`):** Blood-native AI-first game engine targeting native and WebGPU from a single source without a traditional visual editor. Fletch differs in emphasizing Raylib-style explicit immediate-mode APIs, a 10-package pure `caps: []` DAG, `105` statically proved hot-loop kernels, and built-in collision/physics/typography/audio codecs. *(Distinct from `fishfolk/bones`, the Rust/Bevy rollback meta-engine.)*

## Physics & Collision Comparison

| Area | Fletch (`fletch_physics2d` / `3d`) | Box2D `v3.2.0` | Jolt `v5.7.0` | Rapier `0.36.x` |
|---|---|---|---|---|
| Active 2D rigid bodies (`1T`) | `0.568 ms` (512 boxes) | **`0.095 ms`** (`5.95×` faster) | — | Competitive SIMD TGS |
| Active 3D rigid bodies (`1T`) | `1.490 ms` (512 boxes, `4i`) | — | **`0.616 ms`** (`2.42×` faster; `4T`: `0.444 ms`) | Competitive SIMD TGS |
| Sleeping worlds | **`86.2 ns` (2D) / `106.4 ns` (3D)** `O(1)` all-asleep early-exit | `460.6 ns` (2D) | `321.3 ns` (3D) | Island sleeping |
| 3D raycast (2,000 rays) | `394.1 µs` (`Phys3D`) / `478.5 µs` (`Coll3D`, `3D-4b`) | — | **`331.2 µs`** (`1.19×` / `1.44×` faster) | SIMD `Qbvh` |
| 2D raycast (2,000 rays) | `1,533.9 µs` (`Phys2D`, `2D-4a`) / `643.8 µs` (`Coll2D`, `2D-4b`) | **`407.3 µs`** (`3.77×` / `1.58×` faster) | — | SIMD `Qbvh` |
| 2D CPU primitives | `RL-1` `332.7 µs` (`2.19×` slower than RL 6.2) · `RL-3` `0.707 ms` (`1.42×` slower than raw C) | — | — | — |
| Multi-threading | Pure 3-phase islands (`2.19–2.39×` solve at `4T`, bit-exact) | Built-in task scheduler | Built-in job system (`LargeIslandSplitter`) | `rayon` parallel pipeline |
| Determinism & rollback | `"FPS2"` / `"FPS3"` snapshots + `"FRPL"` replays | Deterministic single-thread | Cross-platform deterministic + `StateRecorder` | `enhanced-determinism` + `serde` |
| Memory & bounds guarantees | Checked Blood + `0 checked` `--prove` kernels | C (manual) | C++ (manual) | Rust |

## Honest Gaps Today

Where mature C/C++ engines and libraries remain ahead:

1. **Active rigid-body solver speed:** Box2D `v3.2.0` is `2.72–5.95×` faster on active 2D piles/stacks; Jolt `v5.7.0` (profilers/asserts OFF) is `2.42–2.82×` faster single-threaded on active 3D piles and ragdolls (with `IslandJob3D` `4T` achieving `2.19–2.39×` parallel solve speedup at bit-exact checksum parity, `1.54–3.34×` slower than Jolt `4T`).
2. **CPU image/batch raw loops:** Raw Clang C outperforms checked Blood loops on collision helpers (`RL-1`: `2.19×`), opaque CPU fills (`RL-2a`: `1.40×`), and `Vertex2D` quad staging (`RL-3`: `1.42×`).
3. **Platform breadth & tooling:** No visual editor, no multi-window or HDR swapchain support, single-threaded default physics stepping, and Tier-2 Experimental status on iOS/Android (Blood `0.0.22` supports `Ffi.{common,macos,linux,windows}` and `@target` Linux/macOS/Windows/Wasm; no direct `ios:`/`android:` manifest `Link` blocks or mobile runtime CI yet).
4. **User compute & advanced GPU features:** No user compute shader pipeline, SSBOs, indirect draws, or general MRT render graphs — intentional scope limits to protect maintainability.
5. **2D vertex color precision & API surface hygiene:** `Vertex2D.color` stores 8-bit sRGB `u8` channels (HDR 2D lighting uses float render targets and WGSL shaders), and public API surface trimming remains ongoing prior to `1.0` (`100%` of public symbols carry doc comments).
