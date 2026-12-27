# Adversarial Review #24 (M86) — `373097e..9571049`

Four-axis read-only adversarial audit covering `M85A` (`a063cc5`: Metal/iOS `activeEnc` coalescing, linearized AgX, Lagarde F0-tinted sky IBL, equirect env maps, Physics3D sleep/Baumgarte/TGS) and `M85B` (`9571049`: `vec4` tangents across CPU + 5 native + WebGPU/WebGL2, `Skybox3D` starfield/aurora + `sky_shader` dome, and `R5-03` Web custom 2D/PostFX).

## Summary

| Axis | Scope | P0 | P1 | P2 | P3 |
|---|---|---:|---:|---:|---:|
| Axis 1 | Metal & iOS `activeEnc`, scissor/viewport, CSM/RT transitions, ARC | 4 | 2 | 4 | 3 |
| Axis 2 | Linearized AgX, Lagarde F0 sky IBL, equirect env map parity | 1 | 3 | 4 | 3 |
| Axis 3 | `vec4` tangents, `skin_tangents_into`, glTF `TANGENT`, `Skybox3D` / `sky_shader` | 1 | 4 | 5 | 4 |
| Axis 4 | `Physics3D` sleep/Baumgarte/TGS, `R5-03` Web 2D/PostFX, invariants | 0 | 4 | 4 | 5 |
| **Total** | | **6** | **13** | **17** | **15** |

*(Two findings overlap across Axes 1 & 3: Metal/iOS `tbuf3dOff` reset and `pendingTangCount` leak.)*

## Key Findings & Dispositions

### P0 — Compile Breaks, Fatal Metal Assertions & Broken GLSL AgX
1. **A1-P0-1 (`fletch_mac.m:4889`, `fletch_ios.m:4641`):** Undeclared `msl_source` in `shader3d_create` -> replace with `[src containsString:@"_tangs [[buffer(4)]]"] ? 1u : 0u`.
2. **A1-P0-2 (`fletch_mac.m:5465`, `fletch_ios.m:5217`):** `submit_batch_3d` calls `submit_batch_3d_impl` with 12 args instead of 14 -> append `, nil, 0u`.
3. **A1-P0-3 (`fletch_mac.m:5134,5231,5312`, `fletch_ios.m:4886,4983,5064`):** `resolve_tang_buf_for_draw` can trigger `grow_ring_buffer` -> `end_active_encoder(ctx)` while local `enc` is active -> pre-upload dynamic tangents **before** `acquire_3d_encoder(...)`.
4. **A1-P0-4 (`fletch_ios.m:4351`):** `fletch_ios_submit_batch` omits `end_active_encoder(ctx);` -> add before creating/reusing `currentCmdBuf`.
5. **A2-P0-1 (`postfx.blood:475-478`, `window_linux.blood`, `window_android.blood`):** `safe_pow3` emits `cx > vec3(0.0)` invalid GLSL 450 / GLSL ES 3.00 -> replace with scalar `safe_pow1(x, e)` called per channel; add pixel-diff assertions in Linux/Android tests.
6. **A3-P0-1 (`fletch_win.c:4432-4433`):** `fletch_win_shader_destroy` accesses `il_tang`/`uses_tangent` on 2D `FletchWinShaderSlot` -> remove (already released in `fletch_win_shader3d_destroy`).

### P1 — Memory Leaks, Shadow Corruption, Tangent/Env/Web Parity
7. **A1-P1-1 / A3-P1-2 (`fletch_mac.m:4068-4125`, `fletch_ios.m:3817-3874`):** `tbuf3dOff[slot]` never reset in `begin_frame` -> reset to `0u` alongside `vbuf3dOff`/`ibuf3dOff`/`instBufOff`.
8. **A1-P1-2 (`fletch_ios.m:4431,4970,5005`):** `fletch_ios_shadow_begin` reuses CSM `2N x N` atlas for non-CSM `N x N` pass -> check `width != map_size || height != map_size` and use `shadowTex.width`/`height`.
9. **A2-P1-1 (`bridge.mjs:4641-4645,4969,5937-5939,6292,6312`):** WebGPU/WebGL2 resolve `envMapSlot` before RT loop and globally mutate `sky_zenith.w = 2.0` -> fall back to `1.0` (analytic sky) when `ex.envMapSlot === selfTex`, and expose rendered RT textures safely for subsequent passes.
10. **A2-P1-2 (`render3d.blood:491-605`):** `gen_env_equirect_from_skybox` writes raw linear sky bytes while `sample_env_equirect`/`prefilter_env_equirect` decode/re-encode sRGB -> unify `gen_env_equirect_from_skybox` / `sample_env_equirect` / `prefilter_env_equirect` cleanly in linear space (or explicit sRGB matching docstring; chosen: encode sRGB consistently in `gen_env_equirect_from_skybox` OR keep `eval_sky_rgb` raw bytes consistent — documented in code & tests).
11. **A2-P1-3 (`postfx.blood:483,726-728,944-948`, `bridge.mjs:2340,3280`):** AgX `NaN` / `+Inf * 0.0` propagation -> change `safe_pow_scalar` to `!(x > 0.0f32)`, sanitize inside `agx_tonemap_rgb`, and clamp `src.rgb` to `[0, 65504]` before `* exposure` on GPU.
12. **A3-P1-3 (`render3d.blood:2132-2155`):** Mixed tangent + non-tangent meshes in one `Batcher3D` drop all tangents -> backfill `fallback_tangent_for_normal(n)` when `!has_t && b.tangents.len() > 0u64`.
13. **A3-P1-4 (`anim.blood:308-360`):** `skin_tangents_into` drops negative-determinant handedness flips and copies unsanitized `bt` on early exits -> compute blended 3x3 determinant sign, track valid weight sum, sanitize early exits.
14. **A3-P1-5 (`shader3d.blood:1389,1391,1395`):** `if (ol <= 1e-8)` passes `NaN` on MSL/HLSL/GLSL -> invert to `if (!(ol > 1e-8))`.
15. **A4-P1-1 (`runtime_web.blood:1049-1116,1762-1770,2923-2960,5633-5703`):** `s2d.c2d_draws` ignored on `clear_background` / `unload_render_texture` / `sync_draw_seq_after_clear` -> filter/clear and include in max-scan + compaction.
16. **A4-P1-2 (`runtime_web.blood:1388,1451,5692`):** `r.v3_tangs` not cleared with `r.v3.clear()` -> clear `r.v3_tangs` alongside `r.v3`.
17. **A4-P1-3 (`runtime_web.blood:367-383,2411`):** Unguarded `256 B` cap on custom 2D `struct Params` -> reject `pbytes.len() > 256` cleanly instead of silent truncation.
18. **A4-P1-4 (`shader_transpile.blood:1223`):** `transpile_msl_to_glsl_es300` omits `precision highp int;` -> emit right after `precision highp float;`.

### P2 — Edge Cases, Parity & Polish
19. **A1-P2-1..4 (`fletch_mac.m`, `fletch_ios.m`):** Clear `pendingTangCount` unconditionally per submit; end active encoder & clear `shadowPendingClear` on `begin_shadow_cascade_3d` alloc fail; call `end_active_encoder` at entry of `shadow_end` and `rt_pop_discard`.
20. **A2-P2-1..4 (`textures.blood:392-420`, `render3d.blood:560-605`, `software.blood:1423`, 5 native backends):** Sanitize `NaN`/`Inf`/LDR clamp in `sample_equirect_f32`; cap `prefilter_env_equirect` dimensions (`<= 512`); guard CPU RT-as-env self-sampling; reject `is_depth` textures in `set_env_map_3d` on Linux/Android/Win/Mac/iOS.
21. **A3-P2-1..5 (`render3d.blood:1594-1645`, `model.blood:1252-1257`, all 7 `sky_shader` paths, `fletch_linux.c`, `fletch_android.c`, `fletch_win.c:3806`, `bridge.mjs`):** Weight `compute_mesh_tangents` by triangle geometric area / `sign(denom)` and use overflow-safe `length()`; orthogonalize glTF `TANGENT` and use `fallback_tangent_for_normal`; guard `shadow_active`, save/restore `blend_mode = .Alpha`, clamp dome strictly inside `cam.z_far`, and handle `GpuCanvas` `!gpu_rt_mode` for `sky_shader`; reset pending tangents on all native early returns and `tb3VertCount = 0` at start of Web `renderPrepared*`; match `"float4 tang : TEXCOORD5;"` in `fletch_win.c:3806`.
22. **A4-P2-1..4 (`shader_bridge.blood:228-235`, `physics3d.blood:2185-2254,3451-3558,4128-4140,5372`, `bridge.mjs:5111,6448`):** Strip comments before detecting `struct Params` / `var<uniform> params`; set `mass_scale = 1.0f32, impulse_scale = 0.0f32` in `physics3d_solve_colored_tgs_impl` (no weight-dependent sag) and include joint velocity relaxation if needed; wake dynamic bodies on non-zero kinematic velocity change and propagate awake state when non-sleeping bodies join a sleeping island; drop `selfDepth` mask for `c2d` when no depth attachment is bound (bg/overlay on `rpp`/`colorFbo`).

### P3 — Hygiene & Minor Cleanups
- Add `c2dBgCache.clear()` on shadow recreate in `bridge.mjs`.
- Delete `glEnvSampler` in WebGL2 `dispose()` and bind `glSamplers[1]` instead of mutating shared `texMap` filter params in WebGL2 `c2d`.
- Guard `vcount <= UINT32_MAX` and `ctx->device == nil` in Metal/iOS tangent helpers; add `end_active_encoder` + duplicate cleanup in `fletch_mac_clear_active`; clear `env_map_slot`/`gen` in `win_tex_destroy_internal`; clamp `ndv` to `[0.001, 1.0]` in PBR IBL; guard `isfinite(star_density)` / `isfinite(aurora_strength)` across skybox evaluators; clear `customShader3dActive` when `saved_sh.is_none()` after `sky_shader`; update stale `GpuPassCanvas` doc comment.
- Also noted: `A3-P3-2` (`S3dDerivDeltas` tangent derivatives on CPU `Headless.Software`) and `A3-P3-3` (split vertices at handedness seams per glTF spec) documented as known constraints.

### Verified Clean
- `caps: []` / `test_caps: []` across all pure packages (`pkg/fletch`, `pkg/fletch_web`).
- All ABI struct sizes (`Vertex3D` `36 B`, `EnvShadowUniforms` `144 B`, `Ext3DUniforms` `944 B`, `WebM15ExtHeader` `64 B`, `WebSkyboxUniforms` `128 B`, `WebShader2DDesc` `32 B`, `WebShader2DDraw` `352 B`, `Skybox3D` `60 B`).
- `GpuPassCanvasLite` clean of `pkg/shader` / `WebShader2DState` / `WebShader3DState`.
- Lagarde roughness-attenuated F0-tinted Fresnel sky IBL math and equirect UV math match across CPU and all 6 GPU backends.
