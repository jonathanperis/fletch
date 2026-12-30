---
title: 3D Rendering, PBR & Shaders
description: Build 3D scenes in fletch_3d with Camera3D, 16-light PBR materials, CSM/PCSS soft shadows, skyboxes, IBL, retained GpuMeshId, GPU skinning, glTF models, QEM LOD, and custom WGSL Shader3D.
section: Rendering & UI
order: 5
---

3D rendering, PBR lighting, procedural skies, custom WGSL 3D shaders, model loading, skeletal animation, and mesh simplification live in [`pkg/fletch_3d`](/fletch/api/fletch_3d/) (`caps: []`, zero FFI).

## Cameras & Frustum Culling

[`Camera3D`](/fletch/api/fletch_3d/#camera3d) uses right-handed ZO `[0, 1]` clip projections matching Metal, Vulkan, D3D11, and WebGPU natively. Built-in camera modes include `Free`, `Orbital`, `FirstPerson`, and `ThirdPerson` with gimbal clamping and screen-to-world ray picking (`screen_to_world_ray`).

[`Frustum3D`](/fletch/api/fletch_3d/#frustum3d) extracts Gribb-Hartmann ZO planes for culling individual bounds or bulk arrays via `fletch_3d.cull_boxes`.

## Lighting, Materials, Fog & Render State

- **16 local lights:** 4 primary `LightRig` lights (`Directional`, `Point`, `Spot`) plus 12 additional lights via `ExtraLights3D` and `set_extra_lights_3d`.
- **OpenPBR materials:** `Material3D` composes Blood's `materials.MatSpec`. Attach `normal_map`, `metallic_roughness_map`, and `emissive_map` via `PbrMaterialMaps` with per-vertex `vec4` tangents (`TBN`, handedness in `.w`) and dedicated per-map samplers.
- **Shading models & fog:** pick `.BlinnPhong`, `.PbrGgx`, or `.ClaySss` via `ShadingModel3D`, add clearcoat, wrap subsurface scattering, or Charlie velvet sheen (`Material3DExt.sheen` / `sheen_color`, `sheen_strength`, `sheen_roughness`) via `Material3DExt`, and configure distance + height `Fog3D` via `set_fog_3d`.
- **Color-space contract:** `.PbrGgx`, `.ClaySss`, and active `Material3DExt` features evaluate albedo, emissive, sheen, subsurface scattering, and fog in linear RGB without automatic sRGB output encoding. Render extended PBR passes into linear HDR `RGBA16F` targets (`load_render_texture_hdr`) and tone-map to LDR via `PostFxPass.agx` (or a custom post-FX shader); `.BlinnPhong` (including fog-only draws on LDR `RGBA8`) stays in sRGB. `Skybox3D` evaluates directly as `[0, 1]` sky radiance across every backend so `fog.sky_blend == 1.0` matches `draw_skybox_3d`.
- **Render state:** push/pop `depth_test`, `depth_write`, `cull_mode`, and `blend_mode` (`BlendMode3D.{Inherit, Alpha, Additive, Opaque}`) with `begin_render_state_3d` / `end_render_state_3d`. `.Inherit` preserves any enclosing 2D `begin_blend_mode` scope.

## Shadows, Skyboxes & Equirectangular IBL

- **Shadow mapping:** `begin_shadow_pass_3d` / `end_shadow_pass_3d` renders 3×3 PCF directional shadows. Use `CsmShadowConfig` and `begin_shadow_cascade_3d` for 2-cascade CSM with slope-scaled PCSS soft penumbras.
- **Procedural skies:** `Skybox3D` renders trig-free gradients with `elevation_bias`, starfields, dual-curtain aurora layers, and optional custom sky shaders.
- **Environment reflections:** bake any skybox once into an equirectangular environment texture via `gen_env_equirect_from_skybox` and bind it with `set_env_map_3d` for metallic Fresnel reflections and custom `Shader3D` `sample_env_map(dir, roughness)`.

```blood
let env_img = fletch_3d.gen_env_equirect_from_skybox(sky, 64u32, 32u32)
let env_tex = fletch_2d.load_texture_from_image(env_img)

fletch_3d.draw_skybox_3d(sky)
fletch_3d.set_env_map_3d(env_tex)
fletch_3d.set_material_ext_3d(fletch_3d.Material3DExt.clearcoat(0.92f32, 0.10f32))
fletch_3d.draw_mesh_3d(hero_mesh, xf, albedo_tex, fletch_core.WHITE)
```

## Retained `GpuMeshId` & Hardware Instancing

Upload static geometry once instead of streaming vertices every frame:

```blood
let gpu_mesh = fletch_3d.load_mesh_gpu(static_mesh)

// Single draw:
fletch_3d.draw_mesh_gpu(gpu_mesh, model_xf, tex, fletch_core.WHITE)

// Instanced batch (80-byte Instance3D records):
fletch_3d.draw_mesh_gpu_instanced(gpu_mesh, instances, tex)
```

Call `update_mesh_gpu` to update dynamic geometry (cloth, ribbons, morph output) in place without reallocating slot handles.

## Custom WGSL 3D Shaders (`Shader3DId`)

Write vertex and fragment shaders once in WGSL and compile lazily to MSL 3.x, GLSL 450, HLSL SM 5.0, WGSL, and GLSL ES 3.00 (plus CPU evaluation in `Headless.Software`). Three presets ship built in:

- `SHADER_3D_WATER_WGSL` — animated Gerstner ocean waves and Fresnel sheen
- `SHADER_3D_FOLIAGE_WIND_WGSL` — vertex wind sway
- `SHADER_3D_CLAY_STRATA_WGSL` — procedural tri-planar rock/clay strata

```blood
let water_sh = fletch_3d.load_shader_3d_wgsl("water", fletch_3d.SHADER_3D_WATER_WGSL)?
fletch_3d.begin_shader_mode_3d(water_sh, time_sec)
fletch_3d.draw_mesh_3d(water_mesh, water_xf, fletch_core.TextureId.NONE, fletch_core.WHITE)
fletch_3d.end_shader_mode_3d()
```

Custom `Shader3D` programs support world-space vertex displacement (`displace_world`), readable scene depth (`sample_scene_depth`, `screen_uv()`), up to 8 auxiliary texture slots (`sample_aux_lod`), 1024-byte `Params` blocks, `eval_extra_lights`, `sample_sky_ibl`, and `sample_env_map(dir, roughness)`.

## Models, Skeletal Skinning & QEM LOD

- **`.obj` & binary glTF 2.0 `.glb`:** loads meshes, PBR texture maps, `KHR_materials_clearcoat`, `KHR_materials_specular`, `KHR_materials_emissive_strength`, `EXT_meshopt_compression`, skins, morph targets (up to 16/primitive), and animations.
- **CPU animation:** TRS/slerp pose evaluation, `skin_mesh_into` (with mirrored-bone cofactor normals), `blend_morph_targets_into`, masked `blend_skeleton_poses_into`, and crossfading via `AnimBlender3D`.
- **Hardware GPU skinning (`MAX_BONES = 64`):** stream packed `20 B/vert` joint/weight buffers with a `4 KiB` bone palette across main, shadow, and custom tangent-aware `Shader3D` passes (including instanced draws) on every GPU backend and `Headless.Software`:

```blood
let skinned = fletch_3d.load_mesh_gpu_skinned(base_mesh, skin_weights)
fletch_3d.draw_mesh_gpu_skinned(skinned, xf, albedo_tex, fletch_core.WHITE, bone_mats)
fletch_3d.draw_mesh_gpu_skinned_instanced(skinned, instances, albedo_tex, bone_mats)
```

- **Simplification & LOD:** Garland-Heckbert quadric edge collapse (`simplify_mesh_3d`) preserves UV seams without cracks, paired with hysteresis selection via `LodGroup3D.select_lod`.

For CPU software rasterization against `fletch_2d.Framebuffer`, call the free functions `fletch_3d.rasterize_triangle_3d(mut fb, ...)`, `fletch_3d.rasterize_batch_3d*(mut fb, ...)`, `fletch_3d.rasterize_mesh_3d_custom*(mut fb, ...)`, and `fletch_3d.draw_skybox(mut fb, ...)`.
