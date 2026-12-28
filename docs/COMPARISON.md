# Fletch Engine & Physics Comparison

An objective engineering comparison of Fletch (`v0.1.0-beta.14`) against established game engines and physics libraries. Quantitative numbers come from reproducible runs documented in [BENCHMARKS.md](BENCHMARKS.md).

## Structural Strengths

- **Pure-core isolation (`caps: []`, zero FFI):** Unlike C/C++ engines where game code links directly against platform libraries, Fletch keeps rendering graphs, physics, terrain, navigation, typography, UI, and audio codecs strictly pure. Headless golden-frame CI and deterministic replays require no display server or GPU.
- **Static bounds-check elimination:** `92` hot-loop kernels compile with zero residual bounds checks verified via `blood profile <fn> --prove` on every CI run across Linux, macOS, and Windows.
- **Zero-import Wasm32:** Freestanding browser builds instantiate with `{}` (zero JS host imports), far smaller than Emscripten/C#/Godot/Unity web exports — always measured honestly alongside the modular JS host payload (`bridge.mjs` + `wgsl.mjs` + `audio_worklet.js`).
- **Built-in pure-Blood typography, vector paths & codecs:** TrueType/TTC/CFF1/SDF/OpenType (`GSUB`/`GPOS`/bidi), analytic AA `Path2D`, KTX2 (BC3/BC7/ASTC), and 5 audio codecs (WAV, FLAC, QOA, streaming Ogg Vorbis I, MP3) ship with zero external C dependencies.
- **Single-source WGSL shaders:** One WGSL shader targets CPU, Metal, Vulkan, D3D11, WebGPU, and WebGL2 without external offline shader compilation pipelines.

## Game Engine Comparison

| Area | Fletch | SDL3 (`SDL_GPU`) | Raylib | LÖVE 12 | Godot 4 | Bevy |
|---|---|---|---|---|---|---|
| Core safety & purity | Pure `caps: []`, checked + `--prove` | C, manual safety | C, manual safety | LuaJIT (GC) | C++/GDScript | Rust, zero GC |
| Wasm32 model | `0` imports, WebGPU→WebGL2→Canvas2D | Emscripten glue | Emscripten glue | `love.js` | Large WASM + COOP/COEP | `wasm-bindgen` |
| 2D sprite throughput | Competitive on Metal (250k / 9.9 ms); CPU batcher trails raw C | Transfer buffers + SSBO | Thread-local `rlgl` | Retained `SpriteBatch` + arrays | Node overhead | GPU-instanced |
| Batched 2D custom shaders | Instanced `ShaderQuad2D` + 1-draw SDF text | Full custom pipelines | `BeginShaderMode` on batches | Custom vertex+pixel shaders | `ShaderMaterial` per item | `Material2d` WGSL |
| Blend modes & stencil | 6 blends (`Screen`/`Subtract`) + 2D stencil + `sample_screen` | Full | Extended blends + stencil | Full blends + stencil + MRT | Full + stencil + screen texture | Full `wgpu` |
| Compute / SSBO / MRT | Not supported (explicit non-goal) | Native | None | Native | Native | Native |
| Audio | 5 pure codecs + pull threads + hot-plug + DSP | Gold-standard streams & capture | Background thread + callbacks | OpenAL EFX + disk decode | Bus/send graph + streams | Ecosystem crates |
| Input / windowing | 82 keys, 4 pads, rumble, touch, IME, OS dialogs; single-window | Gold-standard multi-window, HDR, HID/DB | Good desktop defaults | SDL3-backed | Full editor & multi-window | Multi-window |
| Typography & UI | Pure TTF/CFF1/SDF/OpenType + `UiContext` | External (`SDL_ttf`) | Basic built-in | Basic built-in | HarfBuzz/FreeType + Control | `cosmic-text` + `bevy_ui` |

## Physics & Collision Comparison

| Area | Fletch (`fletch_physics2d` / `3d`) | Box2D v3 | Jolt Physics | Rapier 2D/3D |
|---|---|---|---|---|
| Active 2D rigid bodies (`1T`) | `0.568 ms` (512 boxes) | **`0.095 ms`** (`5.95×` faster) | — | Competitive SIMD TGS |
| Active 3D rigid bodies (`1T`) | `1.490 ms` (512 boxes, `4i`) | — | **`0.616 ms`** (`2.42×` faster; `4T`: `0.444 ms`) | Competitive SIMD TGS |
| Sleeping worlds | **`86.2 ns` (2D) / `106.4 ns` (3D)** early-exit | `460.6 ns` (2D) | `321.3 ns` (3D) | Island sleeping |
| 3D raycast (2,000 rays) | `394.1 µs` (`Phys3D`, exact parity) | — | **`331.2 µs`** (`1.19×` faster) | SIMD `Qbvh` |
| 2D raycast (2,000 rays) | `643.8 µs` (`Coll2D`) | **`407.3 µs`** (`1.58×` faster) | — | SIMD `Qbvh` |
| Multi-threading | Pure 3-phase islands (`2.19–2.39×` solve at `4T`, bit-exact) | Built-in task scheduler | Built-in job system (`LargeIslandSplitter`) | `rayon` parallel pipeline |
| Determinism & rollback | `"FPS2"` / `"FPS3"` snapshots + `"FRPL"` replays | Deterministic single-thread | Cross-platform deterministic + `StateRecorder` | `enhanced-determinism` + `serde` |
| Memory & bounds guarantees | Checked Blood + `0 checked` `--prove` kernels | C (manual) | C++ (manual) | Rust |

## Honest Gaps Today

Where mature C/C++ engines and libraries remain ahead:

1. **Active rigid-body solver speed:** Box2D `3.2.0` is `2.72–5.95×` faster on active 2D piles/stacks; Jolt `5.7.0` (profilers/asserts OFF) is `2.42–2.82×` faster single-threaded on active 3D piles and ragdolls (with `IslandJob3D` `4T` achieving `2.19–2.39×` parallel solve speedup at bit-exact checksum parity, `1.54–3.34×` of Jolt `4T`).
2. **CPU image/batch raw loops:** Raw Clang C outperforms checked Blood loops on opaque CPU fills (`1.40×`) and `Vertex2D` quad staging (`1.42×`).
3. **Platform breadth & tooling:** No visual editor, no multi-window or HDR swapchain support, single-threaded default physics stepping, and Tier-2 Experimental status on iOS/Android until Simulator/Emulator runtime CI is added.
4. **Compute & advanced GPU features:** No compute shader pipeline, SSBOs, indirect draws, or general MRT render graphs — intentional scope limits to protect maintainability.
