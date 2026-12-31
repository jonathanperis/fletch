---
title: Packages & Project Setup
description: Choose between granular pure packages and the fletch umbrella, configure native audio pull callbacks, and migrate cleanly from earlier prereleases.
section: Start
order: 2
---

Fletch is organized as an **acyclic 10-package pure-Blood DAG** plus six thin platform backends (including zero-FFI `fletch_web` for Wasm32). Every pure package declares `caps: []`, `test_caps: []`, zero FFI, and zero `std.*` effect leaks.

## Pure Engine Packages

Choose only the slice your project needs, depend on [`fletch`](/fletch/api/fletch/) as a thin umbrella over the 4 core pure packages (`fletch_core`, `fletch_2d`, `fletch_3d`, `fletch_physics2d`) with 3 opt-in siblings (`fletch_audio`, `fletch_ui`, `fletch_physics3d`), or inspect the two pure shared renderer cores (`fletch_vk`, `fletch_metal_core`) used by the native backends:

| Package | Role | Direct Dependencies |
|---|---|---|
| [`fletch_core`](/fletch/api/fletch_core/) | Types (`Rgba`, `Rect`, `RectF`, `Camera2D`, handles), 82-key `Input`, `Time`, `WindowControl`, `"FRPL"` replays, `TileMap2D`, `GridAStar`, `SpatialGrid2D`, `TransformGraph3D`, `RenderState3D` | `math`, `color`, `image` |
| [`fletch_audio`](/fletch/api/fletch_audio/) | Standalone WAV/FLAC/QOA/streaming Ogg & MP3 codecs, `Mixer`, priority voice stealing, 3D spatial voices, sub-buses, procedural SFX, DSP | `math`, `flac` |
| [`fletch_physics2d`](/fletch/api/fletch_physics2d/) | Zero-graphics 3-DOF `PhysicsWorld2D`, `DynamicBvh2D`, `QuadBvh2D`, anti-ghost `Chain2D`/`TileGrid2D`, joints, CCD, `CharacterState2D`, `"FPS2"` snapshots | `fletch_core`, `math` |
| [`fletch_2d`](/fletch/api/fletch_2d/) | `Draw`, `Batcher`, shapes, textures/KTX2, `Path2D` vector AA, TTF/TTC/CFF1/SDF/OpenType text, WGSL 2D shaders, 16 `PostFxKind` passes, sprites, particles, `Framebuffer` | `fletch_core`, `math`, `image`, `shader`, `noise` |
| [`fletch_ui`](/fletch/api/fletch_ui/) | Zero-global `UiContext`, core and Studio widgets, modals, popups, virtual lists, color picker, clipboard editor, gamepad focus ring | `fletch_core`, `fletch_2d`, `math` |
| [`fletch_3d`](/fletch/api/fletch_3d/) | `Draw3D`, `Camera3D`, 16-light PBR, CSM/PCSS shadows, `Skybox3D`/IBL, WGSL `Shader3D`, `GpuMeshId`, GPU skeletal skinning, glTF/OBJ, `TerrainField`, QEM LOD, IK, `NavMesh3D` | `fletch_core`, `fletch_2d`, `math`, `color`, `image`, `shader`, `materials` |
| [`fletch_physics3d`](/fletch/api/fletch_physics3d/) | `CollisionWorld3D`, `PhysicsWorld3D`, `QuadBvh3D`, `DynamicBvh3D`, ghost-edge elimination, GJK/EPA, bullet CCD, pure 3-phase islands, `Ragdoll3D`, `Cloth3D`, `CharacterState3D`, `"FPS3"` snapshots | `fletch_core`, `fletch_3d`, `math` |
| [`fletch`](/fletch/api/fletch/) | Thin umbrella integrating 4 core pure packages plus `Headless.Software`, `debug_draw_collision2d`, `debug_draw_physics2d`, and `update_particles_2d_in_world` (`fletch_audio`, `fletch_ui`, and `fletch_physics3d` are opt-in siblings) | `fletch_core`, `fletch_2d`, `fletch_3d`, `fletch_physics2d`, `math`, `color`, `image`, `materials` |
| [`fletch_vk`](/fletch/api/fletch_vk/) | Pure shared Vulkan ABI structs and `VkContext` renderer core (`service VkSys`) used by `fletch_linux` and `fletch_android` | `fletch_core`, `fletch_2d`, `fletch_3d`, `math`, `image`, `abi` |
| [`fletch_metal_core`](/fletch/api/fletch_metal_core/) | Pure shared Metal ABI structs and `MetalContext` renderer core (`service MetalSys`) used by `fletch_mac` and `fletch_ios` | `fletch_core`, `fletch_2d`, `fletch_3d`, `math`, `image`, `abi` |

Live module counts, LOC, symbol totals, and doc coverage are tracked automatically in the [API Reference](/fletch/api/).

## Dependency Recipes (`package.blood`)

### Audio-Only CLI Tool or Server

Locks only `flac`, `fletch_audio`, and `math`:

```blood
deps: [
    Dep { name: "fletch_audio", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch_audio" },
    Dep { name: "math", source: .Blood },
    Dep { name: "flac", source: .Blood },
]
```

### Pure 2D Game + UI on Wasm32

Zero FFI, zero callbacks, zero JS host imports (`fletch_web` transitively depends on `fletch_3d` for its unified WebGPU/WebGL2 command stream):

```blood
deps: [
    Dep { name: "fletch_core", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch_core" },
    Dep { name: "fletch_2d", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch_2d" },
    Dep { name: "fletch_ui", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch_ui" },
    Dep { name: "fletch_web", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch_web" },
]
```

### Native Desktop App (`allow_ffi` + `allow_callbacks`)

Native OS backends register a lock-free `@c_fn("fletch_<os>_audio_pull_cb")` callback for OS pull-thread audio. Blood `0.0.22` requires external `.Git` consumers to opt in explicitly:

```blood
deps: [
    Dep { name: "fletch", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.21", path: "pkg/fletch" },
    Dep {
        name: "fletch_mac",
        source: .Git,
        url: "https://github.com/jonathanperis/fletch",
        tag: "v0.1.0-beta.21",
        path: "pkg/fletch_mac",
        allow_ffi: true,
        allow_callbacks: ["fletch_mac_audio_pull_cb"],
    },
]
```

Callback names by backend:

| Backend | Support Tier | `allow_callbacks` Entry |
|---|---|---|
| `pkg/fletch_mac` | Tier 1 | `["fletch_mac_audio_pull_cb"]` |
| `pkg/fletch_linux` | Tier 1 | `["fletch_linux_audio_pull_cb"]` |
| `pkg/fletch_win` | Tier 1 | `["fletch_win_audio_pull_cb"]` |
| `pkg/fletch_web` | Tier 1 | *(none — zero FFI, zero callbacks)* |
| `pkg/fletch_ios` | Tier 2 Experimental | `["fletch_ios_audio_pull_cb"]` |
| `pkg/fletch_android` | Tier 2 Experimental | `["fletch_android_audio_pull_cb"]` |

## Upgrading from `v0.1.0-beta.11`

If you are migrating from the pre-split monolithic `pkg/fletch` release, move symbols to their owning package namespace and convert cross-package helper methods to free functions:

| Former (`v0.1.0-beta.11`) | Current |
|---|---|
| `fletch.{Rgba, Rect, RectF, Camera2D, TextureId, RenderTextureId, ShaderId, Input, Time, WindowControl, ReplayFrame, Headless.Replay, TransformGraph3D, TileMap2D, GridAStar, SpatialGrid2D, SurfacePropId, ColliderMotion, DepthTest3D, CullMode3D, RenderState3D}` | `fletch_core.*` |
| `fletch.{Mixer, SoundSlotMap, OggStream, Mp3Stream, MusicStream, Audio, AudioControl, Headless.Audio, audio_*}` | `fletch_audio.*` |
| `fletch.{DynamicBvh2D, QuadBvh2D, CollisionWorld2D, PhysicsWorld2D, PhysicsSnapshot2D, CharacterState2D, QueryFilter2D, physics2d_*}` | `fletch_physics2d.*` |
| `fletch.{Draw, Framebuffer, RenderTextureSlot, RenderTextureSlotMap, Batcher, TextureSlotMap, ShaderSlotMap, PostFxPass, PostFxKind, Path2D, SpriteAnimator, FlowField2D, ParticleEmitter2D, Trail2D, gen_image_checked, image_encode_png, fb_*, glyph_*, path2d_*}` | `fletch_2d.*` |
| `fletch.{UiContext, UiStyle, UiTextboxState, UiMultilineState, UiColorPickerState, ui_*}` | `fletch_ui.*` |
| `fletch.{Draw3D, Camera3D, Mesh3D, Model3D, LightRig, Material3D, Skybox3D, Bvh3D, Frustum3D, TerrainField, TerrainContact3D, LodGroup3D, DecalPool3D, NavMesh3D, ParticleEmitter3D, RibbonTrail3D, Shader3DSlotMap, skin_mesh_into, eval_pbr_ggx_fog_batch}` | `fletch_3d.*` |
| `fletch.{QuadBvh3D, ConvexHull3D, CollisionWorld3D, PhysicsWorld3D, PhysicsSnapshot3D, CharacterState3D, Ragdoll3D, Cloth3D, Capsule3D, QueryFilter3D, physics3d_*, cloth_*, gjk3d_*}` | `fletch_physics3d.*` |
| `fletch.Collision3D` / `Control` / `World` | `fletch_physics3d.Collision3D` / `Control` / `World` |
| `tilemap.draw(...)` | `fletch_2d.draw_tilemap(map, ...)` |
| `cw2d.debug_draw(...)` / `pw2d.debug_draw(...)` | `fletch.debug_draw_collision2d(...)` / `fletch.debug_draw_physics2d(...)` |
| `fb.rasterize_triangle_3d(...)` / `fb.rasterize_batch_3d*(...)` / `fb.draw_skybox(...)` | `fletch_3d.rasterize_triangle_3d(mut fb, ...)` / `fletch_3d.rasterize_batch_3d*(mut fb, ...)` / `fletch_3d.draw_skybox(mut fb, ...)` |
| `terrain.collide_capsule(...)` / `terrain.collide_sphere(...)` | `fletch_physics3d.terrain_collide_capsule(...)` / `fletch_physics3d.terrain_collide_sphere(...)` |
| `em3d.update_in_world(...)` / `em2d.update_in_world(...)` | `fletch_physics3d.update_particles_3d_in_world(...)` / `fletch.update_particles_2d_in_world(...)` |
| `NavMesh3D.from_collision_terrain(...)` | `fletch_physics3d.navmesh3d_from_collision_terrain(...)` |
| `PhysicsWorld3D.step_parallel(...)` | `begin_island_step` → `pw.island_jobs[i].solve()` → `finish_island_step` |
