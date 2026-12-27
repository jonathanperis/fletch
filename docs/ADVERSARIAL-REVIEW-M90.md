# Adversarial Review #25 — M90 (3D Collision, Physics, CharacterVirtual, Cloth3D, Snapshot3D & Parallel Islands)

Scope: `feat/m90-competitive-audit-and-3d-physics-king` (`35e8199c..a7927bb8`, covering M90A `9cbc925e`, M90B-1 `25d341ad`, and M90B-2 `a7927bb8`).

Summary: **51 findings** across 4 audit axes (**8 P0**, **23 P1**, **15 P2**, **5 P3**).
- Batch A remediates **Axis 1** (13 findings), **Axis 3** (13 findings + Cloth3D `--release` perf), and the overlapping Axis 4 CharacterVirtual/Snapshot/Cloth overflow fixes.
- Batch B remediates **Axis 2** (18 findings) and remaining **Axis 4** proof/test items.

---

## Axis 1 — Broadphase, Narrowphase & 3D Queries (13 findings: 3 P0, 6 P1, 3 P2, 1 P3)

- [x] **A1-01 [P0]** `pkg/fletch/collision3d.blood:3284-3316` — `CollisionWorld3D.collide_pair` omits `.Cylinder` and `.TaperedCapsule` in both `match sa.shape` and `match sb.shape`, returning silent `GjkContact3D.MISS` and dropping sensor events.
- [x] **A1-02 [P0]** `pkg/fletch/collision3d.blood:4281-4455` — `sweep_subshape_vs_slot` passes `start`/`lp` instead of AABB center `c0`/`lc0` into Minkowski-expanded slab pruners (`Compound`, `TriMesh`, `Heightfield`), letting asymmetric `TaperedCapsule` / off-center `ConvexHull` sweeps tunnel.
- [x] **A1-03 [P0]** `pkg/fletch/physics3d.blood:5531, 5608-5618` — Dual-tree `QuadBvh3D` broadphase skips `(Kinematic, sleeping Dynamic)` pairs (`if !a_dyn { continue }`), letting moving kinematic bodies phase through sleeping dynamic bodies.
- [x] **A1-04 [P1]** `pkg/fletch/physics3d_tgs.blood:807-895` — `hull_clip_faces_into` clips 1 triangle vs 1 triangle on triangulated hulls, hardcodes `hull_a` as reference, and accepts `signed <= 0.01f32`.
- [x] **A1-05 [P1]** `pkg/fletch/quad_bvh3d.blood:81-152, 200-264, 322-325, 415-418` — NaN AABB poisons sibling lanes in `quad_range_bounds`; unbounded spatial-midpoint depth can overflow the 128-entry query stack; `(a + b) * 0.5` overflows extreme finite bounds.
- [ ] **A1-06 [P1]** `pkg/fletch/physics3d.blood:4248-4260, 4330-4366, 5487-5496, 5653-5780` — `Compound3D` PAT inertia omits `part.local_rot` and drops off-center `ConvexHull` offsets; bullet CCD collapses `.Compound` to a point; `unregister_convex_hull` does not guard `w.compounds`; `register_compound` skips `local_rot` validation/normalization. *(Deferred to Batch B.)*
- [x] **A1-07 [P1]** `pkg/fletch/collision3d.blood:1050-1289` — `TriMeshNeighbors3D` sets flat-vertex bits on open boundary corners (snapping lateral hits to `+face_normal`), has dead `.Drop` branch on near-tangent flat seams (`dot < -0.05` flips to `-n0`), and misclassifies `(179°, 180°)` concave dihedrals as convex (`else if conv_sin > NEIGHBOR_TOLERANCE`).
- [x] **A1-08 [P1]** `pkg/fletch/physics3d.blood:6748-6752` — `emit_cylinder_box_cap_contacts` inflates penetration of raised/separated rim points (`proj_d >= -0.02`) up to `c.penetration`.
- [x] **A1-09 [P1]** `pkg/fletch/collision3d.blood:6123-6144` — `move_and_slide_capsule_ex` teleports airborne/gently rising capsules downward and clamps `stick_to_floor_dist` to `[0.06, 2.0]`, preventing `0.0` opt-out.
- [x] **A1-10 [P2]** `pkg/fletch/gjk3d.blood:17-31, 121-178, 2402-2685` — `wide_support_x8` returns `0u64` instead of sentinel `n` when `!found`; Gauss-map edge-edge SAT is not wired into `gjk_collide_*_sat*` (face-axis fast reject + GJK/EPA).
- [x] **A1-11 [P2]** `pkg/fletch/collision3d.blood:6764-7065`, `pkg/fletch/gjk3d.blood:2046-2124` — `distance_shape` on `.Heightfield` lacks underground `sample_height` test and clamps `pad` to `cs * 8.0`; `gjk_distance_desc` aliases non-finite inputs as overlap; `gjk_dist_reduce` treats degenerate collinear 4-simplex as inside; missing `collider.id` tie-breaking.
- [x] **A1-12 [P2]** `pkg/fletch/gjk3d.blood:2209, 2282`, `pkg/fletch/collision3d.blood:4872-4886` — `ray_cylinder_3d` / `ray_tapered_capsule_3d` fire `+Z` ray on zero `dir`; `point_project_subshape` on engulfing `TaperedCapsule` projects onto the buried inner sphere.
- [x] **A1-13 [P3]** `pkg/fletch/collision3d.blood:3944, 6404, 7073-7097` — 1-ULP `f32` `cur_max` pruning on `insert_ray_hit3d`/`insert_hull_hit3d` tie-breaks; `service Collision3D` lacks M90 query wrappers.

---

## Axis 2 — AoSoA 8-Wide SIMD TGS, Joints, Sleep Islands, Ragdoll3D & Parallel Islands (18 findings: 2 P0, 9 P1, 5 P2, 2 P3)

- [ ] **A2-01 [P0]** `pkg/fletch/physics3d.blood:7473-7584` — Contact recycling recycles `pc == 0` pairs (slow tunneling) and overwrites reference pose on recycled frames (unbounded drift + wrong midpoint/lever shift).
- [ ] **A2-02 [P0]** `pkg/fletch/physics3d_parallel.blood:755, 809, 839` — `step_islands`/`step_parallel` calls `manifold_cache.lookup_point` before `advance_stamp()`, giving 0% warm-start hit rate.
- [ ] **A2-03 [P1]** `pkg/fletch/physics3d_parallel.blood:489, 813-856` — `step_islands`/`step_parallel` freezes `.Kinematic` bodies when `job_n >= 2` and diverges on free-falling dynamic integration.
- [ ] **A2-04 [P1]** `pkg/fletch/physics3d.blood:8117, 8141`, `pkg/fletch/physics3d_parallel.blood:527, 551` — Post-integrate TGS relaxation passes `use_rest = false`, destroying restitution whenever any dynamic joint exists.
- [ ] **A2-05 [P1]** `pkg/fletch/physics3d.blood:3327-3548`, `pkg/fletch/fletch_tests.blood:16291-16305` — PD servos diverge for `servo_damping >= 1.0`, `SwingTwist` skips angle wrap, and M90B-1 Slider servo test omits `max_motor_torque`.
- [ ] **A2-06 [P1]** `pkg/fletch/physics3d.blood:3044-3082, 3393, 3495, 3692` — `apply_joint_angular_damping` runs `iters + 3` times/step (11x–15x over-damping, iteration-count dependent).
- [ ] **A2-07 [P1]** `pkg/fletch/physics3d.blood:5164-5184, 4946-4953, 3608-3611` — `add_d6_joint` constructs swapped/negated Y/Z frame axes (`ax0=+X, ax1=-Z, ax2=+Y`).
- [ ] **A2-08 [P1]** `pkg/fletch/physics3d.blood:7365-7371` — `speculative_obb_obb_into` uses `(ca + cb) * 0.5` as contact point, inflating lever arms and inducing phantom midair torque on large floors/walls.
- [ ] **A2-09 [P1]** `pkg/fletch/physics3d_parallel.blood:553-561, 646, 780-782, 857-859` — `prepare_island_jobs` drops joints attached to sleeping bodies struck awake on the same frame; `commit_island_jobs` breaks joints after post-integrate relaxation.
- [ ] **A2-10 [P1]** `pkg/fletch/physics3d.blood:3088-3097, 3856-4065, 4185, 8279` — Default non-TGS solver (`use_tgs_solver == false`) drops `joint_ext_states` every iteration, skips `check_and_break_joints`, and ignores `lock_lin_axes`/`lock_ang_axes`.
- [ ] **A2-11 [P1]** `pkg/fletch/physics3d.blood:4771-4853, 5356-5357` — Sleep islands wipe `sleep_timer` for all 503 quiet bodies in a mixed island containing 1 rolling sphere; zero rolling resistance on spheres; slow kinematic bodies (`<= 0.05 m/s`) allow `world_all_asleep = true`; 1-frame half-sleeping jointed island.
- [ ] **A2-12 [P2]** `pkg/fletch/physics3d_parallel.blood:626-659, 730-731` — `prepare_island_jobs` allocates `O(J * B)` heap memory (`Vec<Vec<u32>>`) per step.
- [ ] **A2-13 [P2]** `pkg/fletch/physics3d.blood:2970-2981` — Joint `softness_hz`/`softness_zeta` omits `- gamma * j_acc`, leaving rigid fixed point across iterations.
- [ ] **A2-14 [P2]** `pkg/fletch/physics3d.blood:2948-2968, 7660-7936` — `lock_lin_axes` uses unmasked scalar `inv_mass` inside TGS contacts and joint `k_point_col_locked`.
- [ ] **A2-15 [P2]** `pkg/fletch/physics3d_tgs.blood:223-270` — `ContactManifoldCache3D` uses distance-only matching (`14.1 cm`, no normal dot guard or slot consumption) and 4-probe same-frame eviction.
- [ ] **A2-16 [P2]** `pkg/fletch/physics3d.blood:3633-3699` — Reaction force/torque sums scalar impulse magnitudes across iterations; `Generic6Dof` limits clamp per-iteration `dj` instead of total accumulated impulse.
- [ ] **A2-17 [P3]** `pkg/fletch/ragdoll.blood:293-325` — Hip `SwingTwist` flexion vs abduction limits are swapped (`y=1.10, z=0.65`); small-scale ragdolls (`0.2`) sag under 10 Hz softness.
- [ ] **A2-18 [P3]** `pkg/fletch/physics3d_tgs.blood:678-687, 772-780` — Asymmetric `inv_mb > 0.0` write-back guard in `physics3d_solve_aosoa_block_x8`.

---

## Axis 3 — CharacterVirtual, SIMD Cloth3D, PhysicsSnapshot3D & World Synergy (13 findings: 3 P0, 5 P1, 4 P2, 1 P3)

- [x] **A3-01 [P0]** `pkg/fletch/cloth.blood:543-563, 761-770` — Dihedral bending `rest_angle` initialized to `0.0` instead of `PI` (actively folds flat cloth 180° in half!) and `lambdas[qi]` omits `* sqrt(sin_sq)`.
- [x] **A3-02 [P0]** `pkg/fletch/physics3d_snapshot.blood:253, 737, 741` — `active_contacts` unchecked in `from_bytes`/`restore_snapshot` (OOB trap on `w.contacts()`); `contacts_buf` omitted from capture/restore.
- [x] **A3-03 [P0]** `pkg/fletch/physics3d_snapshot.blood:256-267, 790-795, 864-917` — `free_list`, `joint_free`, and `broken_joints` lack bounds, uniqueness, liveness, and capacity checks (live-body overwrite & heap alloc).
- [x] **A3-04 [P1]** `pkg/fletch/world_synergy.blood:2184-2204, 2355-2372` — Moving-platform jump double-displaces on jump frame (`carry` + `platform_vel * dt`) and wipes horizontal velocity on the next airborne tick.
- [x] **A3-05 [P1]** `pkg/fletch/collision3d.blood:6124-6144`, `pkg/fletch/world_synergy.blood:2217-2220` — `move_and_slide_capsule_ex` ignores `stick_to_floor_dist == 0`, snaps airborne capsules downward by `6 cm`, and does not strip sensors via `qf.with_sensors(false)`.
- [x] **A3-06 [P1]** `pkg/fletch/cloth.blood:594-608, 1369-1376` — `CLOTH_OVERFLOW_COLOR` (color 15) contains conflicting vertices yet runs in 8-wide SIMD.
- [x] **A3-07 [P1]** `pkg/fletch/cloth.blood:392-417` — `cloth_xpbd_solve_color_x8` unconditionally stores `NaN`/`Inf` into `c_lam` (`0.0 * NaN = NaN` and `d2`/`alpha_t` overflow).
- [x] **A3-08 [P1]** `pkg/fletch/world_synergy.blood:2823-2929`, `pkg/fletch/cloth.blood:876-880` — `Cloth3D.step_in_physics_world` skips colliders during substeps, never damps static/kinematic/complex velocity, omits TriMesh orientation & `speed_margin`, and leaks `body_pins` after `unpin`.
- [x] **A3-09 [P1]** `pkg/fletch/physics3d_snapshot.blood:91-92, 230-293, 745-795` — `manifold_cache` lacks `mc_cap` check & `next_pow2_u64` sizing; `restore_snapshot` checks `>` instead of `!=` on auxiliary arrays, skips hull/compound validity checks, and `from_bytes` accepts invalid physical values.
- [x] **A3-10 [P2]** `pkg/fletch/world_synergy.blood:2295-2312` — `try_resize_capsule` leaves zero bottom clearance (floor grazing/slop blocks standing up).
- [x] **A3-11 [P2]** `pkg/fletch/world_synergy.blood:2375-2436` — `sync_inner_body` leaves stale capsule height after crouch and wakes the world every frame via `set_rotation`; dynamic push caps standing weight at `max_push_strength` (`5 kg` default), overflows `m_char * m_body`, and records pushes before stair step-up.
- [x] **A3-12 [P2]** `pkg/fletch/cloth.blood:313-456, 514-575, 1344-1388` — 16x16 Cloth3D (4x4) took `0.828 ms/frame` due to per-lane scalar `is_finite` gather/scatter storm, re-reading `px/py/pz`, indirect `inv_mass` gather, and running dihedral bend `iters` times per substep.
- [x] **A3-13 [P2]** `pkg/fletch/physics3d_snapshot.blood:353-387` — `state_checksum` omits `gravity_v`, `force`/`torque`, mass/inertia/locks, `joint_states`/`joint_ext_states`, `manifold_cache`, and `recycle_cache`.

*(Also A3 P3 items: rotating platform linearized radial drift, stair-lip fallback `grounded = true`, `step`/`step_on_terrain` using `effective_height`, and 64/32 cloth collider cap.)*

---

## Axis 4 — Invariants, Proofs, CI, Wasm32 & Super Mango Whimsy Compatibility (7 findings: 3 P1, 3 P2, 1 P3)

- [x] **A4-01 [P1]** `pkg/fletch/character3d.blood:445`, `pkg/fletch/collision3d.blood:6123-6137` — Default `stick_to_floor_dist = 0.28f32` + mandatory airborne `6 cm` snap regresses Super Mango Whimsy updrafts & low ledges (same root fix as A1-09 / A3-05).
- [ ] **A4-02 [P1]** `.github/workflows/ci.yml:95, 268, 424` — CI proves forwarding stub `fletch.solve_single_joint_vel` instead of `fletch.solve_single_joint_vel_ex`.
- [ ] **A4-03 [P1]** `pkg/fletch/fletch_tests.blood:16660-16667` — `PhysicsSnapshot3D.from_bytes` random-byte fuzz test fails header/checksum at byte 0 (`2^-128` coverage); must mutate valid snapshot & recompute FNV-1a (snapshot invariant checks tracked in A3-02/03/09).
- [x] **A4-04 [P2]** `pkg/fletch/character3d.blood:480-496` — Restore `@derive(Copy)` (64B) on `CharacterState3D` by moving transient `platform_vel`, `platform_ang_vel`, `platform_yaw_delta` onto `CharacterWorldStep3D`.
- [ ] **A4-05 [P2]** `.github/workflows/ci.yml` — Add new M90 hot kernels (`solve_single_joint_vel_ex`, `physics3d_integrate_vel`, `physics3d_integrate_pos`, `cloth_xpbd_solve_dihedral_bend`, `hull_clip_faces_into`, `QuadBvh3D.rebuild_from_items`, `ContactManifoldCache3D.lookup_point`/`store_point`) to all 3 OS `--prove` lists.
- [ ] **A4-06 [P2]** `pkg/fletch/fletch_tests.blood:15880-16668` — Add missing `@budget(max_heap_allocs: 0)` and `std.Tape` property tests for M90 hot loops (and hoist `prepare_island_jobs` scratch in A2-12).
- [ ] **A4-07 [P3]** `pkg/fletch/collision3d.blood:818-845` — Document removal of 6 `pub` fields on `TriMeshNeighbors3D` (4 B/tri compaction) in release notes.
