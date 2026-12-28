---
title: 2D Rendering, Paths & PostFX
description: fletch_2d guide covering Camera2D, zero-alloc Batcher, textures and mipmaps, HDR/MSAA render targets, analytic Path2D vectors, 15 PostFX passes, sprites, particles, and trails.
section: Rendering & UI
order: 4
---

Everything for 2D rendering lives in **`pkg/fletch_2d`** (`caps: []`, zero FFI). Commands flow identically through `fletch.Headless.Software`, Metal, Vulkan, D3D11, WebGPU, and WebGL2.

## Zero-Alloc Batcher & Primitives

`Batcher` packs 20-byte `@repr(C)` `Vertex2D` quads and triangles into `DrawCmd` runs with zero steady-state allocations. On Apple M1 Metal (`--release`), the zero-mutex 3-slot staging ring pushes **250,000 bunnies (1M vertices/frame) in `9.93 ms` (`100 fps`)**.

- **Shapes:** filled/outlined rectangles, rounded rects, circles, rings, sectors, polygons, Bezier curves, gradients, ellipses, 9-slice `NPatchInfo`, and joined polyline strokes.
- **Camera2D:** `begin_mode_2d(cam)` / `end_mode_2d()` plus `get_screen_to_world_2d` and `get_world_to_screen_2d` matching identically between software and GPU paths.
- **Tilemaps:** `fletch_2d.draw_tilemap(map, atlas, cols, origin, view_rect, tint)` performs camera-culled tile batching against `fletch_core.TileMap2D`.

```blood
fletch_2d.clear_background(fletch_core.SLATE)
fletch_2d.begin_mode_2d(cam)
let _ = fletch_2d.draw_tilemap(tilemap, atlas_tex, 16u32, math.Vec2.ZERO, view_rect, fletch_core.WHITE)
fletch_2d.draw_texture_pro(sprite, src_rect, dst_rect, origin, angle_deg, fletch_core.WHITE)
fletch_2d.end_mode_2d()
```

## Textures, Color Space & Compressed Uploads

- **Generational handles:** `fletch_core.TextureId` backed by `TextureSlotMap`.
- **Explicit color space:** `load_texture_srgb` / `TextureColorSpace.{Srgb, Linear}` with proved sRGB-to-linear decode (`srgb_rgba8_to_linear_batch`, `18/0` proved).
- **Updates & filtering:** `update_texture`, `update_texture_rec`, `Nearest`/`Bilinear`/`Trilinear` filtering with automatic mip regeneration, `1x`–`16x` anisotropy, and `Clamp`/`Repeat` wrapping.
- **Compressed textures:** KTX2 v2 (`BC3`, `BC7`, `ASTC4x4`, sRGB variants) uploaded directly on hardware backends, with §3.11 `"KTXorientation"` (`"ru"`/`"rd"` -> `orientation_y_up`), `Ktx2Texture.flip_y()` (`Rgba8*` and `Bc3*`, returning `false` without mutating for multi-block non-multiple-of-4 `Bc3*`/`Bc7*`/`Astc4x4*`), and `encode_ktx2_with_orientation`.
- **Procedural generators:** `gen_image_checked`, gradients, and deterministic `pkg/noise` Perlin/Simplex/Cellular helpers.

## Render Targets, HDR & Blend/Scissor Modes

Nest offscreen `fletch_core.RenderTextureId` passes for post-processing, minimaps, or split-screen UI:

- **LDR `RGBA8`:** `load_render_texture(w, h)`.
- **MSAA:** `load_render_texture_msaa(w, h, samples)` (`4×` hardware MSAA + depth resolve on native GPU backends; `2×2` supersampled resolve in `Headless.Software`).
- **Linear HDR `RGBA16F` + `Depth32F`:** `load_render_texture_hdr(w, h)` exposes `render_texture_color(rt)` and readable `render_texture_depth(rt)` (plus `copy_render_texture_depth` for mid-pass sampling).
- **Blend & scissor:** `begin_blend_mode(.Alpha | .Additive | .Multiply | .Premultiplied)` and pixel-space `begin_scissor_mode` / `end_scissor_mode`.

## Analytic Vector Paths (`Path2D`)

`Path2D` renders crisp resolution-independent vector art without pulling external C libraries:

- Primitives: `move_to`, `line_to`, `quad_to`, `cubic_to`, affine-invariant `ellipse_arc`, `arc_to`, `rect`, `round_rect` (with negative-radius normalization), `circle`, `ellipse`, and `close`.
- Dashing & joins: configurable `LineCap` / `LineJoin` strokes (`path2d_tessellate_stroke_quads`, `25/0` proved), `NonZero` and `EvenOdd` fill rules, and Citardauq `tight_bounds`.
- Dual output: GPU batch emission via `draw_path_fill` / `draw_path_stroke` or CPU analytic AA via `Framebuffer.fill_path_aa` / `Framebuffer.stroke_path_aa`.

```blood
let p = fletch_2d.Path2D.new()
p.move_to(24.0f32, 64.0f32)
p.cubic_to(64.0f32, 12.0f32, 128.0f32, 116.0f32, 168.0f32, 48.0f32)
p.close()
fletch_2d.draw_path_fill(p, fletch_core.GOLD, .NonZero)
fletch_2d.draw_path_stroke(p, 2.5f32, .Round, .Round, fletch_core.RAYWHITE)
```

## 16 Built-In `PostFxKind` Passes & Custom WGSL 2D Shaders

Write fragment shaders once in WGSL via `pkg/shader`. Codegen is lazy per backend — unused emitters are stripped by LLVM ThinLTO.

| Category | `PostFxKind` Presets |
|---|---|
| Tone & Grade | `Passthrough`, `AgxTonemap` (`agx_tonemap_buffer` `18/0` proved), `VignetteGrade`, `CasSharpen` (AMD FidelityFX CAS), `Fxaa` (simplified single-step perceptual-luma FXAA) |
| Bloom & Glow | `Bloom`, `DualKawaseDown`, `DualKawaseUp` (`DualKawaseBloomChain`) |
| Depth & Diorama | `TiltShiftDof`, `SsaoContactShadow`, `VolumetricMist`, `Ssr` (Screen-Space Reflections) |
| Stylized & Screen | `CrtScanline`, `ChromaticAberration`, `WaterRipple`, `EdgeDetect` |

On HDR `RGBA16F` targets, output clamps automatically widen to `65504.0` RGB. Depth-aware passes read the scene `Depth32F` attachment directly via `draw_postfx_depth`:

```blood
let hdr_rt = fletch_2d.load_render_texture_hdr(1280u32, 720u32)
fletch_2d.begin_texture_mode(hdr_rt)
// ... render 2D or 3D scene ...
fletch_2d.end_texture_mode()

let ssao = fletch_2d.PostFxPass.ssao_contact_shadow(1280.0f32, 720.0f32, 0.35f32, 1.0f32)
fletch_2d.draw_postfx_depth(ssao, fletch_2d.render_texture_color(hdr_rt), fletch_2d.render_texture_depth(hdr_rt), full_rect, t)
fletch_2d.draw_postfx(fletch_2d.PostFxPass.agx(1.0f32, 1.0f32), hdr_color, full_rect, t)
```

> Pass `gamma: 1.0f32` to `PostFxPass.agx` when outputting to an sRGB swapchain or already-linearized framebuffer — AgX contrast approximation outputs display-encoded sRGB, so `2.2` double-encodes shadows.

## Sprites, 2D Particles & Tapered Trails

- **Flipbooks:** `SpriteSheet`, `SpriteClip` (`Once`/`Loop`/`PingPong`), `SpriteAnimator`, `SpriteStateMachine`, and batch `step_sprite_animators` (`5/0` proved, **`7.9 ns`/animator**).
- **Particles:** Fixed-capacity swap-remove `ParticleEmitter2D` (`update` `9/0` proved, zero alloc). For world collision bounces, call `fletch.update_particles_2d_in_world(mut em2d, dt, cw, qf, bounce)` from the umbrella package.
- **Trails:** Ring-buffered `Trail2D` with tapered strip generation (`trail2d_build_mesh_into`, `66/0` proved).
- **Software rasterizer:** `Framebuffer` uses portable `std.simd` (`u8x16`/`u32x4`) spans (`fb_blend_span_alpha_simd`, `45/0` proved), reusable `BlurScratch` triple-box Gaussian approximation, and `image_encode_png`.
