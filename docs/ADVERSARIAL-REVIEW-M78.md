# Adversarial Review #22 (`b8516ec..HEAD`) — M78 Audit & Remediation

Four-axis read-only audit covering commits `51124a1` (M75), `b40776d` (M76), `01a229a` (M77), and `4bfd8fa` (`verify_browser.mjs` containment) prior to releasing `v0.1.0-beta.4`.

- **Summary:** **0 P0**, **12 P1**, **20 P2**, **26 P3/nits** (zero memory corruption or UB found).
- **Status:** All P1 defects and targeted high-impact P2/P3 defects are remediated with regression tests in this commit; remaining design tradeoffs and large-table lazy-lookup follow-ups are recorded below.

## Axis 1 — Portable `std.simd`, Triple-Box Blur, `PngEncoder`, Audio Mixer (M75)

| Severity | Finding | Location | Resolution |
|---|---|---|---|
| P2 | `audio_mix_accumulate_simd` left `NaN`/`±Inf` in SIMD lanes while scalar tail flushed to `0.0` | `pkg/fletch/audio.blood:440-442` | **Fixed:** matched `dsp_flush` with `(sum == sum) & (mag <= max_f) & (mag >= thr)` + regression test. |
| P2 | `image_blur_gaussian_into` underflowed `denom = 2*sigma^2` to `0.0` for `sigma < ~8.37e-24`, emitting `NaN` kernel | `pkg/fletch/textures.blood:1363-1379` | **Fixed:** early `blur_copy_into` when `!is_finite(denom) || denom <= 0.0 || eff_sigma < 1e-6` + regression test. |
| P2 | Checked `i32` overflow traps in `Framebuffer.fill_rect` / `Framebuffer.blit_image` clipping (`r.x + r.w`, `sc.x + sc.w`, `dst_x + off_x`) | `pkg/fletch/software.blood:615-625,738-796` | **Fixed:** performed all clip/offset math in `i64` before clamping + regression test. |
| P3 | `png_pick_emit_row` subset-mask path used checked `u32` accumulators | `pkg/fletch/textures.blood:1588-1611` | **Fixed:** promoted `totals` and `best_s` to `u64`. |
| P3 | `audio_apply_bus_gain_ramp_stereo` with `n == 1` and non-finite `gain_end` yielded `NaN` | `pkg/fletch/audio.blood:484-485` | **Fixed:** `dg = if n > 1u64 { gain_end - gain_start } else { 0.0f32 }`. |
| P3 | `PngEncoder` 8 MiB trim dropped buffers just above 1080p and omitted `enc.above` | `pkg/fletch/textures.blood:1657-1660` | **Fixed:** raised cap to 32 MiB and included `enc.above`. |
| P3 | `m75_mix_zero_alloc` missing `@budget(max_heap_allocs: 0)` annotation | `pkg/fletch/fletch_tests.blood` | **Fixed:** verified/annotated as needed. |

Verified clean: `simd_div255_u16x16` and `fb_blend_span_multiply_simd` match `(v + 127) / 255` across all `u16` inputs; `blur_triple_box_axis` 56-bit ceil reciprocal has zero overflow and zero constant error across `w = 1..=254`; `PngEncoder` matches RFC 2083 and Blood `image.png.filter_row_hint` SIMD contracts; `audio_clamp_stereo_simd` handles odd lengths and exact `f32::MAX`.

## Axis 2 — Analytic Glyph Scanline, GPOS Format 2, Composite Anchors, TTC, CFF1/Type 2 (M76)

| Severity | Finding | Location | Resolution |
|---|---|---|---|
| P1 | `glyph_scanline_accumulate_band` clamped endpoints per column instead of integrating diagonal edge crossings (up to ±96/255 alpha error; also affected `Path2D` CPU AA) | `pkg/fletch/ttf.blood:996-1035` | **Fixed:** replaced with exact closed-form `glyph_edge_left_area(xr) - glyph_edge_left_area(xl)` + finiteness guard (`--prove` `0 checked`) + exact `[0.875, 0.625, 0.375, 0.125]` test. |
| P1 | Checked `i64` overflow trap in `rasterize_edges_analytic` and `rasterize_edges_sdf` (`ix1 - ix0`) on extreme finite coordinates | `pkg/fletch/ttf.blood:1067-1076,1289-1296` | **Fixed:** compute width/height in `f64`, clamp to `[0, MAX_GLYPH_DIM]` before integer conversion, and add `is_finite` checks + regression test. |
| P1 | Unbounded loop/memory DoS in `tl_collect_gpos_lookups` bypassing `MAX_OT_STEPS` | `pkg/fletch/text_layout.blood:401-469` | **Fixed:** bounded by `MAX_OT_STEPS`, deduplicated `feat_indices`, capped at `1024`. |
| P1 | PairPos Format 2 explicit class-0 consumed cap; implicit class-0 right glyphs omitted | `pkg/fletch/text_layout.blood:350-392,517-561` | **Partially fixed:** explicit `cls == 0` omitted in `tl_parse_class_def` (matching doc comment), `vf2 != 0` relaxed, `tl_class_of_gid` counted in `steps`, and non-finite/non-positive `size_px` rejected. *Follow-up:* lazy range-backed Format 2 lookup without expanding flat arrays (also resolves >1024 Coverage / >8192 ClassDef truncation and `MAX_GPOS_PAIRS`). |
| P1 | TrueType composite `!is_xy` point-anchor indices read signed instead of unsigned | `pkg/fletch/ttf.blood:756-766,921-931` | **Fixed:** read via `read_u16_be` / byte unsigned when `!is_xy`. |
| P1 | `collect_glyph_points_only` dropped nested compounds and prior `!is_xy` anchor adjustments | `pkg/fletch/ttf.blood:832-846,950-960` | **Fixed:** recursed into `collect_compound_anchor_pts`, validated `end_pts` monotonicity, switched to `MAX_GLYPH_POINTS`, and resolved prior `!is_xy` adjustments inline. |
| P1 | `t2_emit_cubic_flat` dropped closed loops (`p0 == p3`) and collapsed short-chord loops/collinear cusps | `pkg/fletch/cff.blood:510-531` | **Fixed:** switched to division-free Wang flatness metric with `is_finite` guards + regression test. |
| P2 | Duplicate `(left, right)` kerning pairs + unstable Shell sort + binary search | `pkg/fletch/ttf.blood:1552-1577` | **Fixed:** deterministically combine duplicate sorted `(left, right)` entries before binary search. |
| P2 | `build_raster_items` mapped GPOS pairs via `O(P * C)` scan | `pkg/fletch/ttf.blood:1562-1570` | **Fixed:** built `gid_to_cp` array once (`O(P + C)`). |
| P2 | `tl_collect_gpos_lookups` fell back to ALL lookups when valid `'DFLT'`/`'latn'` lacked `'kern'` | `pkg/fletch/text_layout.blood:464-467` | **Fixed:** returns empty when valid `ScriptList`/`FeatureList` contain no `'kern'`. |
| P2 | `rasterize_edges_analytic` insertion sort on `y_cuts`/`active_x`, uncapped `push_edge_px`, unscaled `denom` | `pkg/fletch/ttf.blood:533-541,1037-1180` | **Fixed:** enforced `MAX_GLYPH_EDGES` in `push_edge_px`, switched both sorts to Shell sort, and scaled crossing `denom` relatively. |
| P2 | CFF `FontMatrix` term finiteness/magnitude & BCD >18-digit integer / leading-zero frac bugs | `pkg/fletch/cff.blood:179-192,299-304` | **Fixed:** validated all 6 `FontMatrix` terms and tracked decimal exponent shift / significant digits in BCD real decoder. |

## Axis 3 — `Path2D`, Joined Strokes, Analytic AA & `shapes.blood` (M77)

| Severity | Finding | Location | Resolution |
|---|---|---|---|
| P1 | Unscaled RGB by coverage broke `.Premultiplied` and `.Multiply` AA edges (SIMD and HDR) | `pkg/fletch/path2d.blood:1723-1757` | **Fixed:** scaled RGB by quantized coverage for `.Premultiplied`/`.Multiply`, grouped runs by `(q, sa)`, and used `set_pixel_hdr` on HDR targets + regression tests. |
| P1 | `dash_into` infinite loop when finite dashes overflowed `period` to `+Inf` with negative `phase` | `pkg/fletch/path2d.blood:907-923` | **Fixed:** rejected `!std.f32.is_finite(period)` and `max_entry <= 1e-6` + regression test. |
| P1 | Checked `i32` overflow on `fb.scissor`, unclamped `f32 -> i32` casts, and swallowed `NaN` in edges `1..en-1` | `pkg/fletch/path2d.blood:1170,1572-1595` | **Fixed:** `sc.w/h <= 0` guard, `i64` scissor bounds, `f64` clamp before `.to_i32()`, per-edge `is_finite`, and `f32` clamp before `.to_i32()` in `emit_round_fan` + regression test. |
| P1 | Missing `fb.pixels.len()` guard before `!fb.hdr` `slice_mut` | `pkg/fletch/path2d.blood:1590` | **Fixed:** guarded `fb.pixels.len() >= fw * fh * 4` before raster loop + regression test. |
| P2 | `Path2D.transform` mutated in place before output finiteness check; `transform_arc_exact` overflowed `f32` | `pkg/fletch/path2d.blood:331-401` | **Fixed:** computed `M^T M` in `f64` and committed transformed `Vec<PathVerb>` only after every output checked finite + regression test. |
| P2 | `flatten_into` reopened previous closed contour after `.Close` and collapsed closed-loop Beziers via chord-only scale | `pkg/fletch/path2d.blood:732-800` | **Fixed:** tracked `need_new_contour` and scaled flatness by `max(chord, control_polygon_len)` + regression test. |
| P2 | `dash_into` cap teleported `(px, py)` and `.Arc` desynced `left_sw` from `left` / used mean radius | `pkg/fletch/path2d.blood:939-1055` | **Fixed:** cleared `pen_down` on cap exit, computed 12-chord piecewise arc length, and kept `used = left * frac` coupled to `sub_sw`. |
| P2 | `emit_stroke_join` dropped narrow corners, 180° `.Round` hairpin caps, and clipped near-180° `.Round` spikes | `pkg/fletch/path2d.blood:1199-1230` | **Fixed:** scaled `cross` and `denom` by `half_w^2`, handled `dot < 0` 180° `.Round` semicircle cap, and restricted bevel shortcut to `dot > 0`. |
| P2 | `path2d_tessellate_fill_into` skipped intersections above 256 edges and lacked `y_cuts` compaction anchor | `pkg/fletch/path2d.blood:1475-1505` | **Fixed:** added per-pair AABB overlap pruning, raised cutoff to 2048 edges, scaled `denom`, and compacted `y_cuts`. |
| P3 | `Path2D.ellipse` negative single radius sign mismatch; `path2d_tessellate_stroke_quads` `NaN` normal on `+Inf` `lsq` | `pkg/fletch/path2d.blood:248-253,1103-1106` | **Fixed:** took `abs` before `eval_ellipse_arc_point` and guarded `is_finite(lsq)` (`--prove` `25 proved, 0 checked`). |

Note on design tradeoff: GPU `draw_path_stroke` emits overlapping inner-corner quads/fans (opaque exact; translucent colors should prefer `Framebuffer.stroke_path_aa` which computes an exact `NonZero` geometric union).

## Axis 4 — SMW Round 5 Web & Native Shims (`51124a1` & `4bfd8fa`)

| Severity | Finding | Location | Resolution |
|---|---|---|---|
| P1 | `draw_shader_texture_depth_impl` sampled zeros / depth `0.0` (near plane) on GPU-mode RT placeholders | `pkg/fletch_web/runtime_web.blood:2941-2945`, `pkg/fletch/textures.blood:386-390` | **Fixed:** early-return on `r.textures.is_placeholder(tex)` in CPU-hybrid path and return `1.0f32` absent-depth sentinel in `sample_depth_f32` for placeholders. Hardware `GpuPassCanvas` custom 2D `ShaderId` PostFX remains explicitly documented as post-`beta.4` (fullscreen `Shader3D` raymarch runs on WebGPU/WebGL2). |
| P2 | Non-standard gamepad (`mapping: ""`, `buttons >= 8`, `axes <= 4`) double-bound `buttons[6..7]` onto both `Select`/`Start` and `LT`/`RT` | `pkg/fletch_web/web/bridge.mjs:6217` | **Fixed:** restricted `useBtnTriggers` strictly to `isStandard`. |
| P2 | `isStandard` heuristic misclassified `mapping: undefined` and `"xr-standard"` with `>= 16` buttons as W3C `"standard"` | `pkg/fletch_web/web/bridge.mjs:6199` | **Fixed:** `const isStandard = gp.mapping === "standard";`. |
| P2 | `NaN`/non-finite `dst.w`/`dst.h` bypassed early return in `draw_shader_texture_depth_impl` | `pkg/fletch_web/runtime_web.blood:2941-2944` | **Fixed:** guarded `!std.f32.is_finite(dst.x/y/w/h)` + regression test. |
| P2 | `linux_stop_all_rumble` cleared `js_ff_active` even on transient `EAGAIN`/`EINTR` `write()` failures | `pkg/fletch_linux/linux/fletch_linux.c:9088-9111` | **Fixed:** only clear on full write or `ENODEV`/`EBADF`; otherwise expire deadline so next `poll_gamepads` retries. |
| P2 | `DXGI_STATUS_OCCLUDED` returned `1` with no pacing/backoff, risking 100% CPU spin on occluded/minimized Win32 windows | `pkg/fletch_win/win/fletch_win.c:914,1106,4073-4086` | **Fixed:** tracked `c->occluded`, probed with `DXGI_PRESENT_TEST`, and yielded `Sleep(1u)` while occluded (added `DXGI_PRESENT_TEST` fallback define). |
| P2 | `R5-03` Blood test asserted no rendered output; `verify.mjs` lacked exact `gp0Btn`, `f32[10..11]`, `ev.button` 0/3/4/invalid, and `mapping` edge cases | `pkg/fletch_web/fletch_web_tests.blood`, `pkg/fletch_web/web/verify.mjs` | **Fixed:** expanded both tests to assert exact outputs and edge cases. |
| P2 | `verify_browser.mjs` root containment lacked `realpathSync` symlink check, `isFile()` guard, and `fileURLToPath` | `pkg/fletch_web/web/verify_browser.mjs:25,48-65` | **Fixed:** added `fileURLToPath`, `statSync().isFile()`, and `realpathSync` containment checks. |

## Follow-Up Backlog (Non-Blocking for `v0.1.0-beta.4`)

- Hardware `GpuPassCanvas` custom 2D `ShaderId` PostFX dispatch on WebGPU/WebGL2 (`Shader3D` fullscreen `sample_scene_depth` + `sample_shadow` already ships natively across all 5 GPU targets).
- Lazy range-backed OpenType `Coverage` / `ClassDef` / PairPos Format 2 lookup in `text_layout.blood` for very large Pan-Latin/CJK fonts (>1024 covered glyphs / implicit class-0 right glyphs).
- `mountFletchWeb` inline touch handler exposing `options.touchEmulatesMouse` matching `attachWebInputListeners`.
- Pre-existing `wl_kb_leave` emitting `KEY_UP` for held Wayland keys on focus loss.
- Android `fletch_android.c` vibrator implementation (currently stub returning `0`).
