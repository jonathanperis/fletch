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
| Batched 2D custom shaders | Fullscreen only today *(queued)* | Full custom pipelines | `BeginShaderMode` on batches | Custom vertex+pixel shaders | `ShaderMaterial` per item | `Material2d` WGSL |
| Blend modes & stencil | 4 blends, no stencil/screen-grab yet *(queued)* | Full | Extended blends + stencil | Full blends + stencil + MRT | Full + stencil + screen texture | Full `wgpu` |
| Compute / SSBO / MRT | Not supported (explicit non-goal) | Native | None | Native | Native | Native |
| Audio | 5 pure codecs + pull threads + hot-plug + DSP | Gold-standard streams & capture | Background thread + callbacks | OpenAL EFX + disk decode | Bus/send graph + streams | Ecosystem crates |
| Input / windowing | 82 keys, 4 pads, rumble, touch, IME, OS dialogs; single-window | Gold-standard multi-window, HDR, HID/DB | Good desktop defaults | SDL3-backed | Full editor & multi-window | Multi-window |
| Typography & UI | Pure TTF/CFF1/SDF/OpenType + `UiContext` | External (`SDL_ttf`) | Basic built-in | Basic built-in | HarfBuzz/FreeType + Control | `cosmic-text` + `bevy_ui` |

## Physics & Collision Comparison

| Area | Fletch (`fletch_physics2d` / `3d`) | Box2D v3 | Jolt Physics | Rapier 2D/3D |
|---|---|---|---|---|
| Active 2D rigid bodies (`1T`) | `0.318 ms` (512 boxes) | **`0.147 ms`** (`2.16×` faster) | — | Competitive SIMD TGS |
| Active 3D rigid bodies (`1T`) | `0.698 ms` (512 boxes) | — | **`0.343 ms`** (`2.04×` faster; `4T`: `0.168 ms`) | Competitive SIMD TGS |
| Sleeping worlds | **`76.3 ns` (2D) / `2.44 ns` (3D)** early-exit | `335.7 ns` (2D) | `247.6 ns` (3D) | Island sleeping |
| 3D raycast (2,000 rays) | `209.5 µs` (`Phys3D`, exact parity) | — | **`180.7 µs`** (`1.16×` faster) | SIMD `Qbvh` |
| 2D raycast (2,000 rays) | `673.7 µs` (`Coll2D`) | **`482.1 µs`** (`1.40×` faster) | — | SIMD `Qbvh` |
| Multi-threading | Pure 3-phase caller-scheduled islands (`caps: []`) | Built-in task scheduler | Built-in job system (`LargeIslandSplitter`) | `rayon` parallel pipeline |
| Determinism & rollback | `"FPS2"` / `"FPS3"` snapshots + `"FRPL"` replays | Deterministic single-thread | Cross-platform deterministic + `StateRecorder` | `enhanced-determinism` + `serde` |
| Memory & bounds guarantees | Checked Blood + `0 checked` `--prove` kernels | C (manual) | C++ (manual) | Rust |

## Honest Gaps Today

Where mature C/C++ engines and libraries remain ahead:

1. **Active rigid-body solver speed:** Box2D v3.1.1 is `2.16–2.45×` faster on active 2D piles/stacks; Jolt v5.7.0 is `1.88–2.94×` faster single-threaded (and `4.16–4.46×` faster with 4 threads) on active 3D piles and ragdolls.
2. **2D shader & masking flexibility:** Fletch currently lacks per-sprite batched custom shaders, `Screen`/`Subtract` blend modes, 2D stencil masks, and `sample_screen` distortion grabs (planned next).
3. **CPU image/batch raw loops:** Raw Clang C outperforms checked Blood loops on opaque CPU fills (`1.65×`) and `Vertex2D` quad staging (`3.14×`).
4. **Platform breadth & tooling:** No visual editor, no multi-window or HDR swapchain support, single-threaded default physics stepping, and Tier-2 Experimental status on iOS/Android until Simulator/Emulator runtime CI is added.
5. **Compute & advanced GPU features:** No compute shader pipeline, SSBOs, indirect draws, or general MRT render graphs — intentional scope limits to protect maintainability.
