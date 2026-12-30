---
title: Physics & Collision
description: Understand when to use CollisionWorld versus PhysicsWorld, build 2D and 3D simulations, drive character movers, ragdolls, and XPBD cloth, and capture rollback snapshots.
section: Physics & World
order: 7
---

Fletch separates **geometric queries & character movement** (`CollisionWorld2D` / `CollisionWorld3D`) from **rigid-body dynamics** (`PhysicsWorld2D` / `PhysicsWorld3D`), while providing clean integration helpers when you need both together. All physics packages declare `caps: []`, zero FFI, and zero heap allocations in steady-state hot loops.

## Choosing Between `CollisionWorld` and `PhysicsWorld`

- Use **`CollisionWorld2D` / `CollisionWorld3D`** for raycasts, hull sweeps, overlap queries, `CONTENTS_*` / `MASK_*` filtering, `SurfacePropTable` material properties, trigger sensors, and kinematic character controllers (`CharacterState2D` / `CharacterState3D`).
- Use **`PhysicsWorld2D` / `PhysicsWorld3D`** for dynamic rigid bodies, gravity, stacking, joints, bullet CCD, sleep islands, ragdolls, cloth, and rollback snapshots.
- Call **`pw.step_with_collision(mut cw, dt, ...)`** to simulate dynamic bodies against static/kinematic world geometry, sensors, and character movers together.

## 2D Collision & Rigid-Body Physics (`fletch_physics2d`)

[`fletch_physics2d`](/fletch/api/fletch_physics2d/) depends only on `fletch_core` and `math` — ideal for headless servers, rollback fighters, and 2D platformers.

- **Six shapes:** `Circle`, oriented `Box`, oriented `Capsule`, rounded `ConvexPoly2D` (up to 8 vertices), anti-ghost `Chain2D` (open/closed, one-sided/two-sided), and `TileGrid2D` (`bake_chains()` emits merged anti-ghost chains with per-tile `SurfacePropId`).
- **Broadphase:** 3-tree `DynamicBvh2D` (static, kinematic, and dynamic trees) plus 4-wide SIMD `QuadBvh2D` per-segment `Chain2D` acceleration.
- **3-DOF rigid bodies:** 2-point clipped manifolds with `ContactManifoldCache2D` warm-starting, 8-wide SIMD 12-color Soft-Step TGS solving, union-find sleep islands, 9 articulated joints with breakables, bilateral bullet CCD, and `ContactEventKind.{Begin, End, Hit}`.
- **Character mover:** zero-alloc plane-solving [`CharacterState2D`](/fletch/api/fletch_physics2d/#characterstate2d) with slope handling, ground snap, crouch clearance, corner slide, and moving-platform carry.
- **Deterministic rollback:** `PhysicsSnapshot2D` captures and restores the full world with zero steady-state allocations (`"FPS2"` validated wire format).

```blood
let cw = fletch_physics2d.CollisionWorld2D.new(512u64)
let pw = fletch_physics2d.PhysicsWorld2D.new(math.Vec2.new(0.0f32, 980.0f32))
let _ = cw.spawn_tilemap(
    move tilemap,
    math.Vec2.ZERO,
    fletch_core.CollisionFilter.world_solid(),
    fletch_core.SurfacePropId.DEFAULT,
)

// Fixed-timestep update:
let stats = pw.step_with_collision(mut cw, 1.0f32 / 60.0f32)
```

For immediate-mode queries, provide `layer fletch_physics2d.Collision2D.World(max_colliders)`. For debug overlays, call `fletch.debug_draw_collision2d` or `fletch.debug_draw_physics2d`.

## 3D Collision & Traces (`fletch_physics3d`)

[`CollisionWorld3D`](/fletch/api/fletch_physics3d/#collisionworld3d) pairs Source-style trace ergonomics (`SurfacePropTable`, `CONTENTS_*` / `MASK_*`, `CollisionFilter`) with SIMD BVH and exact sweep math:

- **Seven shapes:** `Sphere`, oriented `Box`, `Capsule`, `ConvexHull3D` (up to 64 vertices / 128 faces), `TriMesh` (compact `4 B/tri` directed half-edge ghost-edge elimination), `Heightfield`, and `Compound`.
- **Acceleration:** dual-tree 4-wide SIMD `QuadBvh3D` and `DynamicBvh3D` (call `sync_broadphase()` after inserting or moving colliders).
- **Exact sweeps:** zero-alloc `f64` GJK-Raycast `trace_hull` and 8-wide SIMD hull support/SAT checks.
- **Character mover:** `CharacterState3D.step_in_world` supports stair step-up, slope limits, buoyancy/drag, `SURF_SLIPPERY`, and `SURF_CLIMBABLE`.

## 3D Rigid Bodies, CCD & Parallel Islands

[`PhysicsWorld3D`](/fletch/api/fletch_physics3d/#physicsworld3d) supports all 16 shape pairs, `ContactManifoldCache3D` warm-starting, AoSoA 8-wide SIMD TGS solving, articulated joints (`Fixed`, `Slider`, `Hinge`, `SwingTwist`, `Generic6Dof` with implicit PD servos and break events), opt-in bullet CCD, and `"FPS3"` `PhysicsSnapshot3D` rollback snapshots.

```blood
let bdef = fletch_physics3d.Body3DDef.sphere(pos, 0.30f32, 5.2f32).with_bullet(true)
let bid = pw.spawn(bdef)
let _ = cw.spawn_from_body3d(pw, bid, fletch_core.CollisionFilter.world_solid(), fletch_core.SurfacePropId.DEFAULT)
let _ = pw.step_with_collision(mut cw, 1.0f32 / 60.0f32, 8u32)
```

To keep `fletch_physics3d` strictly `caps: []` and Wasm32-clean, multi-threaded island solving uses a **3-phase split API**. Callers owning `std.tasks.Tasks` can dispatch `island_jobs` across worker threads; pure consumers execute inline:

```blood
let step = pw.begin_island_step(1.0f32 / 60.0f32, 8u32)
if !step.early_exit {
    for i in 0..step.job_count {
        pw.island_jobs[i].solve()
    }
}
let stats = pw.finish_island_step(step)
```

## Ragdolls & XPBD Cloth

- **[`Ragdoll3D`](/fletch/api/fletch_physics3d/#ragdoll3d):** pairs `PhysicsWorld3D` with `fletch_3d.Skeleton` (`spawn_from_defs` and 10-limb/9-joint `spawn_humanoid_preset`), supporting kinematic pose tracking, dynamic promotion, clean sleep settling, and zero-alloc `sync_to_pose_into`.
- **[`Cloth3D`](/fletch/api/fletch_physics3d/#cloth3d):** zero-alloc XPBD cloth and rope with 8-wide SIMD graph-colored distance/shear constraints, dihedral bending, wind, sphere/heightfield/world collision, and double-sided `build_mesh_into`.

See [Testing, Proofs & Benchmarks](/fletch/docs/verification/) for verified head-to-head results against Box2D `v3.2.0` and Jolt Physics `v5.7.0`.
