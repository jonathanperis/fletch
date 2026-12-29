---
title: 2D Rendering & PostFX
description: Draw sprites, shapes, tilemaps, analytic vector paths, compressed textures, render targets, HDR bloom, and custom WGSL post-processing using fletch_2d.
section: Rendering & UI
order: 4
---

All 2D drawing lives in [`pkg/fletch_2d`](/fletch/api/fletch_2d/) (`caps: []`, zero FFI). Commands execute identically across `Headless.Software`, Metal, Vulkan, D3D11, WebGPU, and WebGL2.

## Batcher, Primitives & `Camera2D`

[`Batcher`](/fletch/api/fletch_2d/#batcher) packs 20-byte `Vertex2D` quads and triangles into coalesced `DrawCmd` runs with zero steady-state allocations.

- **Shapes:** filled and outlined rectangles, rounded rects, circles, rings, sectors, ellipses, polygons, gradients, Bezier curves, 9-slice `NPatchInfo`, and joined polyline strokes.
- **Camera2D:** wrap world-space draws in `begin_mode_2d(cam)` / `end_mode_2d()`. Convert pointer coordinates with `get_screen_to_world_2d` and `get_world_to_screen_2d`.
- **Tilemaps:** batch camera-culled tiles from a `fletch_core.TileMap2D` via `fletch_2d.draw_tilemap(map, atlas, cols, origin, view_rect, tint)`.

```blood
fletch_2d.clear_background(fletch_core.SLATE)
fletch_2d.begin_mode_2d(cam)
let _ = fletch_2d.draw_tilemap(tilemap, atlas_tex, 16u32, math.Vec2.ZERO, view_rect, fletch_core.WHITE)
fletch_2d.draw_texture_pro(sprite, src_rect, dst_rect, origin, angle_deg, fletch_core.WHITE)
fletch_2d.end_mode_2d()
```

## Textures, Color Space & KTX2

- **Handles & updates:** `load_texture_from_image`, `load_texture_srgb`, `update_texture`, and `update_texture_rec` manage `fletch_core.TextureId` slots.
- **Color space:** use `load_texture_srgb` or `TextureColorSpace.Srgb` for albedo/color art and `.Linear` for data maps (normal, roughness, metallic).
- **Filtering & wrapping:** `Nearest`, `Bilinear`, `Trilinear` (with automatic mip regeneration on update), `1x`–`16x` anisotropy, and `Clamp` / `Repeat`.
- **KTX2 v2 compression:** upload `BC3`, `BC7`, and `ASTC4x4` textures (including sRGB variants) directly to hardware backends. KVD `"KTXorientation"` (`"ru"`/`"rd"`) populates `orientation_y_up`; `Ktx2Texture.flip_y()` handles `Rgba8*` and `Bc3*` safely.
- **Procedural generation:** build checkerboards, gradients, and deterministic noise images using `gen_image_checked` and Blood's `pkg/noise`.

## Render Targets, Blend & Scissor Modes

Nest offscreen `fletch_core.RenderTextureId` targets for post-processing, minimaps, or split-screen composition:

- **LDR `RGBA8`:** `load_render_texture(w, h)`.
- **MSAA:** `load_render_texture_msaa(w, h, samples)` (`4×` hardware resolve on GPU backends; `2×2` supersampled resolve in `Headless.Software`).
- **Linear HDR `RGBA16F` + readable `Depth32F`:** `load_render_texture_hdr(w, h, samples)` exposes both `render_texture_color(rt)` and `render_texture_depth(rt)` (plus `copy_render_texture_depth` for mid-pass reads).
- **Blend & scissor:** `begin_blend_mode(.Alpha | .Additive | .Multiply | .Premultiplied | .Screen | .Subtract)` and pixel-space `begin_scissor_mode` / `end_scissor_mode`.

## Analytic Vector Paths (`Path2D`)

[`Path2D`](/fletch/api/fletch_2d/#path2d) renders resolution-independent vector art with zero external C libraries:

- **Geometry:** `move_to`, `line_to`, `quad_to`, `cubic_to`, affine-invariant `ellipse_arc`, `arc_to`, `rect`, `round_rect`, `circle`, `ellipse`, and `close`.
- **Strokes & fills:** configurable `LineCap` / `LineJoin`, dashing, `NonZero` and `EvenOdd` fill rules, and analytical tight bounding boxes.
- **Dual rendering:** emit GPU batches with `draw_path_fill` / `draw_path_stroke`, or render analytic anti-aliased pixels directly into a CPU `Framebuffer` with `fill_path_aa` / `stroke_path_aa`.

```blood
let p = fletch_2d.Path2D.new()
p.move_to(24.0f32, 64.0f32)
p.cubic_to(64.0f32, 12.0f32, 128.0f32, 116.0f32, 168.0f32, 48.0f32)
p.close()
fletch_2d.draw_path_fill(p, .NonZero, fletch_core.GOLD, mut scratch)
fletch_2d.draw_path_stroke(p, fletch_2d.StrokeStyle { width: 2.5f32, cap: .Round, join: .Round, miter_limit: 4.0f32 }, fletch_core.RAYWHITE, mut scratch)
```

## Post-Processing & Custom WGSL 2D Shaders

Write fragment shaders once in WGSL via `pkg/shader`. Each backend compiles lazily so unused emitters drop out of Wasm32 ThinLTO builds.

Sixteen built-in [`PostFxKind`](/fletch/api/fletch_2d/#postfxkind) presets ship out of the box:

| Category | Presets |
|---|---|
| Tone & Grade | `Passthrough`, `AgxTonemap`, `VignetteGrade`, `CasSharpen`, `Fxaa` |
| Bloom & Glow | `Bloom`, `DualKawaseDown`, `DualKawaseUp` (`DualKawaseBloomChain`) |
| Depth & Atmosphere | `TiltShiftDof` (16-tap IGN Vogel disk with CoC bleed rejection), `SsaoContactShadow`, `VolumetricMist`, `Ssr` |
| Stylized | `CrtScanline`, `ChromaticAberration`, `WaterRipple`, `EdgeDetect` |

On linear HDR `RGBA16F` targets, output ranges widen to `65504.0` RGB. Depth-aware effects read the scene `Depth32F` attachment directly via `draw_postfx_depth`:

```blood
let hdr_rt = fletch_2d.load_render_texture_hdr(1280u32, 720u32, 1u32)
fletch_2d.begin_texture_mode(hdr_rt)
// Draw 2D or 3D scene...
fletch_2d.end_texture_mode()

let ssao = fletch_2d.PostFxPass.ssao_contact(12.0f32, 0.02f32, 0.35f32, 0.25f32)
fletch_2d.draw_postfx_depth(ssao, fletch_2d.render_texture_color(hdr_rt), fletch_2d.render_texture_depth(hdr_rt), full_rect, t)
fletch_2d.draw_postfx(fletch_2d.PostFxPass.agx(1.0f32, 1.0f32, 1.0f32, 0.15f32), fletch_2d.render_texture_color(hdr_rt), full_rect, t)
```

> Pass `gamma: 1.0f32` to `PostFxPass.agx` when targeting an sRGB swapchain or already-encoded framebuffer so shadows are not double-gamma-encoded.

## Shader Quads, Stencil Masking & Screen Sampling

For layered 2D scenes — soft volumetric lights, light-cone cutouts, heat haze, water refraction, and rim-lit sprites — combine instanced WGSL shader quads, 2D stencil masks, and screen-color snapshots across all 6 GPU backends and `Headless.Software`:

- **Instanced shader quads (`ShaderQuad2D`):** batch per-instance transforms, UVs, tints, and custom parameters in a single draw with `fletch_2d.draw_shader_quads(shader_id, tex_id, quads, time, seed)`.
- **Blend modes:** `BlendMode.Screen` softens moonlight beams and bloom halos without clipping highlights; `BlendMode.Subtract` carves atmospheric shadow pools.
- **2D stencil masking:** define arbitrary vector or sprite mask regions with `begin_stencil_mask()` / `begin_stencil_mask_ref(ref_val, clear)`, filter subsequent draws with `begin_stencil_test()` / `begin_stencil_test_ref(ref_val, invert)`, and restore default state with `end_stencil_mode()`.
- **Screen-space refraction (`sample_screen(uv)`):** custom 2D fragment shaders calling `sample_screen(uv)` automatically trigger a prior color snapshot on active render targets. Copy between offscreen color attachments explicitly with `copy_render_texture_color(src, dst)`.
- **Multi-texture aux bindings (`sample_aux(slot, uv)`):** bind up to 4 auxiliary 2D textures (`0..3`, `SHADER_2D_MAX_AUX_SLOTS`) with `fletch_2d.set_shader_aux_texture(slot, tex)` and reset them with `fletch_2d.clear_shader_aux_textures()` — ideal for split-res bokeh, bloom compositing, and LUT grading in a single pass. Bindings persist across draws until overwritten or cleared; unbound, stale, active-RT self-sampled, or out-of-range (`< 0` or `>= 4`) slots return opaque white `(1.0, 1.0, 1.0, 1.0)`.

```blood
fletch_2d.begin_stencil_mask_ref(1u8, true)
fletch_2d.draw_path_fill(mask_path, .NonZero, fletch_core.WHITE, mut path_scratch)
fletch_2d.begin_stencil_test_ref(1u8, false)
fletch_2d.begin_blend_mode(.Screen)
fletch_2d.draw_shader_quads(lantern_shader, white_tex, quads, t, 0.0f32)
fletch_2d.end_blend_mode()
fletch_2d.end_stencil_mode()
```

## Sprites, Particles & Trails

- **Flipbooks:** `SpriteSheet`, `SpriteClip` (`Once`, `Loop`, `PingPong`), `SpriteAnimator`, `SpriteStateMachine`, and batch `step_sprite_animators`.
- **Particles:** fixed-capacity swap-remove `ParticleEmitter2D` with zero steady-state allocations. For collision bounces against a `CollisionWorld2D`, call `fletch.update_particles_2d_in_world`.
- **Trails:** ring-buffered `Trail2D` with tapered strip generation via `trail2d_build_mesh_into`.
- **Software rasterizer:** [`Framebuffer`](/fletch/api/fletch_2d/#framebuffer) provides portable SIMD span blending, triple-box Gaussian blur (`BlurScratch`), analytic path AA, and `image_encode_png`.
