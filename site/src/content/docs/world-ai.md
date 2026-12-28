---
title: World, Terrain & AI
description: Chunked TerrainField DDA raycasts, capsule terrain collision, prop scatter, decals, Bvh3D, NavMesh3D funnel pathing, TileMap2D, GridAStar, FlowField2D, boids, and FABRIK IK.
section: Physics & World
order: 8
---

Fletch separates geometry, terrain, and navigation (`fletch_3d`, `fletch_core`, `fletch_2d`) from dynamics (`fletch_physics3d`, `fletch_physics2d`) so every layer stays `caps: []`, zero-allocation in query hot paths, and verified with `std.Tape` property tests.

## Terrain Heightfields & Decals (`fletch_3d`)

- **`TerrainField`:** Piecewise-linear heightfield matching `gen_mesh_heightmap` diagonal splitting (`new`, `flat`, `from_image` up to `2049×2049`).
- **Sampling & DDA Raycast:** Exact `f64` height sampling, smooth/face normals, slope cosine, and Amanatides-Woo DDA `raycast` (**`337 ns`/ray** on an `8,192`-tri rolling heightfield).
- **Chunked Meshing:** `build_chunk_metas`, `cull_terrain_chunks` (`5/0` proved), and zero-alloc `terrain_build_grid_into` (`70/0` proved).
- **Direct Heightfield Collision (`fletch_physics3d`):** Call the free functions `fletch_physics3d.terrain_collide_capsule(terrain, cap, skin)` (`terrain_collide_capsule_cells` `43/0` proved) and `fletch_physics3d.terrain_collide_sphere(terrain, center, r)` to drive BVH-free `CharacterState3D.step_on_terrain` (**`1.72 µs`/step**).
- **Prop Scatter:** Deterministic `gen_prop_scatter` (`8/0` proved) filters by slope, altitude, avoid-radius, and minimum spacing into `Instance3D` buffers (`51.2 µs` for 128 props).
- **Dynamic Decals:** Chronological zero-alloc `DecalPool3D` conforms 3×3 decals to terrain triangles (`decal_build_terrain_mesh_into` `76/0` proved, `45.4 µs` for 64 decals). For wall/surface decals from physics traces, call `fletch_physics3d.spawn_decal_from_trace3d`.

## 3D `Bvh3D` & Inverse Kinematics (`fletch_3d`)

- **`Bvh3D`:** Flat iterative `[u32; 64]` stack traversal (zero recursion, cycle-guarded) with `raycast` (`36/0` proved, **`22.50×` speedup** vs brute force on a 2,304-tri torus), `raycast_transformed`, `query_aabb`, and `query_aabb_capped`.
- **Inverse Kinematics:** Exact `f64` Law-of-Cosines `solve_two_bone_ik_3d` / `solve_two_bone_ik_2d`, pole-stabilized zero-alloc `solve_fabrik_3d` (`67/0` proved, **`243 ns`/solve**), and antiparallel-safe `solve_aim_ik_3d`.

## 2D Tilemaps, A*, Flow-Fields & Boids (`fletch_core`, `fletch_2d`)

- **`TileMap2D` (`fletch_core`):** Swept axis-separated `move_and_slide` (**`17.7 ns`/move**). Render with `fletch_2d.draw_tilemap(...)` and register into 2D collision with `fletch_physics2d.CollisionWorld2D.spawn_tilemap(...)`.
- **`GridAStar` (`fletch_core`):** Generation-stamped indexed binary min-heap (`find_path` `36/0` proved, corner-cutting blocked, **`0.163 ms`/search** on a 64×64 double-wall maze).
- **`FlowField2D` (`fletch_2d`):** Multi-goal BFS cost field + corner-safe 8-direction vector field (`build_from_goals` `122/0` proved, **`60.5 µs`/64×64 rebuild**, `2.70×` faster than single A*).
- **Steering & Flocking (`fletch_2d`):** Pure `seek_2d`, `flee_2d`, `arrive_2d`, `pursue_2d`, `evade_2d`, and `SpatialGrid2D`-accelerated `step_flock_2d` (`22/0` proved, `187.9 µs` for 512 boids).

## 3D NavMesh & SSFA Funnel (`fletch_3d`)

Zero-alloc convex polygon navigation mesh (up to 6 verts/poly, 32 area cost tags) with string-pulled funnel paths:

- **Builders:** `NavMesh3D.from_triangles`, `from_mesh`, `from_terrain`, `from_terrain_with_obstacles`, and the cross-package helper `fletch_physics3d.navmesh3d_from_collision_terrain(cw, hf_collider, max_slope_deg, step_cells, obstacle_qf, margin)`.
- **Pathfinding & Queries:** `nav3d_compute_poly_bounds` (`11/0` proved), `find_nearest_poly`, reusable `NavQuery3D.find_path_into` (strictly zero heap allocs once sized, **`23.9 µs`/query** across 932 polygons, `200/200` reached), `nav3d_raycast`, `nav3d_move_along_surface`, and `NavMesh3D.debug_draw`.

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

> Migrating from `v0.1.0-beta.11`? `NavMesh3D.from_collision_terrain` moved to the free function `fletch_physics3d.navmesh3d_from_collision_terrain`, and `tilemap.draw` moved to `fletch_2d.draw_tilemap`. See [Packages & Migration](/fletch/docs/packages/).
