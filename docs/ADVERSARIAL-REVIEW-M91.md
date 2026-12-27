# Adversarial Review #26 — M91 2D Collision & Physics King

Audit target: `feat/m91-2d-collision-physics-king` (`5191fb80`, M91A + M91B).
Scope: 4 independent read-only audit axes covering `pkg/fletch/dyn_bvh2d.blood`, `pkg/fletch/collision2d.blood`, `pkg/fletch/physics2d_tgs.blood`, `pkg/fletch/physics2d.blood`, `pkg/fletch/character2d.blood`, `pkg/fletch/physics2d_snapshot.blood`, `examples/showcase/bench_engine.blood`, `.github/workflows/ci.yml`, and Wasm32/SMW compatibility.

## Severity Totals

| Axis | Files | P0 | P1 | P2 | P3 | Total |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: |
| Axis 1 — Broadphase, `Chain2D`/`TileGrid2D`, Queries | `dyn_bvh2d.blood`, `collision2d.blood` | 5 | 7 | 3 | 2 | 17 |
| Axis 2 — TGS Solver, Manifolds, Sleep & Events | `physics2d_tgs.blood`, `physics2d.blood` | 5 | 10 | 9 | 2 | 26 |
| Axis 3 — Joints, CCD, Events, Character & Snapshot | `physics2d.blood`, `character2d.blood`, `physics2d_snapshot.blood` | 9 | 14 | 5 | 0 | 28 |
| Axis 4 — Invariants, Zero-Alloc, CI Proofs & Compat | Cross-file + `ci.yml` + `bench_engine.blood` | 3 | 4 | 4 | 1 | 12 |
| **Total** | **6 core modules + bench + CI** | **22** | **35** | **21** | **5** | **83** |

*(Several cross-cutting items such as color-11 SIMD overflow, `recycle_cache` dead scratch, `moved_marks` leak, `Prismatic`/`Wheel` Jacobian, `Spring` PGS, and `step_with_collision` parity appeared across two axes; all root causes are resolved below.)*

## Axis 1 — Broadphase, `Chain2D`/`TileGrid2D`, and Queries (`17/17` Resolved / Tracked)

- **A1-01 [P0] Unclipped SAT witness vertex:** Fixed by adding `closest_convex_witness_2d` with 2D Sutherland-Hodgman face-edge interval clipping for overlapping parallel faces, eliminating far-endpoint lever arms on `Chain2D`, `step_with_collision`, and `shape_distance`.
- **A1-02 [P0] Bypassed `Chain2D` anti-ghost Voronoi test for rounded shapes:** Both narrowphase and sweep now evaluate Voronoi endpoint checks against the projected segment witness `seg_pt` rather than the shifted rounded-shape surface point.
- **A1-03 [P0] Two-sided `Chain2D` `side` flip:** `collide_convex_chain_seg` and `sweep_subshape_vs_slot_2d` now select `side` from `shape_centroid_2d` relative to the segment line instead of the contact normal, removing phantom back-side flips at seams and corners.
- **A1-04 [P0] Swapped `convex_distance_points_2d` / `shape_distance` witnesses:** `closest_convex_witness_2d` explicitly computes `pa` on shape A and `pb` on shape B for all convex pairs.
- **A1-05 [P0] `shape_distance` on `TileGrid2D`:** Replaced center-point fallback with an explicit expanding concentric tile-ring distance query using `convex_distance_points_2d` against every solid tile box.
- **A1-06 [P1] Grazing ghost stops on `Chain2D`/`TileGrid2D` sweeps:** Added post-clamp `dot(d64, hit_n) >= -1e-9` ghost rejection on `Chain2D` convex corners and tile neighbor/grazing checks on `TileGrid2D` sweeps.
- **A1-07 [P1] `step_with_collision` over-correction & 256-cap truncation:** Replaced fixed `[f32; 256]` arrays with reusable `cw.world_{jn,jt,rb}_scratch` + `cw.body_wc_count_scratch`, dividing world positional correction by per-body world contact count.
- **A1-08 [P1] `Broadphase2D.query_awake_pairs` duplicates & truncation:** Upgraded `moved_marks` to 3-state (`0=unmarked`, `1=pending`, `2=processed`), compacted unprocessed entries on `max_pairs` overflow, and deduplicated cross-pairs.
- **A1-09 [P1] `move_and_slide_into` `start_solid` push:** Replaced hardcoded `0.25` clamp with scale-independent `max_push`/`eps`/`skin` pushing along `-sd.normal` when overlapping.
- **A1-10 [P1] Axis-aligned ray rejection (`+/-Inf`):** `dbvh2d_ray_slab_hit`, `dyn_bvh2d_query_ray`, `dbvh2d_query_ray_append`, and `quad_bvh2d_query_ray` now reject only `is_nan` and route `!is_finite` into the parallel-ray branch.
- **A1-11 [P1] Unnormalized `turn <= 1e-6` threshold:** Normalized segment turn tests in both `Chain2D` narrowphase and sweep (including 180-degree hairpin handling).
- **A1-12 [P1] `seg_bvh` fixed epsilon & `max_t` rounding:** Scaled `build_chain_seg_bvh` padding by ULP magnitude and inflated `q_max_t` in `trace_ray_slot_2d` with deterministic segment-index tie-breaking.
- **A1-13 [P2] One-sided `Chain2D` in `shape_distance`:** Respected `ch.one_sided` on back-side overlaps.
- **A1-14 [P2] `TileGrid2D.bake_chains` & `register_chain` validation:** Added bounds/`u64` overflow guards on `bake_chains` and consecutive zero-length duplicate-vertex stripping in `register_chain`.
- **A1-15 [P2] `trace_hull` `best_frac == 0.0` early-break:** Removed early break so `trace_hull` tie-breaking matches `trace_hull_all_into[0]`.
- **A1-16 [P3] `DynamicBvh2D` fattening finiteness & shrinking:** Validated finiteness after applying `fat_margin` and shrank oversized fat AABBs when `fat_p > 4 * max(tight_p, 8*m)`.
- **A1-17 [P3] `collide_convex_tilegrid_multi` seam projection:** Projected redirected internal-seam contact points onto the active tile edge.

## Axis 2 — TGS Solver, Manifolds, Sleep & Contact Events (`26/26` Resolved)

- **A2-01 [P0] Sensor-only contacts froze positions:** `active_c == 0 && !has_joints` now still runs `physics2d_integrate_pos` and `pw2d_apply_ccd_pos_correction`.
- **A2-02 [P0] Color 11 overflow bucket ran 8-wide SIMD:** Added explicit `TgsDispatch2D { Simd, Scalar }` parameter on `physics2d_solve_aosoa_block_x8` and dispatched color 11 with `.Scalar`.
- **A2-03 [P0] Relaxation pass on speculative contacts:** Relaxation now skips speculative rows where `sep > 0 && old_jn <= 0`.
- **A2-04 [P0] Capsule-vs-Polygon missing capsule axis:** Both swapped and unswapped branches in `collide_convex_manifold_2d` now test polygon face normals and capsule segment normals.
- **A2-05 [P0] Broadphase vs brute parity:** Unified sleep-skip conditions and queried `kinematic_tree`/`static_tree` for active non-dynamic sensors.
- **A2-06 [P1] `m2d_clip_seg_plane` duplicate/zero `feature_id`:** Assigned `clip_id` from the clipped endpoint (`d0 > 0 ? id0 : id1`) and ORed `0x04u32` so valid contacts never carry `feature_id == 0`.
- **A2-07 [P1] Capsule-vs-Polygon swap radius:** Fixed `b.radius` -> `a.radius` on `swap == true` `surf_pt`.
- **A2-08 [P1] Poly-Poly clipping & hysteresis:** Fixed flip hysteresis to `sep_b > sep_a + 0.02 * abs(sep_a) + 0.001` and added `closest_convex_dist_2d` fallback when clipped output is empty.
- **A2-09 [P1] Speculative softness in Step 4:** Used rigid `(1.0, 0.0)` softness when `sep > 0`.
- **A2-10 [P1] Unwired `recycle_cache` dead memory (with A4-08):** Removed dead `recycle_cache`, `pair_a_scratch`, and `pair_b_scratch` fields from `PhysicsWorld2D` to avoid wasted per-world memory while keeping `physics2d_recycle_contacts_x8` proved as a standalone kernel.
- **A2-11 [P1] Sleep/wake island integrity:** Preserved sleeping `island_id` groups, skipped `.Filter` in island union, added `pw2d_wake_island` and `pw2d_wake_jointed_kinematics`, and woke affected islands on `set_position`, `set_angle`, non-dynamic `add_body`, kinematic `set_angular_velocity`, `remove_body`, and `!enable_sleeping`.
- **A2-12 [P1] Stale `contact_events` / `broken_joints`:** Cleared both event buffers at step entry and flushed `events_dirty` on sleep early-out.
- **A2-13 [P1] `Prismatic` / `Wheel` Jacobian terms:** Added missing rotating-axis angular velocity terms (`r_a_p`, `r_b_p`, `r_a_a`, `r_b_a`).
- **A2-14 [P1] `Spring` joint oscillation:** Replaced closed-form damper re-solve with incremental PGS (`c_fac = (d + k*dt)*dt`).
- **A2-15 [P1] Bilateral bullet CCD (with A3-1B):** Added `ccd_fast_bodies` scan for slow bullets struck by oncoming fast bodies, sensor pass-through hits, deterministic tie-breaking, target velocity shift on `best_pt`, and `pw2d_apply_ccd_pos_correction` after position integration.
- **A2-16 [P2] SIMD/scalar NaN/Inf friction safety:** Sanitized non-finite `old_jn`/`old_jt` and gated friction impulses on finite `max_jt` and `new_jn > 0` in both SIMD and scalar paths.
- **A2-17 [P2] Warm-start scaling & compound key:** Scaled `ws_tol` by `0.001 * scale`, clamped `init_jt` to `[-mu * init_jn, mu * init_jn]`, and mixed `(feature_id >> 24) & 0xFF` into `pkey` using `.wrapping_mul`.
- **A2-18 [P2] Contact event filtering & angular `approach_speed`:** Captured `contact_pre_vn` including `w x r` pre-solve, emitted post-solve only when `is_sensor || separation <= 0 || normal_impulse > 0`, and carried forward live sleeping pairs.
- **A2-19 [P2] Static-last coloring & Pass 2/3 mismatch:** Guarded `inv_mass_a + inv_mass_b <= 0` and scanned colors `10..0` for static contacts.
- **A2-20 [P2] Step 5b deep-overlap double-apply:** Applied split-impulse depenetration once per `(ia, ib)` pair using the deepest point, flushing immediately via `active_deep` guard on pair/skip transitions.
- **A2-21 [P2] `ConvexPoly2D` inertia origin:** Computed inertia about local `(0, 0)` matching `b.pos`.
- **A2-22 [P2] `query_aabb` truncation:** Added linear fallback when candidate count reaches `256`.
- **A2-23 [P2] Joint reaction & breakable routing:** Routed `j_lim` and `j_mot` accurately per `Joint2DKind` in extracted `pw2d_finalize_joints` shared by `step` and `step_with_collision`.
- **A2-24 [P2] `moved_marks` leak & velocity proxy prediction:** Cleared `moved_marks` before `moved_bodies.clear()` and added `pw2d_sync_body_proxy_vel`.
- **A2-25 [P3] Parallel Capsule-vs-Capsule manifold:** Emits 2 symmetric overlap endpoints when cores are parallel and aligned.
- **A2-26 [P3] Miscellaneous state/math guards:** Clamped `Softness2D` `hertz <= 1.0e6`, fixed `moving_kin_count` decrement on `remove_body`, checked stored `ang_vel` in `add_body`, switched `physics2d_integrate_vel` to `1 / (1 + d * dt)` damping, and clamped `ang_vel` to `[-60, 60]`.

## Axis 3 — Joints, CCD, `character2d.blood`, and `physics2d_snapshot.blood` (`28/28` Resolved)

- **Joints (`1A`):** Fixed `.Rope` slack bias and `!use_bias` skip; skipped soft rows on `!use_bias`; `.Distance` skips `rest_length` when free-range limit enabled; locked equal limits (`upper - lower <= 1e-6`) solve bilaterally on `.Distance`/`.Revolute`/`.Prismatic`; `.Motor` checks `enable_motor`, uses 2x2 effective mass + body A reaction torque + `pw2d_wrap_pi_f64`; `.Weld`/`.Prismatic` wrap angular errors; `add_joint` uses rotated world anchors for auto `rest_length < 0` and defaults `.Wheel` axis to `Vec2.Y`.
- **Bullet CCD (`1B`):** Fixed double-integration via `pw2d_apply_ccd_pos_correction` (`ccd_adv_frac` reset to `0.0f32` in both `pw2d_bullet_ccd` and `PhysicsSnapshot2D.restore`), reserved `ccd_adv_frac` before growing, and tracked `ccd_fast_bodies` for oncoming fast targets.
- **Character controller (`character2d.blood`):**
  - `solve_planes_2d`: skips degenerate normals (`len_sq < 1e-12`), treats `push_limit >= 0.0` strictly (`< 0.0` = unlimited), and supports push relaxation (`new_p = clamp(old_p - sep, 0, limit)`).
  - `clip_vector_2d`: skips degenerate normals and zeroes velocity on acute-wedge crease reversals (`dot < -1e-5`).
  - `emit_single_mover_plane_2d` / `push_mover_plane_2d`: fixed inverted `offset` sign (`(-sep)` -> `sep`) and emitted all distinct planes for `Chain2D`, `TileGrid2D`, and `CompoundShape2D`.
  - `CharacterState2D.step`: validated `is_finite` across all config fields; armed `drop_timer` only when grounded on one-way platforms; swept `platform_delta` via `trace_hull_with_up_ex` and inherited positive vertical platform velocity on jump; checked uncrouch via crouched capsule upward sweep (`2*dh + skin`) and shifted down on crouch only when grounded; guarded horizontal corner-correction path; eliminated sweep cancellation/double-delta by passing `rem_delta = (pos + target_delta) - cand_pos` (or `ZERO`) to `solve_planes_2d` and advancing from `cand_pos`; classified ground/wall/ceiling only from planes with `push > 1e-6` (`!jumped` for ground); guarded `cw.slots` bounds; and refined downhill snap.
  - Added `CollisionWorld2D.collide_mover_2d_with_up`, `CharacterInput2D.IDLE`, and `CharacterState2D.at`.
- **Rollback snapshot (`physics2d_snapshot.blood`):**
  - `restore -> bool`: zero-alloc after warmup (`w.broadphase.clear()` + canonical re-insert), pre-validates capacities, body/joint freelists, joint body refs, and live `ConvexPoly2D`/`CompoundShape2D` handles before mutating `w`, re-hashes `manifold_cache` via `pair_hash_2d(key) & mask` linear probing, and recomputes all world counters + `body_no_collide_cnt` + `ccd_adv_frac = 0.0f32`.
  - `from_bytes`: enforced exact `nf == nb`, `nt == nb`, `njs == nj`, remaining-byte record bounds before every `reserve`, positive shape dimensions, `inv_mass`/`inv_inertia` kind rules, `rot_c`/`rot_s` consistency, unique dead freelist entries, live joint endpoints, strictly ascending `prev_contact_pairs`, and `mc_stamp != 0` when `mc_cnt > 0`.
  - `fps2_hash_core` / `state_hash` / `checksum`: hashed all simulation fields and switched active manifold cache mixing to commutative sum+XOR+count so hashes remain invariant across `contact_cap` changes.
  - Added symmetric `PhysicsWorld2D.{capture_snapshot, capture_snapshot_into, restore_snapshot, state_checksum}`.

## Axis 4 — Engine Invariants, Zero-Alloc, CI Proofs & Compat (`12/12` Resolved)

- **A4-01 [P0]** Strict `"FPS2"` validation, zero-alloc `restore`, and `manifold_cache` rehashing (see Axis 3).
- **A4-02 [P0]** Color 11 `.Scalar` dispatch + `active_c == 0` integration (see Axis 2).
- **A4-03 [P0]** `CollisionWorld2D.unregister_poly` now scans `w.compounds` to guard live compound references.
- **A4-04 [P1]** Replaced `O(C^2)` pair dedup with `O(1)` append + sort/dedup in `pw2d_emit_contact_events`; added `O(1)` `body_no_collide_cnt` guard before `pw2d_pair_excluded_by_joint`.
- **A4-05 [P1]** Fixed `ensure_body_cap(n_bodies - 1)`, cleared `moved_marks` before `moved_bodies.clear()`, and stored `pair_cap` on `PhysicsWorld2D`.
- **A4-06 [P1]** Fixed unchecked sites (`island2d_find` bound, `solve_planes_2d`, `physics2d_tgs.blood`, `collision2d.blood`) and expanded 3-OS CI `--prove` coverage by 13 M91 kernels (`77 -> 90` proved kernels at `0 checked`).
- **A4-07 [P1]** Upgraded `CollisionWorld2D.sync_to_physics2d` (`pw2d_wake_aabb` + `pw2d_sync_body_proxy`), `PhysicsWorld2D.set_angle` (wakes AABB), and `PhysicsWorld2D.step_with_collision` (CCD, all 9 joints via `physics2d_solve_single_joint_vel`, `pw2d_finalize_joints`, reusable world scratch, contact events, proxy sync, sleep islands).
- **A4-08 [P2]** Removed unused `recycle_cache`, `pair_a_scratch`, and `pair_b_scratch` fields from `PhysicsWorld2D`.
- **A4-09 [P2]** Added symmetric `PhysicsWorld2D` snapshot methods, `service Collision2D` / `Control` M91 methods (`trace_hull_all_into`, `shape_distance`, `collide_mover_2d_with_up`, `register_compound`, `unregister_compound`), and `collide_mover_2d_with_up`.
- **A4-10 [P2]** Added `pub fn Body2D.duplicate` and reused it in `physics2d_snapshot.blood` (note documented in `CHANGELOG.md`).
- **A4-11 [P2]** Switched `examples/showcase/bench_engine.blood` 2D benchmark to `pb_brute.step_brute` vs `pb_grid.step` and removed unused `bp_sc`.
- **A4-12 [P3]** Removed dead helpers (`physics2d_step_hot_bench`, unused `dyn_bvh2d` locals), updated stale comments, and added `CharacterInput2D.IDLE` / `CharacterState2D.at`.

## Residual Notes

- `pkg/fletch/package.blood` stays pure (`caps: []`, `test_caps: []`, zero FFI).
- Zero M91 2D physics symbols are referenced by `pkg/fletch_web` or `examples/*_web`, keeping Wasm32 demos isolated with `0` imports.
- `physics2d_recycle_contacts_x8` remains tested and proved as a standalone kernel for future opt-in broadphase/contact reuse once AoSoA pair recycling is benchmarked on 2D workloads.
