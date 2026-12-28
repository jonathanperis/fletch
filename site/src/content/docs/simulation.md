---
title: Simulation & Physics
description: Fixed-step loops, scene graphs, fletch_physics2d (3-DOF TGS, Chain2D, CharacterState2D, FPS2), and fletch_physics3d (QuadBvh3D, ghost-edge elimination, 8-wide hull SAT, GJK/EPA, CCD, pure 3-phase island stepping, Ragdoll3D, XPBD Cloth3D, FPS3).
section: Physics & World
order: 7
---

All physics and collision packages stay strictly pure (`caps: []`, zero FFI, zero graphics dependencies for `fletch_physics2d`), with zero heap allocations in steady-state hot loops and deterministic replay across native and Wasm32 targets.

## Fixed-Step Loop & Scene Graph (`fletch_core`)

- **`FixedStepLoop`:** Clamps frame `dt`, prevents spiral-of-death accumulation, exposes interpolation `alpha`, and guards against `NaN` accumulators.
- **`TransformGraph3D`:** Generational `NodeId` hierarchy with intrusive child lists, cycle rejection, `despawn_subtree`, dirty-subtree pruning, and `update_world_transforms` (`27/0` proved, **`47.1 ns`/node** on 4,096 nodes).

## 2D Collision & Physics (`fletch_physics2d`)

`fletch_physics2d` depends only on `fletch_core` and `math` — ideal for headless servers, deterministic rollback fighters, and 2D platformers.

- **6 Unified Shapes:** `Circle`, rotated `Box` (OBB), rotated `Capsule`, rounded `ConvexPoly2D` (up to 8 verts via `f64` Andrew's monotone chain), anti-ghost `Chain2D` (open/closed, one-sided/two-sided), and `TileGrid2D` (`TileGrid2D.bake_chains()` emits merged anti-ghost chains with per-tile `SurfacePropId`).
- **3-Tree Broadphase & 4-Wide SIMD BVH:** `DynamicBvh2D` (static, kinematic, and dynamic trees) plus 4-wide SIMD `QuadBvh2D` per-segment `Chain2D` BVH (`dyn_bvh2d_query_aabb` `10/0`, `quad_bvh2d_query_ray` `11/0` proved). `10k` AABB queries run **`9.88×` faster** than linear scan (`0.330 ms`).
- **3-DOF Soft-Step TGS Solver:** 8-wide SIMD 12-color TGS (`physics2d_solve_aosoa_block_x8`, `103/0` proved; scalar overflow fallback on color 11), 2-point clipped manifolds with `ContactManifoldCache2D` warm-starting, union-find sleep islands (`1,024/1,024` asleep in `34` frames at **`121.48 ns/step`**), 9 articulated joints + breakables, bilateral bullet CCD, and `ContactEventKind.{Begin, End, Hit}`.
- **Plane-Solving Mover (`CharacterState2D`):** Zero-alloc swept mover with platform carry, crouch clearance, corner slide, and ground snapping (`solve_planes_2d` `7/0`, `clip_vector_2d` `3/0` proved, **`0.859 µs/step`**).
- **Unified World & `"FPS2"` Rollback:** `CollisionWorld2D.spawn_tilemap` registers a `fletch_core.TileMap2D` directly. `PhysicsSnapshot2D` captures/restores the full world with zero heap allocs after warmup (`20.21 µs/roundtrip`, strict `"FPS2"` wire validation, **`15,621 B`** for 128 bodies).
- **Immediate-Mode Service:** `service fletch_physics2d.Collision2D` backed by `layer fletch_physics2d.Collision2D.World(max_colliders)`. For debug rendering, call `fletch.debug_draw_collision2d` / `fletch.debug_draw_physics2d` from the umbrella package.

```blood
let cw = fletch_physics2d.CollisionWorld2D.new(512u64)
let pw = fletch_physics2d.PhysicsWorld2D.new(256u64)
let _ = cw.spawn_tilemap(move tilemap, math.Vec2.ZERO, fletch_core.CollisionFilter.SOLID, fletch_core.SurfacePropId.DEFAULT)

// Each fixed tick (zero heap allocations after warmup):
let stats = pw.step_with_collision(mut cw, 1.0f32 / 60.0f32)
```

## 3D Collision & Traces (`fletch_physics3d`)

`CollisionWorld3D` pairs Source-engine-inspired trace ergonomics (`SurfacePropTable`, `CONTENTS_*` / `MASK_*`, `CollisionFilter`) with Jolt/Box2D-v3-style broadphase and narrowphase primitives:

- **7 Unified Shapes:** `Sphere`, oriented `Box`, `Capsule`, `ConvexHull3D` (up to 64 verts / 128 faces), `TriMesh` (compact `4 B/tri` `TriMeshNeighbors3D` directed half-edge ghost-edge elimination), `Heightfield`, and `Compound`.
- **Dual-Tree 4-Wide SIMD `QuadBvh3D` & `DynamicBvh3D`:** Split preorder static BVH + dynamic BVH (`quad_bvh3d_query_aabb` `11/0`, `quad_bvh3d_query_ray` `11/0`, `collision3d_dyn_bvh_aabb_candidates` `13/0` proved).
- **Exact Sweeps & Hull SAT:** Zero-alloc `f64` Gino van den Bergen GJK-Raycast (`trace_hull` **`58×` faster** than marched sweeps), 8-wide SIMD hull support (`wide_support_x8` `13/0`, **`5.82×` faster**), and `gjk_collide_hulls_sat` (**`20.41×` faster** on near-pairs).
- **Mover & Typed Effect Layer:** `CharacterState3D.step_in_world` (water buoyancy/drag, `SURF_SLIPPERY`, `SURF_CLIMBABLE`, stair step-up) and `service fletch_physics3d.Collision3D` (`layer fletch_physics3d.Collision3D.World(max_colliders)`).
- **Measured:** 256 rotated static + 32 dynamic colliders, 2,000 rays **`1.971 ms` vs `21.879 ms` brute (`11.10×`, `655/655` parity)**; unified 64-body 3D world **`0.978 ms/frame`**.

## 3D Rigid-Body Physics, CCD & Pure 3-Phase Island Stepping

`PhysicsWorld3D` supports all 16 shape pairs, `ContactManifoldCache3D` warm-starting (`6.0 cm` matching radius), AoSoA 8-wide SIMD TGS Softness (`physics3d_solve_aosoa_block_x8`, `218/0` proved), articulated joints (`Fixed`, `Slider`, `Hinge`, `SwingTwist`, `Generic6Dof` + implicit PD servos + break events), bullet CCD (`100/100` thin-wall stops at `240 m/s`), and deterministic **`"FPS3"` `PhysicsSnapshot3D`** (`0.050 ms/roundtrip`).

```blood
// Unified rigid bodies + static/kinematic CollisionWorld3D + bullet CCD:
let bdef = fletch_physics3d.Body3DDef.sphere(pos, 0.30f32, 5.2f32).with_bullet(true)
let bid = pw.spawn_body(bdef)
let _ = cw.spawn_from_body3d(pw, bid, fletch_core.CollisionFilter.SOLID, fletch_core.SurfacePropId.DEFAULT)
let _ = pw.step_with_collision(mut cw, 1.0f32 / 60.0f32, 8u32)
```

To keep `fletch_physics3d` strictly `caps: []` and Wasm32-clean without leaking `std.tasks.Tasks`, parallel island solving uses a pure **3-phase split API**:

```blood
let step = pw.begin_island_step(dt, 8u32)
// Pure single-threaded fallback (or dispatch step.island_jobs via std.tasks.par_for_chunks_mut):
for i in 0..step.island_jobs.len() {
    step.island_jobs[i].solve()
}
let stats = pw.finish_island_step(step)
```

## Articulated Ragdolls (`Ragdoll3D`) & XPBD `Cloth3D`

- **`Ragdoll3D`:** Composes `PhysicsWorld3D` and `fletch_3d.Skeleton` with `spawn_from_defs` and 10-limb/9-joint `Ragdoll3D.spawn_humanoid_preset`, velocity-tracking kinematic pose blending, dynamic promotion, and zero-alloc `sync_to_pose_into`. **`8×10`-limb humanoids (`80` limbs, `72` joints) settle `80/80` asleep by frame 360 (`0.623 ms/step`).**
- **`Cloth3D`:** Zero-alloc XPBD grids and ropes with 8-wide SIMD graph-colored distance/shear constraints (`cloth_xpbd_solve_color_x8`, `71/0` proved) and dihedral bending (`cloth_xpbd_solve_dihedral_bend`, `45/0` proved), aerodynamic wind, heightfield/world collision, and smooth double-sided `build_mesh_into`. **`16×16` patch runs in `0.352 ms/frame`.**

See [Verification & Benchmarks](/fletch/docs/verification/) for full Apple M1, AMD EPYC, and honest head-to-head Box2D `v3.1.1` / Jolt `v5.7.0` comparisons.
