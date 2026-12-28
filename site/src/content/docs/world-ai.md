---
title: Terrain, Navigation & AI
description: Use chunked TerrainField heightfields, prop scatter, decals, Bvh3D, inverse kinematics, TileMap2D, GridAStar, FlowField2D, flocking, and NavMesh3D funnel pathfinding.
section: Physics & World
order: 8
---

Geometry queries, terrain meshing, inverse kinematics, and navigation live in [`fletch_3d`](/fletch/api/fletch_3d/), [`fletch_core`](/fletch/api/fletch_core/), and [`fletch_2d`](/fletch/api/fletch_2d/), staying completely pure (`caps: []`) and zero-allocation in query hot loops.

## Terrain Heightfields, Scatter & Decals (`fletch_3d`)

- **[`TerrainField`](/fletch/api/fletch_3d/#terrainfield):** piecewise-linear heightfield matching `gen_mesh_heightmap` diagonal splitting (`new`, `flat`, `from_image` up to `2049×2049`).
- **Sampling & raycasts:** exact `f64` height sampling, smooth/face normals, slope cosine, and Amanatides-Woo DDA `raycast`.
- **Chunked meshing:** `build_chunk_metas`, `cull_terrain_chunks`, and zero-alloc `terrain_build_grid_into`.
- **Direct heightfield collision:** call `fletch_physics3d.terrain_collide_capsule` and `fletch_physics3d.terrain_collide_sphere` to drive BVH-free `CharacterState3D.step_on_terrain`.
- **Prop scatter:** deterministic `gen_prop_scatter` filters by slope, altitude, avoid-radius, and minimum spacing directly into `Instance3D` buffers.
- **Terrain decals:** zero-alloc `DecalPool3D` conforms 3×3 decals to terrain triangles (`decal_build_terrain_mesh_into`). For wall or surface decals from physics traces, use `fletch_physics3d.spawn_decal_from_trace3d`.

## `Bvh3D` & Inverse Kinematics (`fletch_3d`)

- **[`Bvh3D`](/fletch/api/fletch_3d/#bvh3d):** flat iterative `[u32; 64]` stack traversal (zero recursion) with `raycast`, `raycast_transformed`, `query_aabb`, and `query_aabb_capped`.
- **IK solvers:** exact `f64` Law-of-Cosines `solve_two_bone_ik_3d` and `solve_two_bone_ik_2d`, pole-stabilized zero-alloc `solve_fabrik_3d`, and antiparallel-safe `solve_aim_ik_3d`.

## 2D Tilemaps, A*, Flow-Fields & Boids

- **[`TileMap2D`](/fletch/api/fletch_core/#tilemap2d):** swept axis-separated `move_and_slide`. Render via `fletch_2d.draw_tilemap` and register into 2D collision via `fletch_physics2d.CollisionWorld2D.spawn_tilemap`.
- **[`GridAStar`](/fletch/api/fletch_core/#gridastar):** generation-stamped indexed binary min-heap with corner-cutting prevention.
- **[`FlowField2D`](/fletch/api/fletch_2d/#flowfield2d):** multi-goal BFS cost field and corner-safe 8-direction vector field — faster than running individual A* queries when many units share goals.
- **Steering & flocking:** `seek_2d`, `flee_2d`, `arrive_2d`, `pursue_2d`, `evade_2d`, and `SpatialGrid2D`-accelerated `step_flock_2d`.

## 3D NavMesh & Funnel Pathfinding (`fletch_3d`)

[`NavMesh3D`](/fletch/api/fletch_3d/#navmesh3d) stores convex polygons (up to 6 vertices/poly, 32 area cost tags) paired with string-pulled SSFA funnel pathfinding:

- **Builders:** `NavMesh3D.from_triangles`, `from_mesh`, `from_terrain`, `from_terrain_with_obstacles`, and `fletch_physics3d.navmesh3d_from_collision_terrain`.
- **Queries:** `find_nearest_poly`, zero-alloc reusable `NavQuery3D.find_path_into`, `nav3d_raycast`, `nav3d_move_along_surface`, and `NavMesh3D.debug_draw`.

```blood
let nav = fletch_3d.NavMesh3D.from_terrain_with_obstacles(terrain, 45.0f32, 1u32, obstacles)
let q = fletch_3d.NavQuery3D.new(nav.poly_count())
let filter = fletch_3d.NavFilter3D.default()
let waypoints: Vec<math.Vec3> = Vec.with_capacity(256u64)
let res = q.find_path_into(
    nav,
    start,
    goal,
    math.Vec3.new(2.5f32, 6.0f32, 2.5f32),
    filter,
    mut waypoints,
)
```
