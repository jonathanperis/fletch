---
title: Simulation & Physics
description: Fixed-step loops, scene graphs, embedded Source-inspired CollisionWorld2D/3D, 2D/3D rigid-body physics with joints, Ragdoll3D, XPBD Cloth3D, skeletal animation, IK, particles, and trails.
section: Core Engine
order: 4
---

Every simulation subsystem in `pkg/fletch` is zero-allocation in its steady-state hot loop and deterministically reproducible across native and Wasm32 targets.

## Fixed-Step Loop & Scene Graph (`scene.blood`)

- **`FixedStepLoop`:** Clamps frame `dt`, prevents spiral-of-death accumulation, exposes interpolation `alpha`, and clears `NaN` accumulators.
- **`TransformGraph3D`:** Generational `NodeId` hierarchy with intrusive child lists, bounded cycle rejection, `despawn_subtree`, dirty-subtree pruning, and `update_world_transforms` (`27/0` loop-proved, **`47.1 ns`/node** on 4,096 nodes).

## 2D Physics & Broadphase (`physics2d.blood`, `spatial.blood`)

- **Fixed-capacity `PhysicsWorld2D`:** Generational `Body2DId`, 64-byte `Body2D`, `Circle`/`Box` narrowphase (SAT + interior closest-point), `Dynamic`/`Static`/`Kinematic`, sensors, layer/mask filtering, sequential impulse solver with restitution & Coulomb friction, exact `f64` Minkowski `circle_cast`, and `raycast`.
- **Joints:** Generational `Joint2DId` supporting `Distance` and backward-Euler `Spring` joints (`physics2d_solve_joints` `17/0` proved).
- **`SpatialGrid2D`:** Flat counting-sort CSR broadphase (`rebuild` `58/0`, `query_pairs` `36/0`, `query_active_pairs` `40/0`, `query_aabb` `25/0`, `query_radius` `25/0`). Yields **`9.26×` speedup** on 512 dynamic bodies with **bit-for-bit `3,529/3,529` contact parity** vs `O(N²)`.

## Embedded 2D Collision & Unified Physics (`collision2d.blood`)

Sharing `collision_common.blood` (`SurfacePropTable`, `CONTENTS_*`/`MASK_*`, `CollisionFilter`), `CollisionWorld2D` brings Box2D v3, Rapier, and `bump.lua` ergonomics into one zero-alloc 2D world:

- **6 Unified Shapes:** `Circle`, rotated `Box` (OBB), rotated `Capsule`, rounded `ConvexPoly2D` (`<=8` verts via `f64` Andrew's monotone chain), anti-ghost `Chain2D` (open/closed, one-sided/two-sided), and `TileGrid2D` (`TileMap2D` with anti-internal-edge suppression and per-tile `SurfacePropId`).
- **Broadphase & Queries:** Split preorder static BVH + dynamic SAP (`collision2d_bvh_ray_candidates` `16/0`, `collision2d_bvh_aabb_candidates` `16/0`, `collision2d_sap_pair_candidates` `9/0` proved), `trace_ray`/`trace_ray_all_into`, exact continuous conservative-advancement `trace_hull`/`trace_hull_with_up` (zero tunneling at any speed + analytical Circle cast + one-way platforms), `point_contents`, exposed-edge `point_project`, `overlap_aabb_into`, `overlap_shape_into`, and decoupled Begin/End sensors.
- **`bump`-Style Mover & Effect Layer:** `move_and_slide`/`move_and_slide_into` (`Slide`, `Touch`, multi-hit `Cross`, `Bounce`), one-way platforms (`CFLAG_ONE_WAY`), `service Collision2D` + `layer fletch.Collision2D.World(max_colliders)`.
- **`PhysicsWorld2D` Unification:** `spawn_from_body2d`, `sync_from_physics2d` (with dead-body reaping), `sync_to_physics2d`, `surface_table()`, `is_tilegrid_valid`, `shape()`, and zero-alloc `PhysicsWorld2D.step_with_collision` solve body-body and body-vs-world static/kinematic/unowned-dynamic contacts together with `SurfacePropTable` combined friction/restitution, `CFLAG_ONE_WAY`, and sensor events (keeping `Body2D` at 64 bytes).
- **Measured:** 256 static (incl. `Chain2D`/`TileGrid2D`) + 32 dynamic colliders, 2,000 distinct multi-angle rays hitting `TileGrid2D` **`1.201 ms` BVH vs `33.653 ms` brute (`28.02×` speedup, `902/902` exact parity)**; `hull500=0.615 ms (482/500)`; `move_and_slide` **`1.42 µs`/step** (`0.711 ms`/500).

## Embedded 3D Collision & Traces (`collision_common.blood`, `collision3d.blood`)

Inspired by Valve's Source Engine (`IEngineTrace` / `SurfaceProp` / `CONTENTS_*`) alongside Box2D v3, Rapier, and Jolt ergonomics, Fletch provides a standalone zero-dynamics collision world that also exposes immediate-mode typed effects:

- **Surface Properties & Filtering (`collision_common.blood`):** `SurfacePropId` (12 presets `DEFAULT..RUBBER`), `SURF_*` flags, `SurfacePropTable` (`surface_combine_friction`/`surface_combine_restitution`), Source `CONTENTS_*` (`EMPTY..ONE_WAY`) and `MASK_*` (`ALL`, `SOLID`, `PLAYERSOLID`, `NPCSOLID`, `SHOT`, `OPAQUE`, `WATER`), `CGROUP_*`, `CollisionFilter` (`can_detect`, `can_solve`, `matches_query`, presets + `with_sub_group`), and `OverlapEventKind`/`ContactEventKind`.
- **`CollisionWorld3D` (`collision3d.blood`):** Opaque generational IDs (`Collider3DId`, `TriMesh3DId`, `Heightfield3DId`, `Compound3DId`), 7 shapes (`Sphere`, `Box`, `Capsule`, `ConvexHull`, `TriMesh`, `Heightfield`, `Compound`), directed half-edge ghost-edge elimination (`TriMeshNeighbors3D`, `GhostVerdict`, single-sided heightfield seam filtering), split preorder static BVH + paired-child dynamic BVH (`DynamicBvh3D`, `collision3d_dyn_bvh_aabb_candidates` `13/0`, `collision3d_bvh_ray_candidates` `16/0`, `collision3d_bvh_aabb_candidates` `16/0`, `collision3d_sap_pair_candidates` `9/0` proved), and decoupled Begin/End sensor event tracking across Static/Kinematic/Dynamic colliders.
- **Traces & Mover Queries:** `trace_ray`, `trace_ray_all_into`, exact zero-alloc `f64` Gino van den Bergen GJK-Raycast `trace_hull` + Minkowski near-to-far slab BVH, `point_contents`, `point_project`, `overlap_aabb_into`, `overlap_shape_into`, `collide_pair`, `collide_mover_into`, `solve_mover_planes`, `move_and_slide_capsule` (5-plane crease/pinch + tread-verified stair step-up), and shape-accurate `debug_draw`.
- **Effect Layer (`service Collision3D`):** `layer fletch.Collision3D.World(max_colliders)` backs immediate-mode calls (`trace_ray_3d`, `trace_hull_3d`, `point_contents_3d`, `point_project_3d`, `move_and_slide_3d`, `get_surface_prop_3d`) plus `trace_ray_all_into`/`overlap_*_into` and resource registries with zero ambient globals.
- **Measured:** 256 rotated static + 32 dynamic colliders, 2,000 distinct multi-angle rays **`1.971 ms` BVH vs `21.879 ms` brute (`11.10×` speedup, `655/655` parity)**; `hull500=3.043 ms (372/500)` (**`58.08×` faster** than initial marched sweeps); `move_and_slide_capsule` **`7.60 µs`/step** (`1.519 ms`/200).

## Unified Source-Engine World Synergy (`world_synergy.blood`)

- **`PhysicsWorld3D.step_with_collision`:** Solves body-body contacts (SAP + brute fallback + mirrored `CollisionFilter`), joints, and body-vs-world contacts (static BVH + unowned `dyn_entries` across all 7 shapes with `SurfacePropTable` combined friction/restitution and multi-point manifolds), exposes `world_contact_count()` / `world_contact_at(idx)` (plus `body_id()`), then dispatches post-solve Begin/End sensor events (`world3d_count_body_contacts` `15/0` proved). Mirrors via `spawn_from_body3d`, `spawn_from_body3d_with_hull`, `sync_from_physics3d` (with zombie reaping), `sync_to_physics3d`, and `sync_to_physics3d_with_dt`.
- **Scene, Mover & Subsystems:** `sync_from_graph3d`/`sync_to_graph3d`, `spawn_mesh_collider`, `CharacterState3D.step_in_world` (water buoyancy/drag, `SURF_SLIPPERY` inertia, `SURF_CLIMBABLE`, stair-lip slide), `spawn_decal_from_trace3d` (`SURF_NO_DECALS` guard), `ParticleEmitter3D/2D.update_in_world` (surface-prop bounce/friction), `Cloth3D.{aabb, project_world_contacts, step_in_world}`, `Ragdoll3D.{bind_to_collision_world, apply_trace_impulse}`, `NavMesh3D.from_collision_terrain`, and `CollisionWorld2D.spawn_tilemap`.
- **Measured (`v0.1.0-beta.10`):** 64 staggered mixed dynamic bodies + 4 joints + `CharacterState3D.step_in_world` + `ParticleEmitter3D.update_in_world` + `Cloth3D.step_in_world` + `spawn_decal_from_trace3d` against floor/wood & ice pillars/ramp/ridged heightfield/live trigger crossings in **`97.837 ms`/100 frames (`0.978 ms`/frame, `body_c=10,474`, `world_c=5,859`, `sensor_ev=14`, zero alloc)**; `TriMesh` sliding retains `100.00%` velocity across 20 coplanar triangles. M90 adds 3D AoSoA 8-wide SIMD TGS Softness (`1_pile_512_mixed` `1.318 ms/step`, `2_sleep_512` `512/512` asleep at `63.5 ns/step`), `Ragdoll3D` `80/80` settling (`0.623 ms/step`), SIMD dihedral-bend `Cloth3D` (`0.352 ms/frame`), and `"FPS3"` `PhysicsSnapshot3D` (`0.050 ms/roundtrip`). **M91 adds 3-DOF 2D Collision & Physics King:** 3-tree `DynamicBvh2D` + 4-wide SIMD `QuadBvh2D` `Chain2D` (`9.88×` vs linear), 8-wide SIMD 12-color TGS (`512` active boxes **`0.239 ms/step`**, **`6.23×`** vs brute), union-find sleep (`1,024/1,024` asleep at **`121.48 ns/step`**), anti-ghost `Chain2D`/`TileGrid2D.bake_chains()`, 9 joints + breakables, bilateral bullet CCD, plane-solving `CharacterState2D` (**`0.859 µs/step`**), and strict `"FPS2"` `PhysicsSnapshot2D` (**`20.21 µs/roundtrip`**, `15,621 B` wire).

## 3D Rigid-Body Physics (`physics3d.blood`)

- **Shapes & Narrowphase (`physics3d.blood`, `gjk3d.blood`):** `Sphere`, oriented `Box` (OBB), Y-axis `Capsule`, and `ConvexHull` (`ConvexHull3D`, up to 64 verts / 128 faces: `from_points`, `from_mesh`, `box_hull`, `wedge`, `prism`, `regular_octahedron`, `recenter`). Covers all 16 shape pairs with exact `f64` Sphere–Sphere, Sphere–OBB, 15-axis OBB–OBB SAT, analytical Capsule–Sphere & 2-contact parallel Capsule–Capsule, zero-alloc `f64` **GJK + EPA** plus portable 8-wide `std.simd` SoA hull support/SAT (`wide_support_x8` `13/0` **`5.82×` faster**, `gjk_collide_hulls_sat` **`20.41×` faster**, `sphere_clears_hull_x8`, `gauss_map_edges_build_minkowski`), permutation-stable 4-point max-area contact manifold clustering (`cluster_manifold_points_4`), and direct heightfield terrain contacts.
- **Hull Pool, Broadphase & Solvers:** Generational `ConvexHullId` pool (`register_convex_hull(move hull)` persists across `clear()`, alive-body `unregister_convex_hull` guard). Cached local bounds keep sweep-and-prune (`physics3d_sap_pairs` `43/0`) hull-slice-free (`1.93×` speedup on 256 mixed bodies, `55,648/55,648` parity). Ships both classic Erin Catto sequential impulse (`physics3d_solve_contacts` `72/0`) and opt-in union-find sleep islands + static-last graph-colored wide SIMD TGS `Softness` solver (`physics3d_recycle_contacts_x8` `43/0`, `physics3d_solve_contacts_wide_tgs` `51/0`, post-normal sequential `t1`/`t2` friction, bias-free relax pass, `1.31–1.35×` faster sleeping on `128`/`256`/`512`-box resting grids).
- **Bullet CCD & Transitions:** Opt-in `Body3DDef.with_bullet` / `set_body_bullet` relative-motion continuous collision detection across `step`, `step_on_terrain`, and `step_with_collision` (`100/100` thin-wall stops at `240 m/s`), `raycast`, `sphere_cast`, `query_aabb`, `set_body_kind`, and `debug_draw`.

## Articulated Ragdolls (`ragdoll.blood`)

Composes `PhysicsWorld3D`, `Skeleton`, and `SkeletonPose` without duplicating physics state:

- `spawn_from_defs` (supports `.Sphere`, `.Box`, `.Capsule`, and `.ConvexHull` limbs) and symmetric 10-limb/9-joint `spawn_humanoid_preset` + `humanoid_skeleton`.
- Velocity-tracking `set_kinematic_pose` (zero double-integration across `w.step()`).
- Dynamic promotion (`activate_dynamic`) and kinematic recovery (`deactivate_kinematic`) with cached pose momentum transfer.
- Strictly zero-alloc `sync_to_pose_into` supporting arbitrary non-topological parent ordering and bone-local offsets.
- Measured: **8×10-limb humanoids (`80` limbs, `72` joints) in `0.508 ms`/step**.

## XPBD 3D Cloth & Rope (`cloth.blood`)

Zero-alloc Extended Position-Based Dynamics soft bodies with proved kernels (`cloth_xpbd_predict` `10/0`, `cloth_xpbd_solve_constraints` `5/0`, `cloth_solve_one_constraint` `6/0`):

- **`Cloth3D.grid`:** Stretch, diagonal shear, and 2-hop bend constraints with collinear basis rejection.
- **`Cloth3D.rope`:** 1D chain with stretch and 2-hop bend constraints.
- **Forces & Colliders:** Exponential substep-invariant damping, aerodynamic triangle wind + wrapped turbulence, dimensionless Coulomb friction (`friction * pen / vt_len`), all 4 `ClothCollider3D` primitives (`Sphere`, `Capsule`, `Plane`, `Aabb`), and `step_with_terrain` heightfield drape.
- **Mesh Output:** Zero-alloc `build_mesh_into` with smooth vertex normals and optional double-sided winding.
- Measured: **16×16 patch (`256` particles, `1,378` constraints + wind + sphere + double-sided mesh) in `0.479 ms`/frame**.

## Animation, IK, Sprites, Particles & Trails

- **Skeletal Animation (`anim.blood`):** TRS/slerp sampling, `skin_mesh_into` (`30/0` proved, mirrored-bone cofactor normals), `blend_morph_targets_into` (`12/0` proved), `SkeletonPose`, `blend_skeleton_poses_into` (`17/0` proved, masked shortest-path slerp), `apply_masked_layer_into`, and `AnimBlender3D` crossfade state machine.
- **Inverse Kinematics (`ik.blood`):** Exact `f64` Law-of-Cosines `solve_two_bone_ik_3d`/`2d`, pole-stabilized zero-alloc `solve_fabrik_3d` (`67/0` proved, **`243 ns`/solve**), and antiparallel-safe `solve_aim_ik_3d`.
- **2D Sprites (`sprite_anim.blood`):** `SpriteSheet`, `SpriteClip` (`Once`/`Loop`/`PingPong`), `SpriteAnimator`, `SpriteStateMachine`, and `step_sprite_animators` (`5/0` proved, **`7.9 ns`/animator**).
- **Particles & Trails (`particles.blood`, `trails.blood`):** Fixed-capacity swap-remove `ParticleEmitter2D`/`3D` (`update` `9/0` proved) and ring-buffered `Trail2D` (`66/0`) + camera-facing `RibbonTrail3D` (`50/0`).
