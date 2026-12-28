---
title: 3D Rendering & Shaders
description: fletch_3d guide covering Camera3D, 16-light PBR GGX/clearcoat/SSS, CSM/PCSS soft shadows, Skybox3D and equirectangular IBL, custom WGSL Shader3D, retained GpuMeshId, instancing, glTF, skeletal animation, and QEM LOD.
section: Rendering & UI
order: 5
---

3D rendering, PBR shading, procedural skies, custom WGSL 3D shaders, model loading, skeletal animation, and mesh simplification live in **`pkg/fletch_3d`** (`caps: []`, zero FFI).

## Camera3D & Frustum Culling

`Camera3D` uses right-handed ZO `[0,1]` clip projections matching Metal, Vulkan, D3D11, and WebGPU natively. `camera.blood` provides `Free`, `Orbital`, `FirstPerson`, and `ThirdPerson` controllers with gimbal clamp and screen-to-world ray picking.

`Frustum3D` implements Gribb-Hartmann ZO `[0,1]` plane extraction, and `fletch_3d.cull_boxes` (`5/0` proved) culls **10,000 AABBs in `0.070 ms`**.

## PBR Lighting, Materials, Fog & 16 Local Lights

- **Lights:** 4 core `LightRig` lights (`Directional`, `Point`, `Spot`) + 12 additional lights via `ExtraLights3D` / `set_extra_lights_3d` (16 total).
- **Materials:** `Material3D` composes Blood's OpenPBR 1.0 `pkg/materials.MatSpec`; `PbrMaterialMaps` binds dedicated per-map samplers (`normal_map`, `metallic_roughness_map`, `emissive_map`) with per-vertex `vec4` tangents (`TBN`, handedness in `.w`) across CPU and all 6 GPU backends.
- **Shading models:** `ShadingModel3D` (`.BlinnPhong`, `.PbrGgx`, `.ClaySss`) paired with `Material3DExt` (`clearcoat`, `wrap_sss`, `specular`).
- **Atmospheric fog:** Distance + height `Fog3D` via `set_fog_3d`. CPU batch reference `eval_pbr_ggx_fog_batch` is `12/0` loop-proved.
- **Per-draw state:** `begin_render_state_3d(state)` / `end_render_state_3d()` controls `depth_test`, `depth_write`, `cull_mode`, and `blend_mode` (`BlendMode3D.{Inherit, Alpha, Additive, Opaque}`) via `fletch_core.RenderState3D` across all 6 GPU backends and `Headless.Software` (`.Inherit` is the default and preserves inner `begin_blend_mode(...)` scopes).

## CSM / PCSS Shadows, `Skybox3D` & Equirectangular IBL

- **Single & cascaded shadows:** `begin_shadow_pass_3d` / `end_shadow_pass_3d` runs 3×3 PCF directional shadows; `CsmShadowConfig` + `begin_shadow_cascade_3d` enables 2-cascade CSM with PCSS soft penumbras.
- **Procedural sky & aurora:** Trig-free `Skybox3D` supports horizon `elevation_bias`, starfields, and dual-curtain aurora layers.
- **F0-tinted IBL & custom `Shader3D`:** Bake a skybox into an equirectangular environment texture once and bind it via `set_env_map_3d(env_tex)` for metallic Fresnel reflections and custom `Shader3D` `sample_env_map(dir, roughness)` (working with or without `set_skybox_3d`, falling back to sky IBL when unbound) across all 6 GPU backends and CPU.
- **HDR linear decode & slope-scaled shadows:** Linear `RGBA16F` targets decode untextured vertex/material colors from sRGB to linear (`lin_col = ggx_on || hdr_on`) without double-linearizing GGX, and PCSS/PCF shadow sampling applies consistent slope-scaled bias (`sh_tan`, `slope_bias`) across Metal, Vulkan, D3D11, WebGPU, WebGL2, and all 5 `Shader3D` emitters.

```blood
let env_img = fletch_3d.gen_env_equirect_from_skybox(sky, 64u32, 32u32)
let env_tex = fletch_2d.load_texture_from_image(env_img)

fletch_3d.draw_skybox_3d(sky)
fletch_3d.set_env_map_3d(env_tex)
fletch_3d.set_material_ext_3d(fletch_3d.Material3DExt.clearcoat(0.92f32, 0.10f32))
fletch_3d.draw_mesh_3d(hero_mesh, xf, albedo_tex, fletch_core.WHITE)
```

## Retained `GpuMeshId` & Hardware Instancing

Upload static meshes once and draw single or instanced transforms without per-frame CPU vertex streaming:

```blood
let gpu_mesh = fletch_3d.load_mesh_gpu(static_mesh)
// Per frame:
fletch_3d.draw_mesh_gpu(gpu_mesh, model_xf, tex, fletch_core.WHITE)
// Or batch thousands of props with 80-byte Instance3D records:
fletch_3d.draw_mesh_gpu_instanced(gpu_mesh, instances, tex)
```

- Index bounds are verified by proved kernel `validate_gpu_mesh_indices` (`3/0`).
- Use `update_mesh_gpu` for in-place dynamic updates (skinned meshes, cloth, decals).
- **Measured (Apple M1 Metal `--release`):** `256,000` static + `51,200` shadow = **`307,200` tris/frame in `1.18 ms` (`850 fps`)**, `1.16×` faster than streaming.

## Custom WGSL 3D Shaders (`Shader3DId`)

Write vertex + fragment shaders once in WGSL and bind them straight onto `Draw3D` meshes. Five lazy emitters target MSL, GLSL 450, HLSL SM 5.0, WGSL, and GLSL ES 3.00 alongside CPU evaluation in `Headless.Software`. Three presets ship out of the box:

- `fletch_3d.SHADER_3D_WATER_WGSL` (animated Gerstner ocean waves + Fresnel)
- `fletch_3d.SHADER_3D_FOLIAGE_WIND_WGSL` (vertex wind sway)
- `fletch_3d.SHADER_3D_CLAY_STRATA_WGSL` (procedural tri-planar rock/clay strata)

```blood
let water_sh = fletch_3d.load_shader_3d_wgsl(fletch_3d.SHADER_3D_WATER_WGSL)?
fletch_3d.begin_shader_mode_3d(water_sh, time_sec)
fletch_3d.draw_mesh_3d(water_mesh, water_xf, fletch_core.TextureId.NONE, fletch_core.WHITE)
fletch_3d.end_shader_mode_3d()
```

## Models, Skeletal Animation & QEM LOD

- **`.obj` & binary glTF 2.0 `.glb`:** Loads meshes, PBR texture maps, `KHR_materials_clearcoat`, `KHR_materials_specular`, `KHR_materials_emissive_strength`, `EXT_meshopt_compression` (`meshopt_reconstruct_vertex_plane`, `8/0` proved), skins, morph targets (up to 16/primitive), and animations.
- **Skeletal animation (CPU + hardware GPU):** TRS/slerp sampling, `skin_mesh_into` (`30/0` proved, mirrored-bone cofactor normals), `blend_morph_targets_into` (`12/0` proved), `blend_skeleton_poses_into` (`17/0` proved, masked shortest-path slerp), and `AnimBlender3D` crossfade state machine. For hardware skinning (`MAX_BONES = 64`, `4 KiB` bone palette, `20 B/vert` `u8x4`/`f32x4` attribute stream across main, shadow, and custom tangent-aware `Shader3D` passes on all 6 GPU backends + `Headless.Software`), use `load_mesh_gpu_skinned`, `set_mesh_gpu_skin`, `draw_mesh_gpu_skinned`, `draw_mesh_gpu_skinned_instanced`, `pack_skin_weights_into` (`70/0` proved), `pack_skin_palette_into` (`40/0` proved), and `skin_packed_mesh_into`:

```blood
let skinned = fletch_3d.load_mesh_gpu_skinned(base_mesh, skin_weights)
fletch_3d.draw_mesh_gpu_skinned(skinned, xf, albedo_tex, fletch_core.WHITE, bone_mats)
fletch_3d.draw_mesh_gpu_skinned_instanced(skinned, instances, albedo_tex, bone_mats)
```
- **Garland-Heckbert QEM LOD:** Position-welded crack-free UV-seam edge collapse (`simplify_mesh_3d`, `lod_accumulate_quadrics` `19/0` proved) with `f64` symmetric quadrics and hysteresis selection via `LodGroup3D.select_lod`.

> For CPU software rasterization against `fletch_2d.Framebuffer`, use the free functions `fletch_3d.rasterize_triangle_3d(mut fb, ...)`, `fletch_3d.rasterize_batch_3d*(mut fb, ...)`, `fletch_3d.rasterize_mesh_3d_custom*(mut fb, ...)`, and `fletch_3d.draw_skybox(mut fb, ...)`.
