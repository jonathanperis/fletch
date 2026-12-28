---
title: Packages & Migration
description: Acyclic 8-package pure-Blood DAG, granular .Git install recipes, allow_callbacks rules, and the complete v0.1.0-beta.11 to v0.1.0-beta.12 migration guide.
section: Start
order: 2
---

Starting in **`v0.1.0-beta.12`**, Fletch splits its former monolithic `pkg/fletch` (`122,700` total LOC incl. tests / `2,852` `pub` symbols) into an **acyclic 8-package pure-Blood DAG** alongside 6 thin platform backends. Every pure package declares `caps: []`, `test_caps: []`, zero FFI, zero cross-namespace declarations, and zero `needs { std.* }` dependencies.

## 8-Package Pure-Blood DAG

Pick the exact slice your project needs, or depend on `pkg/fletch` as an umbrella that pulls all 7 sibling packages together:

| Package | Lib LOC | `pub` Symbols | Direct Dependencies | Purpose |
|---|---:|---:|---|---|
| [`fletch_core`](/fletch/api/fletch_core/) | 6,014 | 587 | `math`, `color`, `image` | Core types, 82-key `Input`, `Time`, `Camera2D`, `Replay`, `TileMap2D`, `GridAStar`, `SpatialGrid2D`, `TransformGraph3D`, `SurfacePropTable`, `RenderState3D` |
| [`fletch_audio`](/fletch/api/fletch_audio/) | 7,656 | 214 | `math`, `flac` | Standalone WAV/FLAC/QOA/streaming Ogg & MP3 codecs, `Mixer`, priority voice stealing, 3D spatial voices, ducking, SFX synth, DSP |
| [`fletch_physics2d`](/fletch/api/fletch_physics2d/) | 15,522 | 369 | `fletch_core`, `math` | Zero-graphics 3-DOF `PhysicsWorld2D`, 3-tree `DynamicBvh2D`, `QuadBvh2D`, anti-ghost `Chain2D`/`TileGrid2D`, 12-color TGS, `CharacterState2D`, `"FPS2"` snapshots |
| [`fletch_2d`](/fletch/api/fletch_2d/) | 17,561 | 521 | `fletch_core`, `math`, `color`, `image`, `shader`, `noise` | `Draw`, `Batcher`, shapes, textures/KTX2, `Path2D` AA, TrueType/CFF1/SDF/OpenType text, 15 `PostFxKind` presets, sprites, particles, `Framebuffer` |
| [`fletch_ui`](/fletch/api/fletch_ui/) | 3,556 | 76 | `fletch_core`, `fletch_2d`, `math` | Zero-global `UiContext`, widgets, modals, gamepad focus ring, split panes, virtual lists, color picker, multiline clipboard editor |
| [`fletch_3d`](/fletch/api/fletch_3d/) | 21,354 | 526 | `fletch_core`, `fletch_2d`, `math`, `color`, `image`, `shader`, `materials` | `Draw3D`, `Camera3D`, PBR GGX/clearcoat/SSS, CSM/PCSS, `Skybox3D`/IBL, WGSL `Shader3D`, `GpuMeshId`, glTF/OBJ, `AnimBlender3D`, `TerrainField`, `NavMesh3D` |
| [`fletch_physics3d`](/fletch/api/fletch_physics3d/) | 31,224 | 509 | `fletch_core`, `fletch_3d`, `math` | `QuadBvh3D`, `DynamicBvh3D`, ghost-edge elimination, 8-wide hull SAT/GJK+EPA, bullet CCD, sleep islands, wide TGS, `Ragdoll3D`, `Cloth3D`, `"FPS3"` snapshots |
| [`fletch`](/fletch/api/fletch/) | 1,872 | 83 | all 7 above + `math`, `color`, `image`, `materials` | Thin umbrella + `Headless.Software`, `debug_draw_collision2d`, `debug_draw_physics2d`, `update_particles_2d_in_world` |

> Need only audio in a CLI tool or server? Depend on `fletch_audio` — it locks only `flac`, `fletch_audio`, and `math`. Need only headless 2D physics on a rollback server? Depend on `fletch_physics2d` — it locks only `color`, `fletch_core`, `fletch_physics2d`, `image`, and `math`.

## Granular `package.blood` Recipes

### Pure Audio-Only Tool

```blood
deps: [
    Dep { name: "fletch_audio", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch_audio" },
    Dep { name: "math", source: .Std },
    Dep { name: "flac", source: .Std },
]
```

### Pure 2D + Studio UI Game (Headless / Web)

```blood
deps: [
    Dep { name: "fletch_core", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch_core" },
    Dep { name: "fletch_2d", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch_2d" },
    Dep { name: "fletch_ui", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch_ui" },
    Dep { name: "fletch_web", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch_web" },
]
```

### Native macOS App (`allow_ffi` + `allow_callbacks`)

Native OS backends export `@c_fn("fletch_<os>_audio_pull_cb")` for lock-free OS pull-thread audio. Blood `0.0.22` requires external `.Git` consumers to opt in explicitly:

```blood
deps: [
    Dep { name: "fletch", source: .Git, url: "https://github.com/jonathanperis/fletch", tag: "v0.1.0-beta.13", path: "pkg/fletch" },
    Dep {
        name: "fletch_mac",
        source: .Git,
        url: "https://github.com/jonathanperis/fletch",
        tag: "v0.1.0-beta.13",
        path: "pkg/fletch_mac",
        allow_ffi: true,
        allow_callbacks: ["fletch_mac_audio_pull_cb"],
    },
]
```

Callback names by backend:

- `pkg/fletch_mac` → `"fletch_mac_audio_pull_cb"`
- `pkg/fletch_ios` → `"fletch_ios_audio_pull_cb"`
- `pkg/fletch_linux` → `"fletch_linux_audio_pull_cb"`
- `pkg/fletch_android` → `"fletch_android_audio_pull_cb"`
- `pkg/fletch_win` → `"fletch_win_audio_pull_cb"`
- `pkg/fletch_web` → none (zero FFI, zero callbacks, zero JS imports)

## Full `v0.1.0-beta.11` → `v0.1.0-beta.12` Migration Table

Blood `0.0.22` forbids external packages from declaring public items or companion methods inside a foreign package's namespace. Update `fletch.*` references to their owning package namespace and convert cross-package method calls to free functions:

| Former (`v0.1.0-beta.11`) | New (`v0.1.0-beta.12`) |
|---|---|
| `fletch.{Rgba, Rect, RectF, Camera2D, TextureId, RenderTextureId, ShaderId, Input, Time, WindowControl, ReplayFrame, Headless.Replay, TransformGraph3D, TileMap2D, GridAStar, SpatialGrid2D, SurfacePropId, ColliderMotion, DepthTest3D, CullMode3D, RenderState3D}` | `fletch_core.*` |
| `fletch.{Mixer, SoundSlotMap, OggStream, Mp3Stream, MusicStream, Audio, AudioControl, Headless.Audio, audio_*}` | `fletch_audio.*` |
| `fletch.{DynamicBvh2D, QuadBvh2D, CollisionWorld2D, PhysicsWorld2D, PhysicsSnapshot2D, CharacterState2D, QueryFilter2D, physics2d_*}` | `fletch_physics2d.*` |
| `fletch.{Draw, Framebuffer, RenderTextureSlot, RenderTextureSlotMap, Batcher, TextureSlotMap, ShaderSlotMap, PostFxPass, PostFxKind, Path2D, SpriteAnimator, FlowField2D, ParticleEmitter2D, Trail2D, gen_image_checked, image_encode_png, fb_*, glyph_*, path2d_*}` | `fletch_2d.*` |
| `fletch.{UiContext, UiStyle, UiTextboxState, UiMultilineState, UiColorPickerState, ui_*}` | `fletch_ui.*` |
| `fletch.{Draw3D, Camera3D, Mesh3D, Model3D, LightRig, Material3D, Skybox3D, Bvh3D, Frustum3D, TerrainField, TerrainContact3D, LodGroup3D, DecalPool3D, NavMesh3D, ParticleEmitter3D, RibbonTrail3D, Shader3DSlotMap, skin_mesh_into, eval_pbr_ggx_fog_batch}` | `fletch_3d.*` |
| `fletch.{QuadBvh3D, ConvexHull3D, CollisionWorld3D, PhysicsWorld3D, PhysicsSnapshot3D, CharacterState3D, Ragdoll3D, Cloth3D, Capsule3D, QueryFilter3D, physics3d_*, cloth_*, gjk3d_*}` | `fletch_physics3d.*` |
| `fletch.Collision3D` / `fletch.Collision3D.Control` / `fletch.Collision3D.World` | `fletch_physics3d.Collision3D` / `fletch_physics3d.Collision3D.Control` / `fletch_physics3d.Collision3D.World` |
| `tilemap.draw(...)` | `fletch_2d.draw_tilemap(map, ...)` |
| `cw2d.debug_draw(...)` / `pw2d.debug_draw(...)` | `fletch.debug_draw_collision2d(...)` / `fletch.debug_draw_physics2d(...)` |
| `fb.rasterize_triangle_3d(...)` / `fb.rasterize_batch_3d*(...)` / `fb.rasterize_mesh_3d_custom*(...)` / `fb.draw_skybox(...)` | `fletch_3d.rasterize_triangle_3d(mut fb, ...)` / `fletch_3d.rasterize_batch_3d*(mut fb, ...)` / `fletch_3d.rasterize_mesh_3d_custom*(mut fb, ...)` / `fletch_3d.draw_skybox(mut fb, ...)` |
| `terrain.collide_capsule(cap, skin)` / `terrain.collide_sphere(center, r)` | `fletch_physics3d.terrain_collide_capsule(terrain, cap, skin)` / `fletch_physics3d.terrain_collide_sphere(terrain, center, r)` |
| `em3d.update_in_world(...)` | `fletch_physics3d.update_particles_3d_in_world(mut em3d, ...)` |
| `NavMesh3D.from_collision_terrain(...)` | `fletch_physics3d.navmesh3d_from_collision_terrain(...)` |
| `em2d.update_in_world(...)` | `fletch.update_particles_2d_in_world(mut em2d, ...)` |
| `fletch.Headless.Software` / `fletch.Headless.Control` | `fletch.Headless.Software` / `fletch.Headless.Control` *(unchanged)* |

> **Check `allow_caps` on pure consumers:** Moving `step_parallel` out of `pkg/fletch` in `v0.1.0-beta.11` removed the `.Scheduler` leak, so `caps: []` and Wasm32 consumers load all 8 packages cleanly. Use the pure 3-phase `begin_island_step` / `finish_island_step` API when driving multi-threaded physics from an app that owns `std.tasks.Tasks`.
