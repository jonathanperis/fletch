// Shared Metal renderer core for fletch_mac and fletch_ios.
// Canonical source: c_shared/fletch_metal_core.inc (sync via ./scripts/sync_shims.sh).
//
// Platform host must define before including:
//   FLETCH_MTL_CTX, FLETCH_MTL_FN(name), FLETCH_MTL_IS_IOS (0=macOS, 1=iOS)

#if defined(FLETCH_MTL_DECL_TYPES)

static const char *const kFletchMetalShaderSource =
    "#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "\n"
    "struct FletchVertex2D {\n"
    "    float px;\n"
    "    float py;\n"
    "    float u;\n"
    "    float v;\n"
    "    uchar r;\n"
    "    uchar g;\n"
    "    uchar b;\n"
    "    uchar a;\n"
    "};\n"
    "\n"
    "struct FletchUniforms {\n"
    "    float viewport_w;\n"
    "    float viewport_h;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "\n"
    "struct FletchVertex3D {\n"
    "    float px;\n"
    "    float py;\n"
    "    float pz;\n"
    "    float nx;\n"
    "    float ny;\n"
    "    float nz;\n"
    "    float u;\n"
    "    float v;\n"
    "    uchar r;\n"
    "    uchar g;\n"
    "    uchar b;\n"
    "    uchar a;\n"
    "};\n"
    "\n"
    "struct FletchUniforms3D {\n"
    "    float mvp[16];\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pos_kind;\n"
    "    float4 l0_dir_range;\n"
    "    float4 l0_color_int;\n"
    "    float4 l0_cone;\n"
    "    float4 l1_pos_kind;\n"
    "    float4 l1_dir_range;\n"
    "    float4 l1_color_int;\n"
    "    float4 l1_cone;\n"
    "    float4 l2_pos_kind;\n"
    "    float4 l2_dir_range;\n"
    "    float4 l2_color_int;\n"
    "    float4 l2_cone;\n"
    "    float4 l3_pos_kind;\n"
    "    float4 l3_dir_range;\n"
    "    float4 l3_color_int;\n"
    "    float4 l3_cone;\n"
    "};\n"
    "\n"
    "struct FletchEnvShadowUniforms {\n"
    "    float light_vp[16];\n"
    "    float4 shadow_params;\n"
    "    float4 sky_zenith;\n"
    "    float4 sky_horizon;\n"
    "    float4 sky_ground;\n"
    "    float4 sun_dir_ibl;\n"
    "};\n"
    "\n"
    "struct FletchExt3DUniforms {\n"
    "    float4 pbr_ext;\n"
    "    float4 sss_color_wrap;\n"
    "    float4 fog_color_mode;\n"
    "    float4 fog_params;\n"
    "    float4 fog_height;\n"
    "    float light_vp1[16];\n"
    "    float4 csm_params;\n"
    "    float4 extra_meta;\n"
    "    float4 extra_lights[48];\n"
    "    float4 sheen_color_rough;\n"
    "};\n"
    "\n"
    "static inline bool fletch_ext_is_active(constant FletchExt3DUniforms &ext) {\n"
    "    return ext.pbr_ext.x > 0.5f || ext.pbr_ext.y > 0.0f || ext.pbr_ext.w > 0.0f ||\n"
    "           (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0f ||\n"
    "           ext.fog_color_mode.w > 0.5f || ext.extra_meta.x > 0.5f ||\n"
    "           ext.csm_params.x > 0.5f || ext.csm_params.z > 0.0f;\n"
    "}\n"
    "\n"
    "static inline float fletch_ggx_ndf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0f) + 1.0f;\n"
    "    return a2 / max(3.14159265f * d * d, 1e-6f);\n"
    "}\n"
    "\n"
    "static inline float fletch_smith_ggx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0f - k) + k, 1e-6f)) * (ndl / max(ndl * (1.0f - k) + k, 1e-6f));\n"
    "}\n"
    "\n"
    "static inline float3 fletch_srgb_to_linear3(float3 c) {\n"
    "    float3 x = clamp(c, float3(0.0f), float3(1.0f));\n"
    "    float3 lo = x / 12.92f;\n"
    "    float3 hi = pow((x + float3(0.055f)) / 1.055f, float3(2.4f));\n"
    "    return select(hi, lo, x <= float3(0.04045f));\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_ggx_light(\n"
    "    float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float metal, float rough,\n"
    "    constant FletchExt3DUniforms &ext,\n"
    "    float4 pos_kind, float4 dir_range, float4 color_int, float4 cone_p\n"
    ") {\n"
    "    int kind = int(pos_kind.w + 0.5f);\n"
    "    if (kind == 0) return float3(0.0f);\n"
    "    float3 lvec = float3(0.0f);\n"
    "    float atten = 0.0f;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dir_range.xyz);\n"
    "        lvec = (ll > 1e-8f) ? (dir_range.xyz / ll) : float3(0.0f);\n"
    "        atten = 1.0f;\n"
    "    } else {\n"
    "        float3 to_l = pos_kind.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001f) return float3(0.0f);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dir_range.w > 0.001f) ? clamp(1.0f - dist / dir_range.w, 0.0f, 1.0f) : 1.0f;\n"
    "        float d_att = (norm * norm) / (1.0f + 0.09f * dist + 0.032f * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dir_range.xyz);\n"
    "            float3 axis = (al > 1e-8f) ? (dir_range.xyz / al) : float3(0.0f);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cone_p.x - cone_p.y, 0.0001f);\n"
    "            atten = d_att * clamp((ct - cone_p.y) / span, 0.0f, 1.0f);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0f) return float3(0.0f);\n"
    "    float ndl = max(dot(nn, lvec), 0.0f);\n"
    "    float ndv = max(dot(nn, vdir), 0.001f);\n"
    "    float r = clamp(rough, 0.04f, 1.0f);\n"
    "    float a2 = r * r * r * r;\n"
    "    float k = ((r + 1.0f) * (r + 1.0f)) * 0.125f;\n"
    "    float f0_d = 0.04f * clamp(ext.extra_meta.y, 0.0f, 2.0f);\n"
    "    float3 f0 = mix(float3(f0_d), base_rgb, metal);\n"
    "    float3 diff = float3(0.0f);\n"
    "    float3 spec = float3(0.0f);\n"
    "    if (ndl > 0.0f) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8f) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0f);\n"
    "        float hdv = max(dot(hn, vdir), 0.0f);\n"
    "        float om = 1.0f - hdv; float om2 = om * om; float sch = om2 * om2 * om;\n"
    "        float3 fr = f0 + (1.0f - f0) * sch;\n"
    "        float3 kd = (float3(1.0f) - fr) * (1.0f - metal);\n"
    "        diff = kd * base_rgb * ndl;\n"
    "        float denom = max(4.0f * ndv * ndl, 1e-4f);\n"
    "        spec = fr * (fletch_ggx_ndf(ndh, a2) * fletch_smith_ggx(ndv, ndl, k) / denom) * ndl;\n"
    "        if (ext.pbr_ext.y > 0.0f) {\n"
    "            float cr = clamp(ext.pbr_ext.z, 0.04f, 1.0f);\n"
    "            float ca2 = cr * cr * cr * cr;\n"
    "            float ck = ((cr + 1.0f) * (cr + 1.0f)) * 0.125f;\n"
    "            float cf = (0.04f + 0.96f * sch) * clamp(ext.pbr_ext.y, 0.0f, 1.0f);\n"
    "            float cs = (fletch_ggx_ndf(ndh, ca2) * fletch_smith_ggx(ndv, ndl, ck) / denom) * cf * ndl;\n"
    "            spec = spec * (1.0f - cf * 0.5f) + float3(cs);\n"
    "        }\n"
    "        float3 sh_col = max(ext.sheen_color_rough.xyz, 0.0f) * (1.0f - metal);\n"
    "        if ((sh_col.x + sh_col.y + sh_col.z) > 0.0f) {\n"
    "            float sr = clamp(ext.sheen_color_rough.w, 0.05f, 1.0f);\n"
    "            float sh_max = clamp(max(sh_col.x, max(sh_col.y, sh_col.z)), 0.0f, 1.0f);\n"
    "            float e_v = clamp(0.05f + 0.45f * (1.0f - ndv) * (1.0f - ndv) + 0.20f * sr, 0.0f, 0.65f);\n"
    "            float e_l = clamp(0.05f + 0.45f * (1.0f - ndl) * (1.0f - ndl) + 0.20f * sr, 0.0f, 0.65f);\n"
    "            diff *= (1.0f - sh_max * max(e_v, e_l));\n"
    "            float inv_r = 1.0f / (sr * sr);\n"
    "            float sin2h = max(1.0f - ndh * ndh, 0.0078125f);\n"
    "            float d_ch = (2.0f + inv_r) * pow(sin2h, inv_r * 0.5f) * 0.15915494f;\n"
    "            float v_sh = 1.0f / max(4.0f * (ndl + ndv - ndl * ndv), 1e-4f);\n"
    "            spec += sh_col * (d_ch * v_sh * ndl);\n"
    "        }\n"
    "    }\n"
    "    float3 sss = float3(0.0f);\n"
    "    if (ext.pbr_ext.w > 0.0f) {\n"
    "        float wrap = clamp(ext.sss_color_wrap.w, 0.0f, 1.0f);\n"
    "        float wndl = clamp((dot(nn, lvec) + wrap) / (1.0f + wrap), 0.0f, 1.0f);\n"
    "        float back = max(dot(vdir, -lvec), 0.0f);\n"
    "        float sa = (wndl * 0.5f + back * back * 0.5f) * clamp(ext.pbr_ext.w, 0.0f, 2.0f) * (1.0f - metal);\n"
    "        sss = fletch_srgb_to_linear3(ext.sss_color_wrap.xyz) * base_rgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * color_int.xyz * (max(color_int.w, 0.0f) * atten);\n"
    "}\n"
    "\n"
    "static inline float2 fletch_vogel(int i, int total, float rot) {\n"
    "    float r = sqrt((float(i) + 0.5f) / float(total));\n"
    "    float th = float(i) * 2.39996323f + rot;\n"
    "    return float2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_sky_rgb(float3 dir, constant FletchEnvShadowUniforms &env, float max_rgb);\n"
    "\n"
    "static inline float3 fletch_apply_fog(float3 col, float3 wpos, float3 cam_pos, constant FletchExt3DUniforms &ext, constant FletchEnvShadowUniforms &env, float max_rgb, bool lin_col) {\n"
    "    float mode = ext.fog_color_mode.w;\n"
    "    if (mode < 0.5f || ext.fog_height.z <= 0.0f) return col;\n"
    "    float dist = length(wpos - cam_pos);\n"
    "    float fd = 0.0f;\n"
    "    if (mode < 1.5f) {\n"
    "        fd = clamp((dist - ext.fog_params.x) / max(ext.fog_params.y - ext.fog_params.x, 0.0001f), 0.0f, 1.0f);\n"
    "    } else if (mode < 2.5f) {\n"
    "        fd = clamp(1.0f - exp(-ext.fog_params.z * dist), 0.0f, 1.0f);\n"
    "    } else {\n"
    "        float d = ext.fog_params.z * dist;\n"
    "        fd = clamp(1.0f - exp(-(d * d)), 0.0f, 1.0f);\n"
    "    }\n"
    "    float fh = 0.0f;\n"
    "    if (ext.fog_height.y > 0.0f && ext.fog_params.w > 0.0f) {\n"
    "        float dy = max(wpos.y - ext.fog_height.x, 0.0f);\n"
    "        fh = clamp(exp(-dy * ext.fog_params.w) * ext.fog_height.y * (1.0f - exp(-dist * 0.08f)), 0.0f, 1.0f);\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0f, ext.fog_height.z);\n"
    "    float3 fcol = lin_col ? fletch_srgb_to_linear3(ext.fog_color_mode.xyz) : ext.fog_color_mode.xyz;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance so fog.sky_blend == 1.0 matches draw_skybox_3d seamlessly.\n"
    "    if (ext.fog_height.w > 0.0f) {\n"
    "        float3 sc = fletch_eval_sky_rgb(wpos - cam_pos, env, max_rgb);\n"
    "        fcol = mix(fcol, sc, ext.fog_height.w);\n"
    "    }\n"
    "    return mix(col, fcol, ff);\n"
    "}\n"
    "\n"
    "struct FletchInstance3D {\n"
    "    float model[16];\n"
    "    float4 tint;\n"
    "};\n"
    "\n"
    "struct FletchSkyboxUniforms {\n"
    "    float inv_vp[16];\n"
    "    float4 cam_pos;\n"
    "    float4 fx_params;\n"
    "    float4 aurora_a;\n"
    "    float4 aurora_b;\n"
    "};\n"
    "\n"
    "struct Varyings {\n"
    "    float4 position [[position]];\n"
    "    float2 uv;\n"
    "    float4 color;\n"
    "};\n"
    "\n"
    "struct Varyings3D {\n"
    "    float4 position [[position]];\n"
    "    float3 wpos;\n"
    "    float3 wnrm;\n"
    "    float2 uv;\n"
    "    float3 other;\n"
    "    float3 dir0;\n"
    "    float3 base_rgb;\n"
    "    float alpha;\n"
    "};\n"
    "\n"
    "struct VaryingsSky {\n"
    "    float4 position [[position]];\n"
    "    float2 ndc;\n"
    "};\n"
    "\n"
    "static inline float3 fletch_eval_sky_rgb(float3 dir, constant FletchEnvShadowUniforms &env, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8f) ? (dir / dl) : float3(0.0f);\n"
    "    float up = clamp(d.y, 0.0f, 1.0f);\n"
    "    float dn = clamp(-d.y, 0.0f, 1.0f);\n"
    "    float mid = 1.0f - up - dn;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance matching eval_sky_rgb and fog.sky_blend == 1.0.\n"
    "    float3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sun_glow = env.sun_dir_ibl.w;\n"
    "    if (sun_glow > 0.0f) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        float3 sdir = (sl > 1e-8f) ? (env.sun_dir_ibl.xyz / sl) : float3(0.0f, 1.0f, 0.0f);\n"
    "        float sd = max(dot(d, sdir), 0.0f);\n"
    "        float g2 = sd * sd;\n"
    "        float g8 = g2 * g2 * g2 * g2;\n"
    "        float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0f, 0.96f, 0.85f) * (g32 * sun_glow);\n"
    "    }\n"
    "    return clamp(col, 0.0f, max_rgb);\n"
    "}\n"
    "\n"
    "static inline float3 fletch_sample_env_equirect(float3 dir, float rough, texture2d<float> env_tex, sampler env_smp, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8f) ? (dir / dl) : float3(0.0f, 1.0f, 0.0f);\n"
    "    float u = atan2(d.z, d.x) * 0.15915494f + 0.5f;\n"
    "    u = u - floor(u);\n"
    "    float v = acos(clamp(d.y, -1.0f, 1.0f)) * 0.31830989f;\n"
    "    float mips = float(env_tex.get_num_mip_levels());\n"
    "    float lod = clamp(rough, 0.0f, 1.0f) * max(mips - 1.0f, 0.0f);\n"
    "    return clamp(env_tex.sample(env_smp, float2(u, v), level(lod)).xyz, 0.0f, max_rgb);\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_light(\n"
    "    float3 wpos,\n"
    "    float3 nn,\n"
    "    float3 vdir,\n"
    "    float3 base_rgb,\n"
    "    float diff_factor,\n"
    "    float3 spec_tint,\n"
    "    float shininess,\n"
    "    float mat_spec,\n"
    "    float4 pos_kind,\n"
    "    float4 dir_range,\n"
    "    float4 color_int,\n"
    "    float4 cone_p\n"
    ") {\n"
    "    int kind = int(pos_kind.w + 0.5f);\n"
    "    if (kind == 0) return float3(0.0f);\n"
    "    float3 lvec = float3(0.0f);\n"
    "    float atten = 0.0f;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dir_range.xyz);\n"
    "        lvec = (ll > 1e-8f) ? (dir_range.xyz / ll) : float3(0.0f);\n"
    "        atten = 1.0f;\n"
    "    } else {\n"
    "        float3 to_l = pos_kind.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001f) return float3(0.0f);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dir_range.w > 0.001f) ? clamp(1.0f - dist / dir_range.w, 0.0f, 1.0f) : 1.0f;\n"
    "        float d_att = (norm * norm) / (1.0f + 0.09f * dist + 0.032f * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dir_range.xyz);\n"
    "            float3 axis = (al > 1e-8f) ? (dir_range.xyz / al) : float3(0.0f);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cone_p.x - cone_p.y, 0.0001f);\n"
    "            float c_att = clamp((ct - cone_p.y) / span, 0.0f, 1.0f);\n"
    "            atten = d_att * c_att;\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0f) return float3(0.0f);\n"
    "    float ndl = max(dot(nn, lvec), 0.0f);\n"
    "    float spec = 0.0f;\n"
    "    if (ndl > 0.0f && mat_spec > 0.0f) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8f) ? (hv / hl) : float3(0.0f);\n"
    "        float ndh = max(dot(nn, hn), 0.0f);\n"
    "        if (ndh > 0.0f) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * color_int.xyz * (max(color_int.w, 0.0f) * atten);\n"
    "}\n"
    "\n"
    "vertex Varyings fletch_vs(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex2D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms &u [[buffer(1)]]\n"
    ") {\n"
    "    FletchVertex2D v = verts[vid];\n"
    "    Varyings out;\n"
    "    float nx = (v.px / u.viewport_w) * 2.0f - 1.0f;\n"
    "    float ny = 1.0f - (v.py / u.viewport_h) * 2.0f;\n"
    "    out.position = float4(nx, ny, 0.0f, 1.0f);\n"
    "    out.uv = float2(v.u, v.v);\n"
    "    out.color = float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs(\n"
    "    Varyings in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    sampler s [[sampler(0)]]\n"
    ") {\n"
    "    return tex.sample(s, in.uv) * in.color;\n"
    "}\n"
    "\n"
    "struct FletchMsaaRestoreOut {\n"
    "    float4 color [[color(0)]];\n"
    "    float depth [[depth(any)]];\n"
    "};\n"
    "\n"
    "fragment FletchMsaaRestoreOut fletch_fs_msaa_restore(\n"
    "    Varyings in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    depth2d<float> dtex [[texture(1)]],\n"
    "    sampler s [[sampler(0)]]\n"
    ") {\n"
    "    FletchMsaaRestoreOut out;\n"
    "    out.color = tex.sample(s, in.uv);\n"
    "    out.depth = dtex.sample(s, in.uv);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "static inline Varyings3D fletch_shade_3d_vert(\n"
    "    float3 wpos,\n"
    "    float3 n,\n"
    "    float2 uv,\n"
    "    float4 vcol,\n"
    "    constant FletchUniforms3D &u,\n"
    "    constant FletchEnvShadowUniforms &env,\n"
    "    constant FletchExt3DUniforms &ext\n"
    ") {\n"
    "    float4x4 mvp = float4x4(\n"
    "        float4(u.mvp[0], u.mvp[1], u.mvp[2], u.mvp[3]),\n"
    "        float4(u.mvp[4], u.mvp[5], u.mvp[6], u.mvp[7]),\n"
    "        float4(u.mvp[8], u.mvp[9], u.mvp[10], u.mvp[11]),\n"
    "        float4(u.mvp[12], u.mvp[13], u.mvp[14], u.mvp[15])\n"
    "    );\n"
    "    Varyings3D out;\n"
    "    out.position = mvp * float4(wpos, 1.0f);\n"
    "    out.wpos = wpos;\n"
    "    float nlen = length(n);\n"
    "    float3 nn = (nlen > 1e-8f) ? (n / nlen) : float3(0.0f);\n"
    "    out.wnrm = nn;\n"
    "    out.uv = uv;\n"
    "    float3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vlen = length(vd);\n"
    "    float3 vdir = (vlen > 1e-8f) ? (vd / vlen) : float3(0.0f);\n"
    "    float3 base_rgb = vcol.xyz * u.mat_albedo.xyz;\n"
    "    float base_a = vcol.w * u.mat_albedo.w;\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "    float smooth = clamp(1.0f - u.mat_pbr.y, 0.0f, 1.0f);\n"
    "    float shininess = 4.0f + 124.0f * smooth * smooth;\n"
    "    float diff_factor = 1.0f - 0.5f * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5f);\n"
    "    if (vs_pbr_flags != 0 || fletch_ext_is_active(ext)) {\n"
    "        out.other = float3(0.0f);\n"
    "        out.dir0 = float3(0.0f);\n"
    "    } else {\n"
    "        bool v_hdr = (u.l3_cone.w > 0.5f);\n"
    "        float3 v_base = v_hdr ? fletch_srgb_to_linear3(base_rgb) : base_rgb;\n"
    "        float3 v_em = v_hdr ? fletch_srgb_to_linear3(u.mat_emissive.xyz) : u.mat_emissive.xyz;\n"
    "        float3 spec_tint = float3(1.0f) + (v_base - float3(1.0f)) * metal;\n"
    "        float3 other = v_base * (u.ambient.xyz * max(u.ambient.w, 0.0f));\n"
    "        float3 dir0 = fletch_eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "        other += v_em * max(u.mat_pbr.w, 0.0f);\n"
    "        if (env.shadow_params.x < 0.5f) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = v_hdr ? 65504.0f : 1.0f;\n"
    "            out.other = (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) ? sum : clamp(sum, 0.0f, v_max);\n"
    "            out.dir0 = float3(0.0f);\n"
    "        } else {\n"
    "            out.other = other;\n"
    "            out.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    out.base_rgb = base_rgb;\n"
    "    out.alpha = clamp(base_a, 0.0f, 1.0f);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "vertex Varyings3D fletch_vs_3d_env(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(3)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(4)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    float4 vcol = float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f);\n"
    "    return fletch_shade_3d_vert(float3(v.px, v.py, v.pz), float3(v.nx, v.ny, v.nz), float2(v.u, v.v), vcol, u, env, ext);\n"
    "}\n"
    "\n"
    "struct FletchSkinVert {\n"
    "    uchar j0; uchar j1; uchar j2; uchar j3;\n"
    "    float wx; float wy; float wz; float ww;\n"
    "};\n"
    "\n"
    "static inline void fletch_apply_skin(\n"
    "    thread float3 &lp,\n"
    "    thread float3 &ln,\n"
    "    FletchSkinVert sk,\n"
    "    constant float4 *bones\n"
    ") {\n"
    "    float wsum = sk.wx + sk.wy + sk.wz + sk.ww;\n"
    "    if (wsum <= 1e-6f) return;\n"
    "    uint j0 = min((uint)sk.j0, 63u) * 4u;\n"
    "    uint j1 = min((uint)sk.j1, 63u) * 4u;\n"
    "    uint j2 = min((uint)sk.j2, 63u) * 4u;\n"
    "    uint j3 = min((uint)sk.j3, 63u) * 4u;\n"
    "    float3 c0 = bones[j0].xyz * sk.wx + bones[j1].xyz * sk.wy + bones[j2].xyz * sk.wz + bones[j3].xyz * sk.ww;\n"
    "    float3 c1 = bones[j0+1u].xyz * sk.wx + bones[j1+1u].xyz * sk.wy + bones[j2+1u].xyz * sk.wz + bones[j3+1u].xyz * sk.ww;\n"
    "    float3 c2 = bones[j0+2u].xyz * sk.wx + bones[j1+2u].xyz * sk.wy + bones[j2+2u].xyz * sk.wz + bones[j3+2u].xyz * sk.ww;\n"
    "    float3 c3 = bones[j0+3u].xyz * sk.wx + bones[j1+3u].xyz * sk.wy + bones[j2+3u].xyz * sk.wz + bones[j3+3u].xyz * sk.ww;\n"
    "    lp = c0 * lp.x + c1 * lp.y + c2 * lp.z + c3;\n"
    "    float3 cof0 = cross(c1, c2);\n"
    "    float3 cof1 = cross(c2, c0);\n"
    "    float3 cof2 = cross(c0, c1);\n"
    "    float det = dot(c0, cof0);\n"
    "    float3 sn = cof0 * ln.x + cof1 * ln.y + cof2 * ln.z;\n"
    "    if (det < 0.0f) sn = -sn;\n"
    "    float snl = length(sn);\n"
    "    if (snl > 1e-6f) ln = sn / snl;\n"
    "}\n"
    "\n"
    "static inline float3 fletch_transform_normal3(float4x4 mod, float3 ln) {\n"
    "    float3 c0 = mod[0].xyz;\n"
    "    float3 c1 = mod[1].xyz;\n"
    "    float3 c2 = mod[2].xyz;\n"
    "    float3 cof0 = cross(c1, c2);\n"
    "    float3 cof1 = cross(c2, c0);\n"
    "    float3 cof2 = cross(c0, c1);\n"
    "    float det = dot(c0, cof0);\n"
    "    float3 wn = cof0 * ln.x + cof1 * ln.y + cof2 * ln.z;\n"
    "    if (det < 0.0f) wn = -wn;\n"
    "    return wn;\n"
    "}\n"
    "\n"
    "vertex Varyings3D fletch_vs_3d_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(3)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(4)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float3 wpos = (mod * float4(v.px, v.py, v.pz, 1.0f)).xyz;\n"
    "    float3 wn = fletch_transform_normal3(mod, float3(v.nx, v.ny, v.nz));\n"
    "    float4 vcol = (float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f)) * ins.tint;\n"
    "    return fletch_shade_3d_vert(wpos, wn, float2(v.u, v.v), vcol, u, env, ext);\n"
    "}\n"
    "\n"
    "vertex Varyings3D fletch_vs_3d_skin_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(3)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(4)]],\n"
    "    device const FletchSkinVert *skins [[buffer(5)]],\n"
    "    constant float4 *bones [[buffer(6)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float3 lp = float3(v.px, v.py, v.pz);\n"
    "    float3 ln = float3(v.nx, v.ny, v.nz);\n"
    "    fletch_apply_skin(lp, ln, skins[vid], bones);\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float3 wpos = (mod * float4(lp, 1.0f)).xyz;\n"
    "    float3 wn = fletch_transform_normal3(mod, ln);\n"
    "    float4 vcol = (float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f)) * ins.tint;\n"
    "    return fletch_shade_3d_vert(wpos, wn, float2(v.u, v.v), vcol, u, env, ext);\n"
    "}\n"
    "\n"
    "static inline float4 fletch_fs_3d_body(\n"
    "    Varyings3D in,\n"
    "    texture2d<float> tex,\n"
    "    depth2d<float> shadow_tex,\n"
    "    texture2d<float> normal_tex,\n"
    "    texture2d<float> mr_tex,\n"
    "    texture2d<float> em_tex,\n"
    "    texture2d<float> env_tex,\n"
    "    sampler s,\n"
    "    sampler s_norm,\n"
    "    sampler s_mr,\n"
    "    sampler s_em,\n"
    "    sampler s_env,\n"
    "    constant FletchEnvShadowUniforms &env,\n"
    "    constant FletchUniforms3D &u,\n"
    "    constant FletchExt3DUniforms &ext\n"
    ") {\n"
    "    float sh = 1.0f;\n"
    "    if (env.shadow_params.x > 0.5f) {\n"
    "        bool use_csm = ext.csm_params.x > 0.5f;\n"
    "        float cam_dist = length(in.wpos - u.camera_pos.xyz);\n"
    "        bool use_c1 = use_csm && (cam_dist > ext.csm_params.y);\n"
    "        float4x4 lvp = use_c1 ? float4x4(\n"
    "            float4(ext.light_vp1[0], ext.light_vp1[1], ext.light_vp1[2], ext.light_vp1[3]),\n"
    "            float4(ext.light_vp1[4], ext.light_vp1[5], ext.light_vp1[6], ext.light_vp1[7]),\n"
    "            float4(ext.light_vp1[8], ext.light_vp1[9], ext.light_vp1[10], ext.light_vp1[11]),\n"
    "            float4(ext.light_vp1[12], ext.light_vp1[13], ext.light_vp1[14], ext.light_vp1[15])\n"
    "        ) : float4x4(\n"
    "            float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "            float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "            float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "            float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "        );\n"
    "        float4 lc = lvp * float4(in.wpos, 1.0f);\n"
    "        if (lc.w > 1e-6f) {\n"
    "            float3 ndc = lc.xyz / lc.w;\n"
    "            float ux_loc = ndc.x * 0.5f + 0.5f;\n"
    "            float uvy = 0.5f - ndc.y * 0.5f;\n"
    "            if (ndc.z >= 0.0f && ndc.z <= 1.0f && ux_loc >= 0.0f && ux_loc <= 1.0f && uvy >= 0.0f && uvy <= 1.0f) {\n"
    "                constexpr sampler sh_s(coord::normalized, address::clamp_to_edge, filter::nearest);\n"
    "                float inv_sz = env.shadow_params.w;\n"
    "                float bias = use_c1 ? ext.csm_params.w : env.shadow_params.y;\n"
    "                float sh_nl = length(in.wnrm);\n"
    "                float3 sh_n = (sh_nl > 1e-8f) ? (in.wnrm / sh_nl) : float3(0.0f, 1.0f, 0.0f);\n"
    "                float sh_ll = length(u.l0_dir_range.xyz);\n"
    "                float3 sh_l = (sh_ll > 1e-8f) ? (u.l0_dir_range.xyz / sh_ll) : float3(0.0f, 1.0f, 0.0f);\n"
    "                float sh_ndl = clamp(dot(sh_n, sh_l), 0.0f, 1.0f);\n"
    "                float slope_bias = bias * (1.0f + 2.2f * (1.0f - sh_ndl));\n"
    "                float half_tx = use_csm ? (0.25f * inv_sz) : (0.5f * inv_sz);\n"
    "                float u_min = use_csm ? (use_c1 ? (0.5f + half_tx) : half_tx) : half_tx;\n"
    "                float u_max = use_csm ? (use_c1 ? (1.0f - half_tx) : (0.5f - half_tx)) : (1.0f - half_tx);\n"
    "                float uvx = use_csm ? ((use_c1 ? 0.5f : 0.0f) + ux_loc * 0.5f) : ux_loc;\n"
    "                float u_scale = use_csm ? 0.5f : 1.0f;\n"
    "                if (ext.csm_params.z > 0.0f) {\n"
    "                    float sh_tan = min(sqrt(max(1.0f - sh_ndl * sh_ndl, 0.0f)) / max(sh_ndl, 0.22f), 3.0f);\n"
    "                    float h = fract(sin(dot(in.wpos.xyz, float3(12.9898f, 37.719f, 78.233f))) * 43758.5453f);\n"
    "                    float rot = h * 6.2831853f;\n"
    "                    float sr = ext.csm_params.z * inv_sz;\n"
    "                    float bsum = 0.0f; float bcnt = 0.0f;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        float2 off = fletch_vogel(bi, 8, rot);\n"
    "                        float sb = slope_bias + length(off) * sr * sh_tan * 1.6f;\n"
    "                        float md = shadow_tex.sample(sh_s, float2(clamp(uvx + off.x * sr * u_scale, u_min, u_max), clamp(uvy + off.y * sr, 0.0f, 1.0f)));\n"
    "                        if (ndc.z - sb > md) { bsum += md; bcnt += 1.0f; }\n"
    "                    }\n"
    "                    if (bcnt > 0.0f) {\n"
    "                        float avgb = bsum / bcnt;\n"
    "                        float pen = clamp((ndc.z - avgb) / max(avgb, 0.02f), 0.15f, 1.5f) * ext.csm_params.z * inv_sz;\n"
    "                        float occ = 0.0f;\n"
    "                        for (int pi = 0; pi < 16; pi++) {\n"
    "                            float2 off = fletch_vogel(pi, 16, rot);\n"
    "                            float sb = slope_bias + length(off) * pen * sh_tan * 1.6f;\n"
    "                            float md = shadow_tex.sample(sh_s, float2(clamp(uvx + off.x * pen * u_scale, u_min, u_max), clamp(uvy + off.y * pen, 0.0f, 1.0f)));\n"
    "                            if (ndc.z - sb > md) occ += 1.0f;\n"
    "                        }\n"
    "                        sh = 1.0f - (occ / 16.0f) * env.shadow_params.z;\n"
    "                    }\n"
    "                } else {\n"
    "                    float occ = 0.0f;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = clamp(uvx + float(dx) * inv_sz * u_scale, u_min, u_max);\n"
    "                            float md = shadow_tex.sample(sh_s, float2(su, clamp(uvy + float(dy) * inv_sz, 0.0f, 1.0f)));\n"
    "                            if (ndc.z - slope_bias > md) occ += 1.0f;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0f - (occ / 9.0f) * env.shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    bool hdr_on = (u.l3_cone.w > 0.5f);\n"
    "    float max_rgb = hdr_on ? 65504.0f : 1.0f;\n"
    "    int pbr_flags = int(u.camera_pos.w + 0.5f);\n"
    "    bool ext_on = fletch_ext_is_active(ext);\n"
    "    bool ggx_on = ext.pbr_ext.x > 0.5f || ext.pbr_ext.y > 0.0f || ext.pbr_ext.w > 0.0f || (ext.sheen_color_rough.x + ext.sheen_color_rough.y + ext.sheen_color_rough.z) > 0.0f;\n"
    "    bool lin_col = ggx_on || hdr_on;\n"
    "    if (pbr_flags != 0 || ext_on) {\n"
    "        float4 alb = tex.sample(s, in.uv);\n"
    "        float3 base_rgb = (lin_col ? fletch_srgb_to_linear3(in.base_rgb) : in.base_rgb) * alb.xyz;\n"
    "        float nlen = length(in.wnrm);\n"
    "        float3 nn = (nlen > 1e-8f) ? (in.wnrm / nlen) : float3(0.0f, 1.0f, 0.0f);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            float3 dp1 = dfdx(in.wpos);\n"
    "            float3 dp2 = dfdy(in.wpos);\n"
    "            float2 duv1 = dfdx(in.uv);\n"
    "            float2 duv2 = dfdy(in.uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            float3 t = float3(0.0f);\n"
    "            float3 b = float3(0.0f);\n"
    "            if (abs(det) > 1e-8f) {\n"
    "                float inv_d = 1.0f / det;\n"
    "                float3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                float3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8f) ? (t / tl) : float3(0.0f);\n"
    "                b = (bl > 1e-8f) ? (b / bl) : float3(0.0f);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8f || dot(b, b) <= 1e-8f) {\n"
    "                float3 up = (abs(nn.y) < 0.999f) ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            float3 nm = normal_tex.sample(s_norm, in.uv).xyz * 2.0f - 1.0f;\n"
    "            nm.xy *= u.mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8f) ? (nm / ml) : float3(0.0f, 0.0f, 1.0f);\n"
    "            float3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8f) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "        float eff_rough = clamp(u.mat_pbr.y, 0.04f, 1.0f);\n"
    "        float ao = 1.0f;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            float3 mr = mr_tex.sample(s_mr, in.uv).xyz;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0f + (mr.x - 1.0f) * clamp(u.l3_cone.z, 0.0f, 1.0f);\n"
    "            }\n"
    "            eff_rough = clamp(u.mat_pbr.y * mr.y, 0.04f, 1.0f);\n"
    "            eff_metal = clamp(u.mat_pbr.x * mr.z, 0.0f, 1.0f);\n"
    "        }\n"
    "        float sm = clamp(1.0f - eff_rough, 0.0f, 1.0f);\n"
    "        float shininess = 4.0f + 124.0f * sm * sm;\n"
    "        float diff_f = 1.0f - 0.5f * eff_metal;\n"
    "        float3 spec_tint = float3(1.0f) + (base_rgb - float3(1.0f)) * eff_metal;\n"
    "        float3 vd = u.camera_pos.xyz - in.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8f) ? (vd / vl) : float3(0.0f, 0.0f, 1.0f);\n"
    "        float3 lit = base_rgb * (u.ambient.xyz * max(u.ambient.w, 0.0f) * ao);\n"
    "        int ecnt = min(int(ext.extra_meta.x + 0.5f), 12);\n"
    "        if (ggx_on) {\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone) * sh;\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "            for (int ei = 0; ei < ecnt; ei++) {\n"
    "                lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, ext.extra_lights[ei*4], ext.extra_lights[ei*4+1], ext.extra_lights[ei*4+2], ext.extra_lights[ei*4+3]);\n"
    "            }\n"
    "        } else {\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone) * sh;\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "            for (int ei = 0; ei < ecnt; ei++) {\n"
    "                lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, ext.extra_lights[ei*4], ext.extra_lights[ei*4+1], ext.extra_lights[ei*4+2], ext.extra_lights[ei*4+3]);\n"
    "            }\n"
    "        }\n"
    "        if (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) {\n"
    "            bool use_env_tex = env.sky_zenith.w > 1.5f;\n"
    "            float3 hemi = use_env_tex ? fletch_sample_env_equirect(nn, 1.0f, env_tex, s_env, max_rgb) : fletch_eval_sky_rgb(nn, env, max_rgb);\n"
    "            float3 refl = nn * (2.0f * dot(nn, vdir)) - vdir;\n"
    "            float3 env_s = use_env_tex ? fletch_sample_env_equirect(refl, eff_rough, env_tex, s_env, max_rgb) : fletch_eval_sky_rgb(refl, env, max_rgb);\n"
    "            if (ggx_on) {\n"
    "                float ndv_i = max(dot(nn, vdir), 0.001f);\n"
    "                float f0_di = 0.04f * clamp(ext.extra_meta.y, 0.0f, 2.0f);\n"
    "                float3 f0_i = mix(float3(f0_di), base_rgb, eff_metal);\n"
    "                float om_v = 1.0f - ndv_i; float om_v2 = om_v * om_v; float sch_v = om_v2 * om_v2 * om_v;\n"
    "                float3 f_ibl = f0_i + (max(float3(sm), f0_i) - f0_i) * sch_v;\n"
    "                float3 kd_ibl = (float3(1.0f) - f_ibl) * (1.0f - eff_metal);\n"
    "                float cc_ibl = (ext.pbr_ext.y > 0.0f) ? (clamp(ext.pbr_ext.y, 0.0f, 1.0f) * (1.0f - clamp(ext.pbr_ext.z, 0.04f, 1.0f)) * (0.04f + 0.96f * sch_v) * 0.5f) : 0.0f;\n"
    "                float3 sh_c = max(ext.sheen_color_rough.xyz, 0.0f) * (1.0f - eff_metal);\n"
    "                float sh_sr = clamp(ext.sheen_color_rough.w, 0.05f, 1.0f);\n"
    "                float sh_ibl_atten = ((sh_c.x + sh_c.y + sh_c.z) > 0.0f) ? (1.0f - clamp(max(sh_c.x, max(sh_c.y, sh_c.z)), 0.0f, 1.0f) * clamp(0.05f + 0.45f * om_v * om_v + 0.20f * sh_sr, 0.0f, 0.65f)) : 1.0f;\n"
    "                float3 sh_ibl = ((sh_c.x + sh_c.y + sh_c.z) > 0.0f) ? (sh_c * ((0.15f + 0.85f * sch_v) * (0.35f + 0.65f * sh_sr) * 0.35f)) : float3(0.0f);\n"
    "                lit += ((base_rgb * kd_ibl * (0.5f * sh_ibl_atten) + sh_ibl) * hemi * ao + env_s * (f_ibl * (0.15f + 0.85f * sm * sm) + float3(cc_ibl)) * ao) * env.sky_horizon.w;\n"
    "            } else {\n"
    "                float cc_boost = (ext.pbr_ext.y > 0.0f) ? (clamp(ext.pbr_ext.y, 0.0f, 1.0f) * (1.0f - clamp(ext.pbr_ext.z, 0.04f, 1.0f)) * 0.5f) : 0.0f;\n"
    "                float sw = (0.25f + 0.75f * eff_metal) * sm + cc_boost;\n"
    "                lit += (base_rgb * hemi * 0.5f * ao + env_s * sw) * env.sky_horizon.w;\n"
    "            }\n"
    "        }\n"
    "        float3 em = (lin_col ? fletch_srgb_to_linear3(u.mat_emissive.xyz) : u.mat_emissive.xyz) * max(u.mat_pbr.w, 0.0f);\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= em_tex.sample(s_em, in.uv).xyz;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = fletch_apply_fog(lit, in.wpos, u.camera_pos.xyz, ext, env, max_rgb, lin_col);\n"
    "        float4 out_pbr = float4(clamp(lit, 0.0f, max_rgb), clamp(in.alpha * alb.w, 0.0f, 1.0f));\n"
    "        return out_pbr;\n"
    "    }\n"
    "    float3 lit = in.other + in.dir0 * sh;\n"
    "    if (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) {\n"
    "        bool use_env_tex = env.sky_zenith.w > 1.5f;\n"
    "        float nlen = length(in.wnrm);\n"
    "        float3 wn = (nlen > 1e-8f) ? (in.wnrm / nlen) : float3(0.0f, 1.0f, 0.0f);\n"
    "        float3 hemi = use_env_tex ? fletch_sample_env_equirect(wn, 1.0f, env_tex, s_env, max_rgb) : fletch_eval_sky_rgb(wn, env, max_rgb);\n"
    "        float3 vd = u.camera_pos.xyz - in.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8f) ? (vd / vl) : float3(0.0f, 0.0f, 1.0f);\n"
    "        float3 refl = wn * (2.0f * dot(wn, vdir)) - vdir;\n"
    "        float3 env_s = use_env_tex ? fletch_sample_env_equirect(refl, clamp(u.mat_pbr.y, 0.0f, 1.0f), env_tex, s_env, max_rgb) : fletch_eval_sky_rgb(refl, env, max_rgb);\n"
    "        float metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "        float smooth = clamp(1.0f - u.mat_pbr.y, 0.0f, 1.0f);\n"
    "        float spec_w = (0.25f + 0.75f * metal) * smooth;\n"
    "        float3 v_base_ibl = hdr_on ? fletch_srgb_to_linear3(in.base_rgb) : in.base_rgb;\n"
    "        lit += (v_base_ibl * hemi * 0.5f + env_s * spec_w) * env.sky_horizon.w;\n"
    "    }\n"
    "    return tex.sample(s, in.uv) * float4(clamp(lit, 0.0f, max_rgb), in.alpha);\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs_3d_opaque(\n"
    "    Varyings3D in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    depth2d<float> shadow_tex [[texture(1)]],\n"
    "    texture2d<float> normal_tex [[texture(2)]],\n"
    "    texture2d<float> mr_tex [[texture(3)]],\n"
    "    texture2d<float> em_tex [[texture(4)]],\n"
    "    texture2d<float> env_tex [[texture(5)]],\n"
    "    sampler s [[sampler(0)]],\n"
    "    sampler s_norm [[sampler(1)]],\n"
    "    sampler s_mr [[sampler(2)]],\n"
    "    sampler s_em [[sampler(3)]],\n"
    "    sampler s_env [[sampler(4)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(2)]]\n"
    ") {\n"
    "    return fletch_fs_3d_body(in, tex, shadow_tex, normal_tex, mr_tex, em_tex, env_tex, s, s_norm, s_mr, s_em, s_env, env, u, ext);\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs_3d(\n"
    "    Varyings3D in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    depth2d<float> shadow_tex [[texture(1)]],\n"
    "    texture2d<float> normal_tex [[texture(2)]],\n"
    "    texture2d<float> mr_tex [[texture(3)]],\n"
    "    texture2d<float> em_tex [[texture(4)]],\n"
    "    texture2d<float> env_tex [[texture(5)]],\n"
    "    sampler s [[sampler(0)]],\n"
    "    sampler s_norm [[sampler(1)]],\n"
    "    sampler s_mr [[sampler(2)]],\n"
    "    sampler s_em [[sampler(3)]],\n"
    "    sampler s_env [[sampler(4)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(2)]]\n"
    ") {\n"
    "    float4 out_col = fletch_fs_3d_body(in, tex, shadow_tex, normal_tex, mr_tex, em_tex, env_tex, s, s_norm, s_mr, s_em, s_env, env, u, ext);\n"
    "    if (out_col.a <= 0.0f) discard_fragment();\n"
    "    return out_col;\n"
    "}\n"
    "\n"
    "vertex float4 fletch_vs_shadow(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    float4x4 lvp = float4x4(\n"
    "        float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "        float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "        float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "        float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "    );\n"
    "    return lvp * float4(v.px, v.py, v.pz, 1.0f);\n"
    "}\n"
    "\n"
    "vertex float4 fletch_vs_shadow_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float4x4 lvp = float4x4(\n"
    "        float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "        float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "        float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "        float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "    );\n"
    "    return lvp * (mod * float4(v.px, v.py, v.pz, 1.0f));\n"
    "}\n"
    "\n"
    "vertex float4 fletch_vs_shadow_skin_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]],\n"
    "    device const FletchSkinVert *skins [[buffer(5)]],\n"
    "    constant float4 *bones [[buffer(6)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float3 lp = float3(v.px, v.py, v.pz);\n"
    "    float3 ln = float3(v.nx, v.ny, v.nz);\n"
    "    fletch_apply_skin(lp, ln, skins[vid], bones);\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float4x4 lvp = float4x4(\n"
    "        float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "        float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "        float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "        float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "    );\n"
    "    return lvp * (mod * float4(lp, 1.0f));\n"
    "}\n"
    "\n"
    "vertex VaryingsSky fletch_vs_skybox(uint vid [[vertex_id]]) {\n"
    "    float x = (vid == 1u) ? 3.0f : -1.0f;\n"
    "    float y = (vid == 2u) ? 3.0f : -1.0f;\n"
    "    VaryingsSky out;\n"
    "    out.position = float4(x, y, 1.0f, 1.0f);\n"
    "    out.ndc = float2(x, y);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs_skybox(\n"
    "    VaryingsSky in [[stage_in]],\n"
    "    constant FletchSkyboxUniforms &su [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]]\n"
    ") {\n"
    "    float4x4 inv_vp = float4x4(\n"
    "        float4(su.inv_vp[0], su.inv_vp[1], su.inv_vp[2], su.inv_vp[3]),\n"
    "        float4(su.inv_vp[4], su.inv_vp[5], su.inv_vp[6], su.inv_vp[7]),\n"
    "        float4(su.inv_vp[8], su.inv_vp[9], su.inv_vp[10], su.inv_vp[11]),\n"
    "        float4(su.inv_vp[12], su.inv_vp[13], su.inv_vp[14], su.inv_vp[15])\n"
    "    );\n"
    "    float4 far_h = inv_vp * float4(in.ndc.x, in.ndc.y, 1.0f, 1.0f);\n"
    "    float3 far_p = (abs(far_h.w) > 1e-6f) ? (far_h.xyz / far_h.w) : float3(0.0f, 1.0f, 0.0f);\n"
    "    float3 dir = far_p - su.cam_pos.xyz;\n"
    "    float sky_max = (su.cam_pos.w > 1.5f) ? 65504.0f : 1.0f;\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8f) ? (dir / dl) : float3(0.0f);\n"
    "    float eb = isfinite(su.fx_params.w) ? clamp(su.fx_params.w, -0.5f, 0.85f) : 0.0f;\n"
    "    float ey = clamp(d.y + eb, -1.0f, 1.0f);\n"
    "    float up = clamp(ey, 0.0f, 1.0f);\n"
    "    float dn = clamp(-ey, 0.0f, 1.0f);\n"
    "    float mid = 1.0f - up - dn;\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance matching eval_sky_rgb and fog.sky_blend == 1.0.\n"
    "    float3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sg = env.sun_dir_ibl.w;\n"
    "    if (sg > 0.0f) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        float3 sd_v = (sl > 1e-8f) ? (env.sun_dir_ibl.xyz / sl) : float3(0.0f, 1.0f, 0.0f);\n"
    "        float sd = max(dot(d, sd_v), 0.0f);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0f, 0.96f, 0.85f) * (g32 * sg);\n"
    "    }\n"
    "    col = clamp(col, 0.0f, sky_max);\n"
    "    float star_density = su.fx_params.x;\n"
    "    float aurora_strength = su.fx_params.y;\n"
    "    float t_sky = isfinite(su.fx_params.z) ? su.fx_params.z : 0.0f;\n"
    "    if (star_density > 0.0f && ey > -0.05f) {\n"
    "        float sd = clamp(star_density, 0.0f, 1.0f);\n"
    "        float3 p = d * 190.0f;\n"
    "        float3 cell = floor(p);\n"
    "        float3 f = p - cell - float3(0.5f);\n"
    "        float r1 = sin(cell.x * 127.1f + cell.y * 311.7f + cell.z * 74.7f) * 43758.5453f;\n"
    "        float r2 = sin(cell.x * 269.5f + cell.y * 183.3f + cell.z * 246.1f) * 43758.5453f;\n"
    "        float r3 = sin(cell.x * 113.5f + cell.y * 271.9f + cell.z * 124.6f) * 43758.5453f;\n"
    "        float h1 = r1 - floor(r1);\n"
    "        float h2 = r2 - floor(r2);\n"
    "        float h3 = r3 - floor(r3);\n"
    "        float thr = 1.0f - sd * 0.08f;\n"
    "        if (h1 > thr) {\n"
    "            float h4 = (h1 * 17.3f) - floor(h1 * 17.3f);\n"
    "            float3 ofs = (float3(h2, h3, h4) - float3(0.5f)) * 0.56f;\n"
    "            float dist = length(f - ofs);\n"
    "            float raw = clamp((0.24f - dist) / 0.20f, 0.0f, 1.0f);\n"
    "            float pin = raw * raw * (3.0f - 2.0f * raw);\n"
    "            float core = pin * pin;\n"
    "            float tw = 0.70f + 0.30f * sin(t_sky * 2.5f + h1 * 120.0f);\n"
    "            float hf = clamp((ey + 0.05f) * 4.0f, 0.0f, 1.0f);\n"
    "            float mag = (h1 - thr) / max(1.0f - thr, 0.0001f);\n"
    "            float sb = (0.35f + 1.65f * mag * mag) * core * tw * hf;\n"
    "            float3 st = mix(float3(1.0f, 0.86f, 0.68f), float3(0.76f, 0.90f, 1.08f), h2);\n"
    "            col += st * sb;\n"
    "        }\n"
    "    }\n"
    "    if (aurora_strength > 0.0f && ey > 0.02f) {\n"
    "        float ast = max(aurora_strength, 0.0f);\n"
    "        float inv_y = 1.0f / max(ey, 0.08f);\n"
    "        float px = d.x * inv_y, pz = d.z * inv_y;\n"
    "        float w1 = sin(px * 1.4f + t_sky * 0.35f + sin(pz * 0.9f - t_sky * 0.2f) * 1.2f);\n"
    "        float w2 = sin(pz * 1.8f - t_sky * 0.28f + cos(px * 1.1f + t_sky * 0.22f) * 1.1f);\n"
    "        float bw = max(0.0f, 0.5f + 0.5f * w1) * max(0.0f, 0.5f + 0.5f * w2);\n"
    "        float band = bw * bw * sqrt(bw);\n"
    "        float env_a = clamp((ey - 0.02f) * 4.0f, 0.0f, 1.0f) * clamp((1.0f - ey) * 1.8f, 0.0f, 1.0f);\n"
    "        float mk = clamp(0.5f + 0.5f * sin(px * 0.8f + pz * 0.6f + t_sky * 0.18f), 0.0f, 1.0f);\n"
    "        col += mix(su.aurora_a.xyz, su.aurora_b.xyz, mk) * (band * env_a * ast);\n"
    "    }\n"
    "    return float4(clamp(col, 0.0f, sky_max), 1.0f);\n"
    "}\n";

typedef struct FletchTexSlot {
    __strong id<MTLTexture> tex;
    uint32_t gen;
    uint32_t alive;
    uint32_t width;
    uint32_t height;
    uint8_t filter; // 0=Point, 1=Bilinear, 2=Trilinear
    uint8_t wrap;   // 0=Clamp, 1=Repeat
    uint8_t aniso;  // 0..4 => 1,2,4,8,16x
    uint8_t rt_owned;
    uint8_t is_depth;
    uint8_t is_compressed;
} FletchTexSlot;

typedef struct FletchSkinVert {
    uint8_t j0;
    uint8_t j1;
    uint8_t j2;
    uint8_t j3;
    float wx;
    float wy;
    float wz;
    float ww;
} FletchSkinVert;
_Static_assert(sizeof(FletchSkinVert) == 20u, "FletchSkinVert must be 20 bytes");

typedef struct FletchMeshSlot {
    __strong id<MTLBuffer> vbuf;
    __strong id<MTLBuffer> ibuf;
    __strong id<MTLBuffer> tbuf;
    __strong id<MTLBuffer> sbuf;
    __strong id<MTLBuffer> vbufRing[FLETCH_RING_SLOTS];
    __strong id<MTLBuffer> ibufRing[FLETCH_RING_SLOTS];
    uint64_t ringDrawnSeq[FLETCH_RING_SLOTS];
    uint32_t activeRing;
    uint32_t vertCount;
    uint32_t indexCount;
    uint32_t tangCount;
    uint32_t skinCount;
    uint32_t gen;
    uint32_t alive;
} FletchMeshSlot;

typedef struct FletchRtSlot {
    __strong id<MTLTexture> depthTex;
    __strong id<MTLTexture> msaaColorTex;
    __strong id<MTLTexture> msaaDepthTex;
    uint32_t msaaSamples;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t msaaMemoryless;
    uint8_t msaaHasDrawn;
    uint8_t pad_rt2;
    uint32_t gen;
    uint32_t alive;
    uint32_t width;
    uint32_t height;
    BOOL pendingClear;
    BOOL pendingDepthClear;
    BOOL pendingStencilClear;
    uint8_t clearStencilVal;
    MTLClearColor clearColor;
} FletchRtSlot;

typedef struct FletchShaderSlot {
    __strong id<MTLFunction> vs;
    __strong id<MTLFunction> vsQuad;
    __strong id<MTLFunction> fs;
    __strong id<MTLRenderPipelineState> pso[3][8];
    __strong id<MTLRenderPipelineState> psoMsaa[8];
    __strong id<MTLRenderPipelineState> psoMsaaHdr[8];
    __strong id<MTLRenderPipelineState> psoQuad[3][8];
    __strong id<MTLRenderPipelineState> psoQuadMsaa[8];
    __strong id<MTLRenderPipelineState> psoQuadMsaaHdr[8];
    uint32_t gen;
    uint32_t alive;
    uint8_t usesScreen;
    uint8_t usesAux;
} FletchShaderSlot;

typedef struct FletchShader3DSlot {
    __strong id<MTLFunction> vs;
    __strong id<MTLFunction> vsInst;
    __strong id<MTLFunction> vsSkinInst;
    __strong id<MTLFunction> vsShadow;
    __strong id<MTLFunction> vsShadowInst;
    __strong id<MTLFunction> vsShadowSkinInst;
    __strong id<MTLFunction> fs;
    __strong id<MTLRenderPipelineState> pso[3][7];
    __strong id<MTLRenderPipelineState> psoInst[3][7];
    __strong id<MTLRenderPipelineState> psoSkinInst[3][7];
    __strong id<MTLRenderPipelineState> psoMsaa[7];
    __strong id<MTLRenderPipelineState> psoInstMsaa[7];
    __strong id<MTLRenderPipelineState> psoSkinInstMsaa[7];
    __strong id<MTLRenderPipelineState> psoMsaaHdr[7];
    __strong id<MTLRenderPipelineState> psoInstMsaaHdr[7];
    __strong id<MTLRenderPipelineState> psoSkinInstMsaaHdr[7];
    __strong id<MTLRenderPipelineState> psoShadow;
    __strong id<MTLRenderPipelineState> psoShadowInst;
    __strong id<MTLRenderPipelineState> psoShadowSkinInst;
    uint32_t gen;
    uint32_t alive;
    uint32_t usesTangent;
} FletchShader3DSlot;

@interface FletchEpoch : NSObject {
@public
    uint64_t completed;
}
@end

@implementation FletchEpoch
@end

static void fletch_epoch_advance(FletchEpoch *ep, uint64_t seq) {
    if (ep == nil) return;
    uint64_t cur = __atomic_load_n(&ep->completed, __ATOMIC_RELAXED);
    while (seq > cur) {
        if (__atomic_compare_exchange_n(&ep->completed, &cur, seq, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
            break;
        }
    }
}

typedef struct FletchMtlEncState {
    const void *pso;
    const void *dss;
    const void *vsBuf[8];
    const void *fsBuf[8];
    size_t vsOff[8];
    size_t fsOff[8];
    const void *vsTex[12];
    const void *fsTex[16];
    const void *vsSmp[12];
    const void *fsSmp[16];
    MTLViewport vp;
    MTLScissorRect scissor;
    MTLCullMode cullMode;
    MTLWinding frontWinding;
    uint8_t hasVp;
    uint8_t hasScissor;
    uint8_t hasCull;
    uint8_t hasWinding;
} FletchMtlEncState;

#define FLETCH_MTL_COMMON_IVARS \
    id<MTLDevice> device; \
    id<MTLCommandQueue> queue; \
    MTLPixelFormat mainColorFormat; \
    BOOL supportsMsaa4; \
    id<MTLFunction> fnVs; \
    id<MTLFunction> fnFs; \
    id<MTLFunction> fnFsRestore; \
    id<MTLFunction> fnVs3d; \
    id<MTLFunction> fnVs3dInst; \
    id<MTLFunction> fnVs3dSkinInst; \
    id<MTLFunction> fnFs3d; \
    id<MTLFunction> fnFs3dOpaque; \
    id<MTLFunction> fnVsShadow; \
    id<MTLFunction> fnVsShadowInst; \
    id<MTLFunction> fnVsShadowSkinInst; \
    id<MTLFunction> fnVsSky; \
    id<MTLFunction> fnFsSky; \
    id<MTLRenderPipelineState> pipeline2d[3][8]; \
    id<MTLRenderPipelineState> pipeline3d[3][7]; \
    id<MTLRenderPipelineState> pipeline3dInst[3][7]; \
    id<MTLRenderPipelineState> pipeline3dSkinInst[3][7]; \
    id<MTLRenderPipelineState> pipeline2dMsaa[8]; \
    id<MTLRenderPipelineState> pipeline3dMsaa[7]; \
    id<MTLRenderPipelineState> pipeline3dInstMsaa[7]; \
    id<MTLRenderPipelineState> pipeline3dSkinInstMsaa[7]; \
    id<MTLRenderPipelineState> pipeline2dMsaaHdr[8]; \
    id<MTLRenderPipelineState> pipelineRestoreMsaa[2]; \
    id<MTLRenderPipelineState> pipeline3dMsaaHdr[7]; \
    id<MTLRenderPipelineState> pipeline3dInstMsaaHdr[7]; \
    id<MTLRenderPipelineState> pipeline3dSkinInstMsaaHdr[7]; \
    id<MTLRenderPipelineState> pipelineShadow; \
    id<MTLRenderPipelineState> pipelineShadowInst; \
    id<MTLRenderPipelineState> pipelineShadowSkinInst; \
    id<MTLRenderPipelineState> pipelineSkybox[3]; \
    id<MTLRenderPipelineState> pipelineSkyboxMsaa; \
    id<MTLRenderPipelineState> pipelineSkyboxMsaaHdr; \
    id<MTLSamplerState> samplers[30]; \
    id<MTLDepthStencilState> depthState2d; \
    id<MTLDepthStencilState> depthStateRestore; \
    id<MTLDepthStencilState> depthState2dStencil[5]; \
    BOOL pendingStencilClear; \
    uint8_t clearStencilVal; \
    uint32_t stencilMode; \
    uint8_t stencilRef; \
    id<MTLDepthStencilState> depthState3d; \
    id<MTLDepthStencilState> depthStates3d[3][2]; \
    id<MTLDepthStencilState> depthStateSkybox; \
    id<MTLTexture> whiteTex; \
    id<MTLTexture> screenGrabTex; \
    id<MTLTexture> dummyShadowTex; \
    id<MTLTexture> shadowTex; \
    uint32_t shadowSize; \
    BOOL shadowActive; \
    BOOL shadowPendingClear; \
    BOOL shadowCsm; \
    uint32_t shadowCascade; \
    FletchEnvShadowUniforms env3d; \
    FletchEnvShadowUniforms shadowVp1; \
    FletchExt3DUniforms ext3d; \
    BOOL customShader3dActive; \
    uint32_t customShader3dSlot; \
    uint32_t customShader3dGen; \
    uint32_t customAuxSlot[8]; \
    uint32_t customAuxGen[8]; \
    uint32_t shader2dAuxSlot[4]; \
    uint32_t shader2dAuxGen[4]; \
    uint32_t customSceneDepthSlot; \
    uint32_t customSceneDepthGen; \
    FletchShader3DScene customScene3d; \
    uint8_t customParams3d[1024]; \
    uint32_t pbrNormalSlot; \
    uint32_t pbrNormalGen; \
    uint32_t pbrMrSlot; \
    uint32_t pbrMrGen; \
    uint32_t pbrEmSlot; \
    uint32_t pbrEmGen; \
    uint32_t envMapSlot; \
    uint32_t envMapGen; \
    id<MTLSamplerState> envSampler; \
    id<MTLRenderCommandEncoder> activeEnc; \
    id<MTLTexture> activeEncColor; \
    id<MTLTexture> activeEncDepth; \
    BOOL activeEncIsShadow; \
    uint32_t frameEncoderCount; \
    uint32_t lastFrameEncoderCount; \
    id<MTLTexture> offscreenTex; \
    id<MTLTexture> depthTex; \
    id<MTLCommandBuffer> currentCmdBuf; \
    id<MTLCommandBuffer> lastSubmittedCmdBuf; \
    id hapticEnginesL[4]; \
    id hapticEnginesR[4]; \
    id hapticPlayersL[4]; \
    id hapticPlayersR[4]; \
    id hapticControllers[4]; \
    BOOL hapticUsingDefault[4]; \
    id<CAMetalDrawable> currentDrawable; \
    dispatch_semaphore_t frameSem; \
    uint32_t ringIndex; \
    FletchEpoch *epochObj; \
    uint64_t frameSeq; \
    \
    \
    id<MTLBuffer> vbuf[FLETCH_RING_SLOTS]; \
    uint8_t *vbufPtr[FLETCH_RING_SLOTS]; \
    size_t vbufCap[FLETCH_RING_SLOTS]; \
    size_t vbufOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> ibuf[FLETCH_RING_SLOTS]; \
    uint8_t *ibufPtr[FLETCH_RING_SLOTS]; \
    size_t ibufCap[FLETCH_RING_SLOTS]; \
    size_t ibufOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> vbuf3d[FLETCH_RING_SLOTS]; \
    size_t vbuf3dCap[FLETCH_RING_SLOTS]; \
    size_t vbuf3dOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> ibuf3d[FLETCH_RING_SLOTS]; \
    size_t ibuf3dCap[FLETCH_RING_SLOTS]; \
    size_t ibuf3dOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> instBuf[FLETCH_RING_SLOTS]; \
    size_t instBufCap[FLETCH_RING_SLOTS]; \
    size_t instBufOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> ubuf[FLETCH_RING_SLOTS]; \
    uint8_t *ubufPtr[FLETCH_RING_SLOTS]; \
    size_t ubufCap[FLETCH_RING_SLOTS]; \
    size_t ubufOff[FLETCH_RING_SLOTS]; \
    size_t env3dRingOff; \
    size_t ext3dRingOff; \
    uint8_t env3dRingMode; \
    uint8_t env3dRingValid; \
    uint8_t ext3dRingValid; \
    uint32_t ext3dRingW; \
    uint32_t ext3dRingH; \
    uint32_t pendingSkinTail; \
    FletchMtlEncState encState; \
    \
    size_t stagedVStart; \
    size_t stagedIStart; \
    uint32_t stagedVertCount; \
    uint32_t stagedIndexCount; \
    FletchDrawCmd *stagedCmds; \
    size_t stagedCmdLen; \
    size_t stagedCmdCap; \
    \
    BOOL cam2dActive; \
    float cam2dTargetX; \
    float cam2dTargetY; \
    float cam2dOffsetX; \
    float cam2dOffsetY; \
    float cam2dZoom; \
    float cam2dSin; \
    float cam2dCos; \
    \
    FletchTexSlot *texSlots; \
    size_t texLen; \
    size_t texCap; \
    uint32_t *texFree; \
    size_t texFreeLen; \
    size_t texFreeCap; \
    \
    FletchMeshSlot *meshSlots; \
    size_t meshLen; \
    size_t meshCap; \
    uint32_t *meshFree; \
    size_t meshFreeLen; \
    size_t meshFreeCap; \
    \
    FletchRtSlot *rtSlots; \
    size_t rtLen; \
    size_t rtCap; \
    uint32_t *rtFree; \
    size_t rtFreeLen; \
    size_t rtFreeCap; \
    int32_t rtStack[4]; \
    int32_t rtDepth; \
    \
    FletchShaderSlot *shaderSlots; \
    size_t shaderLen; \
    size_t shaderCap; \
    uint32_t *shaderFree; \
    size_t shaderFreeLen; \
    size_t shaderFreeCap; \
    \
    FletchShader3DSlot *shader3dSlots; \
    size_t shader3dLen; \
    size_t shader3dCap; \
    uint32_t *shader3dFree; \
    size_t shader3dFreeLen; \
    size_t shader3dFreeCap; \
    \
    float *pendingTangs; \
    size_t pendingTangCount; \
    size_t pendingTangCap; \
    id<MTLBuffer> fallbackTangBuf; \
    size_t fallbackTangCount; \
    id<MTLBuffer> tbuf3d[FLETCH_RING_SLOTS]; \
    size_t tbuf3dCap[FLETCH_RING_SLOTS]; \
    size_t tbuf3dOff[FLETCH_RING_SLOTS]; \
    float pendingSkinBones[1024]; \
    uint32_t pendingSkinCount; \
    id<MTLBuffer> skinBoneBuf[FLETCH_RING_SLOTS]; \
    size_t skinBoneCap[FLETCH_RING_SLOTS]; \
    size_t skinBoneOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> texStageBuf[FLETCH_RING_SLOTS]; \
    uint8_t *texStagePtr[FLETCH_RING_SLOTS]; \
    size_t texStageCap[FLETCH_RING_SLOTS]; \
    size_t texStageOff[FLETCH_RING_SLOTS]; \
    id<MTLBuffer> quadBuf[FLETCH_RING_SLOTS]; \
    size_t quadBufCap[FLETCH_RING_SLOTS]; \
    size_t quadBufOff[FLETCH_RING_SLOTS];

#elif defined(FLETCH_MTL_IMPL_INIT)

static BOOL init_metal_common(FLETCH_MTL_CTX *ctx, MTLPixelFormat colorFormat) {
    id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
    if (dev == nil) {
        return NO;
    }
    id<MTLCommandQueue> q = [dev newCommandQueue];
    if (q == nil) {
        return NO;
    }
    NSError *err = nil;
    NSString *src = [NSString stringWithUTF8String:kFletchMetalShaderSource];
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
#if (defined(__IPHONE_18_0) || defined(__MAC_15_0))
    if (@available(iOS 18.0, macOS 15.0, *)) {
        opts.mathMode = MTLMathModeSafe;
    } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
    }
#else
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
#endif
    id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
    if (lib == nil) {
        NSLog(@"fletch_metal: builtin MSL library compile failed: %@", err.localizedDescription);
        return NO;
    }
    id<MTLFunction> vs = [lib newFunctionWithName:@"fletch_vs"];
    id<MTLFunction> vs3d = [lib newFunctionWithName:@"fletch_vs_3d_env"];
    id<MTLFunction> vs3dInst = [lib newFunctionWithName:@"fletch_vs_3d_inst"];
    id<MTLFunction> vs3dSkinInst = [lib newFunctionWithName:@"fletch_vs_3d_skin_inst"];
    id<MTLFunction> vsShadow = [lib newFunctionWithName:@"fletch_vs_shadow"];
    id<MTLFunction> vsShadowInst = [lib newFunctionWithName:@"fletch_vs_shadow_inst"];
    id<MTLFunction> vsShadowSkinInst = [lib newFunctionWithName:@"fletch_vs_shadow_skin_inst"];
    id<MTLFunction> vsSky = [lib newFunctionWithName:@"fletch_vs_skybox"];
    id<MTLFunction> fs = [lib newFunctionWithName:@"fletch_fs"];
    id<MTLFunction> fsRestore = [lib newFunctionWithName:@"fletch_fs_msaa_restore"];
    id<MTLFunction> fs3d = [lib newFunctionWithName:@"fletch_fs_3d"];
    id<MTLFunction> fs3dOpaque = [lib newFunctionWithName:@"fletch_fs_3d_opaque"];
    id<MTLFunction> fsSky = [lib newFunctionWithName:@"fletch_fs_skybox"];
    if (vs == nil || vs3d == nil || vs3dInst == nil || vs3dSkinInst == nil || vsShadow == nil || vsShadowInst == nil ||
        vsShadowSkinInst == nil || vsSky == nil || fs == nil || fsRestore == nil || fs3d == nil || fs3dOpaque == nil || fsSky == nil) {
        NSLog(@"fletch_metal: builtin MSL missing required entry point");
        return NO;
    }

    ctx->mainColorFormat = colorFormat;
    ctx->supportsMsaa4 = [dev supportsTextureSampleCount:4];
    ctx->fnVs = vs;
    ctx->fnFs = fs;
    ctx->fnFsRestore = fsRestore;
    ctx->fnVs3d = vs3d;
    ctx->fnVs3dInst = vs3dInst;
    ctx->fnVs3dSkinInst = vs3dSkinInst;
    ctx->fnFs3d = fs3d;
    ctx->fnFs3dOpaque = fs3dOpaque;
    ctx->fnVsShadow = vsShadow;
    ctx->fnVsShadowInst = vsShadowInst;
    ctx->fnVsShadowSkinInst = vsShadowSkinInst;
    ctx->fnVsSky = vsSky;
    ctx->fnFsSky = fsSky;

    const NSUInteger anisoVals[5] = { 1u, 2u, 4u, 8u, 16u };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ai = 0u; ai < 5u; ai++) {
                MTLSamplerDescriptor *sd = [[MTLSamplerDescriptor alloc] init];
                sd.minFilter = (fi >= 1u) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
                sd.magFilter = (fi >= 1u) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
                sd.mipFilter = (fi == 2u || (fi > 0u && ai > 0u)) ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNotMipmapped;
                sd.sAddressMode = (wi == 1u) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
                sd.tAddressMode = (wi == 1u) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
                sd.maxAnisotropy = (fi > 0u) ? anisoVals[ai] : 1u;
                sd.normalizedCoordinates = YES;
                uint32_t si = fi * 10u + wi * 5u + ai;
                ctx->samplers[si] = [dev newSamplerStateWithDescriptor:sd];
                if (ctx->samplers[si] == nil) {
                    return NO;
                }
            }
        }
    }
    MTLSamplerDescriptor *esd = [[MTLSamplerDescriptor alloc] init];
    esd.minFilter = MTLSamplerMinMagFilterLinear;
    esd.magFilter = MTLSamplerMinMagFilterLinear;
    esd.mipFilter = MTLSamplerMipFilterLinear;
    esd.sAddressMode = MTLSamplerAddressModeRepeat;
    esd.tAddressMode = MTLSamplerAddressModeClampToEdge;
    esd.normalizedCoordinates = YES;
    ctx->envSampler = [dev newSamplerStateWithDescriptor:esd];
    if (ctx->envSampler == nil) {
        return NO;
    }

    MTLDepthStencilDescriptor *ds2 = [[MTLDepthStencilDescriptor alloc] init];
    ds2.depthCompareFunction = MTLCompareFunctionAlways;
    ds2.depthWriteEnabled = NO;
    id<MTLDepthStencilState> dss2 = [dev newDepthStencilStateWithDescriptor:ds2];
    MTLDepthStencilDescriptor *dsr = [[MTLDepthStencilDescriptor alloc] init];
    dsr.depthCompareFunction = MTLCompareFunctionAlways;
    dsr.depthWriteEnabled = YES;
    ctx->depthStateRestore = [dev newDepthStencilStateWithDescriptor:dsr];
    if (ctx->depthStateRestore == nil) return NO;

    const MTLCompareFunction cmpFns[3] = {
        MTLCompareFunctionLess,
        MTLCompareFunctionLessEqual,
        MTLCompareFunctionAlways,
    };
    for (uint32_t dt = 0u; dt < 3u; dt++) {
        for (uint32_t dw = 0u; dw < 2u; dw++) {
            MTLDepthStencilDescriptor *ds = [[MTLDepthStencilDescriptor alloc] init];
            ds.depthCompareFunction = cmpFns[dt];
            ds.depthWriteEnabled = (dw != 0u) ? YES : NO;
            ctx->depthStates3d[dt][dw] = [dev newDepthStencilStateWithDescriptor:ds];
            if (ctx->depthStates3d[dt][dw] == nil) return NO;
        }
    }
    id<MTLDepthStencilState> dss3 = ctx->depthStates3d[0][1];

    MTLDepthStencilDescriptor *dsskyd = [[MTLDepthStencilDescriptor alloc] init];
    dsskyd.depthCompareFunction = MTLCompareFunctionLessEqual;
    dsskyd.depthWriteEnabled = NO;
    id<MTLDepthStencilState> dssSky = [dev newDepthStencilStateWithDescriptor:dsskyd];
    if (dss2 == nil || dss3 == nil || dssSky == nil) {
        return NO;
    }

    MTLTextureDescriptor *dsh =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                         width:1
                                                        height:1
                                                     mipmapped:NO];
    dsh.storageMode = MTLStorageModePrivate;
    dsh.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    id<MTLTexture> dst = [dev newTextureWithDescriptor:dsh];
    if (dst == nil) return NO;
    id<MTLCommandBuffer> initCb = [q commandBuffer];
    MTLRenderPassDescriptor *initRp = [MTLRenderPassDescriptor renderPassDescriptor];
    initRp.depthAttachment.texture = dst;
    initRp.depthAttachment.loadAction = MTLLoadActionClear;
    initRp.depthAttachment.storeAction = MTLStoreActionStore;
    initRp.depthAttachment.clearDepth = 1.0;
    id<MTLRenderCommandEncoder> initEnc = initCb != nil ? [initCb renderCommandEncoderWithDescriptor:initRp] : nil;
    if (initCb == nil || initEnc == nil) return NO;
    [initEnc endEncoding];
    [initCb commit];
    [initCb waitUntilCompleted];

    MTLTextureDescriptor *wdesc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                         width:1
                                                        height:1
                                                     mipmapped:NO];
    wdesc.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> wt = [dev newTextureWithDescriptor:wdesc];
    if (wt == nil) {
        return NO;
    }
    uint8_t whitePx[4] = {255u, 255u, 255u, 255u};
    [wt replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:whitePx bytesPerRow:4];

    ctx->device = dev;
    ctx->queue = q;
    ctx->depthState2d = dss2;
    ctx->depthState2dStencil[0] = dss2;
    const MTLCompareFunction stCmps[4] = {
        MTLCompareFunctionAlways,   // 1: MaskWrite
        MTLCompareFunctionEqual,    // 2: TestEq
        MTLCompareFunctionNotEqual, // 3: TestNeq
        MTLCompareFunctionNotEqual, // 4: TestNeqWrite
    };
    const MTLStencilOperation stPass[4] = {
        MTLStencilOperationReplace,
        MTLStencilOperationKeep,
        MTLStencilOperationKeep,
        MTLStencilOperationReplace,
    };
    const uint32_t stWriteMasks[4] = { 0xFFu, 0x00u, 0x00u, 0xFFu };
    for (int sm = 0; sm < 4; sm++) {
        MTLStencilDescriptor *sd = [[MTLStencilDescriptor alloc] init];
        sd.stencilCompareFunction = stCmps[sm];
        sd.stencilFailureOperation = MTLStencilOperationKeep;
        sd.depthFailureOperation = MTLStencilOperationKeep;
        sd.depthStencilPassOperation = stPass[sm];
        sd.readMask = 0xFFu;
        sd.writeMask = stWriteMasks[sm];
        MTLDepthStencilDescriptor *dsd = [[MTLDepthStencilDescriptor alloc] init];
        dsd.depthCompareFunction = MTLCompareFunctionAlways;
        dsd.depthWriteEnabled = NO;
        dsd.frontFaceStencil = sd;
        dsd.backFaceStencil = sd;
        ctx->depthState2dStencil[sm + 1] = [dev newDepthStencilStateWithDescriptor:dsd];
        if (ctx->depthState2dStencil[sm + 1] == nil) return NO;
    }
    ctx->stencilMode = 0u;
    ctx->stencilRef = 0u;
    ctx->pendingStencilClear = YES;
    ctx->clearStencilVal = 0u;
    for (size_t bi = 0u; bi < 64u; bi++) {
        ctx->pendingSkinBones[bi * 16u + 0u] = 1.0f;
        ctx->pendingSkinBones[bi * 16u + 5u] = 1.0f;
        ctx->pendingSkinBones[bi * 16u + 10u] = 1.0f;
        ctx->pendingSkinBones[bi * 16u + 15u] = 1.0f;
    }
    ctx->pendingSkinTail = 0u;
    ctx->depthState3d = dss3;
    ctx->depthStateSkybox = dssSky;
    ctx->whiteTex = wt;
    ctx->dummyShadowTex = dst;
    memset(&ctx->env3d, 0, sizeof(ctx->env3d));
    ctx->frameSem = dispatch_semaphore_create(FLETCH_RING_SLOTS);
    if (ctx->frameSem == nil) {
        return NO;
    }
    ctx->ringIndex = 0u;
    ctx->epochObj = [[FletchEpoch alloc] init];
    ctx->epochObj->completed = 0u;
    ctx->frameSeq = 1u;
    ctx->clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 1.0);
    ctx->blendMode = 0u;
    ctx->depthTest3d = 0u;
    ctx->depthWrite3d = 1u;
    ctx->cullMode3d = 0u;
    ctx->blendMode3d = 0u;
    ctx->scissorEnabled = NO;
    ctx->rtDepth = 0;
    ctx->texCap = FLETCH_TEX_INIT_CAP;
    ctx->texSlots = calloc(ctx->texCap, sizeof(FletchTexSlot));
    ctx->texFreeCap = FLETCH_TEX_INIT_CAP;
    ctx->texFree = calloc(ctx->texFreeCap, sizeof(uint32_t));
    ctx->rtCap = 16u;
    ctx->rtSlots = calloc(ctx->rtCap, sizeof(FletchRtSlot));
    ctx->rtFreeCap = 16u;
    ctx->rtFree = calloc(ctx->rtFreeCap, sizeof(uint32_t));
    ctx->shaderCap = 16u;
    ctx->shaderSlots = calloc(ctx->shaderCap, sizeof(FletchShaderSlot));
    ctx->shaderFreeCap = 16u;
    ctx->shaderFree = calloc(ctx->shaderFreeCap, sizeof(uint32_t));
    ctx->shader3dCap = 16u;
    ctx->shader3dSlots = calloc(ctx->shader3dCap, sizeof(FletchShader3DSlot));
    ctx->shader3dFreeCap = 16u;
    ctx->shader3dFree = calloc(ctx->shader3dFreeCap, sizeof(uint32_t));
    ctx->ext3d.pbr_ext[2] = 0.2f;
    ctx->ext3d.extra_meta[1] = 1.0f;
    ctx->ext3d.fog_height[2] = 1.0f;
    ctx->ext3d.sheen_color_rough[3] = 0.5f;
    ctx->stagedCmdCap = 256u;
    ctx->stagedCmds = calloc(ctx->stagedCmdCap, sizeof(FletchDrawCmd));
    if (ctx->texSlots == NULL || ctx->texFree == NULL ||
        ctx->rtSlots == NULL || ctx->rtFree == NULL ||
        ctx->shaderSlots == NULL || ctx->shaderFree == NULL ||
        ctx->shader3dSlots == NULL || ctx->shader3dFree == NULL ||
        ctx->stagedCmds == NULL) {
        return NO;
    }
    return YES;
}

static id<MTLTexture> lookup_texture_and_sampler(
    FLETCH_MTL_CTX *ctx,
    uint32_t slot,
    uint32_t gen,
    id<MTLSamplerState> __autoreleasing *outSampler
) {
    if (gen == 0u || (size_t)slot >= ctx->texLen) {
        if (outSampler != NULL) *outSampler = ctx->samplers[0];
        return ctx->whiteTex;
    }
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->is_depth || s->tex == nil) {
        if (outSampler != NULL) *outSampler = ctx->samplers[0];
        return ctx->whiteTex;
    }
    if (outSampler != NULL) {
        uint32_t fi = (s->filter <= 2u) ? (uint32_t)s->filter : 1u;
        uint32_t ai = (s->aniso <= 4u) ? (uint32_t)s->aniso : 0u;
        uint32_t si = fi * 10u + (uint32_t)(s->wrap & 1u) * 5u + ai;
        *outSampler = ctx->samplers[si];
    }
    return s->tex;
}

static uint32_t active_msaa_samples(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return ctx->rtSlots[rti].msaaSamples > 1u ? ctx->rtSlots[rti].msaaSamples : 1u;
        }
    }
    return 1u;
}

static id<MTLTexture> active_target_texture(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            if (rt->msaaSamples > 1u && rt->msaaColorTex != nil) {
                return rt->msaaColorTex;
            }
            if ((size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive && ctx->texSlots[rt->tex_slot].gen == rt->tex_gen) {
                return ctx->texSlots[rt->tex_slot].tex;
            }
        }
        return nil;
    }
    if (ctx->offscreen) {
        return ctx->offscreenTex;
    }
    if (ctx->currentDrawable == nil && ctx->metalLayer != nil) {
        ctx->currentDrawable = [ctx->metalLayer nextDrawable];
    }
    return ctx->currentDrawable != nil ? ctx->currentDrawable.texture : nil;
}

static id<MTLTexture> ensure_depth_texture(FLETCH_MTL_CTX *ctx, id<MTLTexture> target) {
    if (target == nil) {
        return nil;
    }
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            return (rt->msaaSamples > 1u && rt->msaaDepthTex != nil) ? rt->msaaDepthTex : rt->depthTex;
        }
        return nil;
    }
    if (ctx->depthTex != nil &&
        ctx->depthTex.width == target.width &&
        ctx->depthTex.height == target.height) {
        return ctx->depthTex;
    }
    MTLTextureDescriptor *dd =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float_Stencil8
                                                         width:target.width
                                                        height:target.height
                                                     mipmapped:NO];
    // Default main depth/stencil to MTLStorageModePrivate so mid-frame encoder restarts preserve contents.
    dd.storageMode = MTLStorageModePrivate;
    dd.usage = MTLTextureUsageRenderTarget;
    ctx->depthTex = [ctx->device newTextureWithDescriptor:dd];
    ctx->pendingDepthClear = YES;
    ctx->pendingStencilClear = YES;
    ctx->clearStencilVal = 0u;
    return ctx->depthTex;
}

static BOOL active_is_hdr(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return ctx->rtSlots[rti].hdr != 0u;
        }
    }
    return NO;
}

static uint32_t active_format_index(FLETCH_MTL_CTX *ctx) {
    if (active_is_hdr(ctx)) {
        return 2u;
    }
    if (ctx->rtDepth > 0 || ctx->offscreen) {
        return 1u;
    }
    return 0u;
}

static float active_viewport_w(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return (float)(ctx->rtSlots[rti].width > 0u ? ctx->rtSlots[rti].width : 1u);
        }
    }
    return (float)(ctx->width > 0u ? ctx->width : 1u);
}

static float active_viewport_h(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return (float)(ctx->rtSlots[rti].height > 0u ? ctx->rtSlots[rti].height : 1u);
        }
    }
    return (float)(ctx->height > 0u ? ctx->height : 1u);
}

static float active_backing_scale(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0 || ctx->offscreen) {
        return 1.0f;
    }
    return ctx->scale > 0.0f ? ctx->scale : 1.0f;
}

static BOOL active_pending_clear(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].pendingClear;
    }
    return ctx->pendingClear;
}

static BOOL active_pending_depth_clear(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].pendingDepthClear;
    }
    return ctx->pendingDepthClear;
}

static BOOL active_pending_stencil_clear(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].pendingStencilClear;
    }
    return ctx->pendingStencilClear;
}

static BOOL msl_src_has_token(NSString *src, NSString *token) {
    if (src == nil || token == nil || token.length == 0u) return NO;
    NSUInteger len = src.length;
    NSUInteger tlen = token.length;
    NSUInteger i = 0u;
    while (i + tlen <= len) {
        unichar c = [src characterAtIndex:i];
        if (c == '/' && i + 1u < len) {
            unichar n = [src characterAtIndex:i + 1u];
            if (n == '/') {
                i += 2u;
                while (i < len && [src characterAtIndex:i] != '\n') i++;
                continue;
            }
            if (n == '*') {
                i += 2u;
                while (i + 1u < len && !([src characterAtIndex:i] == '*' && [src characterAtIndex:i + 1u] == '/')) i++;
                i = (i + 1u < len) ? i + 2u : len;
                continue;
            }
        }
        if (c == '"') {
            i++;
            while (i < len) {
                unichar q = [src characterAtIndex:i++];
                if (q == '\\' && i < len) { i++; continue; }
                if (q == '"') break;
            }
            continue;
        }
        if (c == [token characterAtIndex:0u] &&
            [src compare:token options:0 range:NSMakeRange(i, tlen)] == NSOrderedSame) {
            return YES;
        }
        i++;
    }
    return NO;
}

static uint32_t active_clear_stencil(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        return (uint32_t)ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].clearStencilVal;
    }
    return (uint32_t)ctx->clearStencilVal;
}

static MTLClearColor active_clear_color(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].clearColor;
    }
    return ctx->clearColor;
}

static void mark_active_cleared(FLETCH_MTL_CTX *ctx) {
    if (ctx->rtDepth > 0) {
        FletchRtSlot *rt = &ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]];
        rt->pendingClear = NO;
        rt->pendingDepthClear = NO;
        rt->pendingStencilClear = NO;
    } else {
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->pendingStencilClear = NO;
    }
    ctx->hasSubmitted = YES;
}

static BOOL is_active_rt_tex_slot(FLETCH_MTL_CTX *ctx, uint32_t slot, uint32_t gen) {
    if (gen == 0u || ctx->rtDepth <= 0) return NO;
    int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
    if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
        FletchRtSlot *rt = &ctx->rtSlots[rti];
        if (rt->tex_slot == slot && rt->tex_gen == gen) return YES;
        if (rt->depth_tex_slot == slot && rt->depth_tex_gen == gen) return YES;
    }
    return NO;
}

static BOOL apply_scissor_rect(
    FLETCH_MTL_CTX *ctx,
    id<MTLRenderCommandEncoder> enc,
    id<MTLTexture> target,
    BOOL hasExtra,
    int32_t ex,
    int32_t ey,
    int32_t ew,
    int32_t eh
) {
    int64_t tw = (int64_t)target.width;
    int64_t th = (int64_t)target.height;
    int64_t x0 = 0;
    int64_t y0 = 0;
    int64_t x1 = tw;
    int64_t y1 = th;
    float s = active_backing_scale(ctx);
    if (ctx->scissorEnabled) {
        int64_t sx0 = (int64_t)((double)ctx->scissorX * (double)s);
        int64_t sy0 = (int64_t)((double)ctx->scissorY * (double)s);
        int64_t sx1 = (int64_t)(((double)ctx->scissorX + (double)ctx->scissorW) * (double)s);
        int64_t sy1 = (int64_t)(((double)ctx->scissorY + (double)ctx->scissorH) * (double)s);
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (hasExtra) {
        int64_t dx0 = (int64_t)((double)ex * (double)s);
        int64_t dy0 = (int64_t)((double)ey * (double)s);
        int64_t dx1 = (int64_t)(((double)ex + (double)ew) * (double)s);
        int64_t dy1 = (int64_t)(((double)ey + (double)eh) * (double)s);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x0 >= x1 || y0 >= y1) {
        return NO;
    }
    MTLScissorRect sr = {
        .x = (NSUInteger)x0,
        .y = (NSUInteger)y0,
        .width = (NSUInteger)(x1 - x0),
        .height = (NSUInteger)(y1 - y0),
    };
    [enc setScissorRect:sr];
    return YES;
}

static inline void mtl_reset_enc_state(FLETCH_MTL_CTX *ctx) {
    memset(&ctx->encState, 0, sizeof(ctx->encState));
}

static inline void mtl_enc_set_pso(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, id<MTLRenderPipelineState> pso) {
    const void *p = (__bridge const void *)pso;
    if (ctx->encState.pso != p) {
        [enc setRenderPipelineState:pso];
        ctx->encState.pso = p;
    }
}

static inline void mtl_enc_set_dss(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, id<MTLDepthStencilState> dss) {
    const void *p = (__bridge const void *)dss;
    if (ctx->encState.dss != p) {
        [enc setDepthStencilState:dss];
        ctx->encState.dss = p;
    }
}

static inline void mtl_enc_set_winding(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, MTLWinding w) {
    if (!ctx->encState.hasWinding || ctx->encState.frontWinding != w) {
        [enc setFrontFacingWinding:w];
        ctx->encState.frontWinding = w;
        ctx->encState.hasWinding = 1u;
    }
}

static inline void mtl_enc_set_cull(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, MTLCullMode c) {
    if (!ctx->encState.hasCull || ctx->encState.cullMode != c) {
        [enc setCullMode:c];
        ctx->encState.cullMode = c;
        ctx->encState.hasCull = 1u;
    }
}

static inline void mtl_enc_set_vp(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, MTLViewport vp) {
    if (!ctx->encState.hasVp ||
        ctx->encState.vp.originX != vp.originX || ctx->encState.vp.originY != vp.originY ||
        ctx->encState.vp.width != vp.width || ctx->encState.vp.height != vp.height ||
        ctx->encState.vp.znear != vp.znear || ctx->encState.vp.zfar != vp.zfar) {
        [enc setViewport:vp];
        ctx->encState.vp = vp;
        ctx->encState.hasVp = 1u;
    }
}

static inline void mtl_enc_set_vs_buf(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLBuffer> buf, NSUInteger off) {
    const void *p = (__bridge const void *)buf;
    if (ctx->encState.vsBuf[idx] != p) {
        [enc setVertexBuffer:buf offset:off atIndex:idx];
        ctx->encState.vsBuf[idx] = p;
        ctx->encState.vsOff[idx] = (size_t)off;
    } else if (ctx->encState.vsOff[idx] != (size_t)off) {
        [enc setVertexBufferOffset:off atIndex:idx];
        ctx->encState.vsOff[idx] = (size_t)off;
    }
}

static inline void mtl_enc_set_fs_buf(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLBuffer> buf, NSUInteger off) {
    const void *p = (__bridge const void *)buf;
    if (ctx->encState.fsBuf[idx] != p) {
        [enc setFragmentBuffer:buf offset:off atIndex:idx];
        ctx->encState.fsBuf[idx] = p;
        ctx->encState.fsOff[idx] = (size_t)off;
    } else if (ctx->encState.fsOff[idx] != (size_t)off) {
        [enc setFragmentBufferOffset:off atIndex:idx];
        ctx->encState.fsOff[idx] = (size_t)off;
    }
}

static inline void mtl_enc_set_vs_tex(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLTexture> tex) {
    const void *p = (__bridge const void *)tex;
    if (ctx->encState.vsTex[idx] != p) {
        [enc setVertexTexture:tex atIndex:idx];
        ctx->encState.vsTex[idx] = p;
    }
}

static inline void mtl_enc_set_fs_tex(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLTexture> tex) {
    const void *p = (__bridge const void *)tex;
    if (ctx->encState.fsTex[idx] != p) {
        [enc setFragmentTexture:tex atIndex:idx];
        ctx->encState.fsTex[idx] = p;
    }
}

static inline void mtl_enc_set_vs_smp(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLSamplerState> smp) {
    const void *p = (__bridge const void *)smp;
    if (ctx->encState.vsSmp[idx] != p) {
        [enc setVertexSamplerState:smp atIndex:idx];
        ctx->encState.vsSmp[idx] = p;
    }
}

static inline void mtl_enc_set_fs_smp(FLETCH_MTL_CTX *ctx, id<MTLRenderCommandEncoder> enc, NSUInteger idx, id<MTLSamplerState> smp) {
    const void *p = (__bridge const void *)smp;
    if (ctx->encState.fsSmp[idx] != p) {
        [enc setFragmentSamplerState:smp atIndex:idx];
        ctx->encState.fsSmp[idx] = p;
    }
}

static void mtl_ensure_layer_readable(FLETCH_MTL_CTX *ctx) {
    if (!ctx->offscreen && ctx->rtDepth == 0 && ctx->metalLayer != nil && ctx->metalLayer.framebufferOnly) {
        ctx->metalLayer.framebufferOnly = NO;
        if (!ctx->hasSubmitted && ctx->currentDrawable != nil) {
            ctx->currentDrawable = nil;
        }
    }
}

static void end_active_encoder(FLETCH_MTL_CTX *ctx) {
    if (ctx->activeEnc != nil) {
        [ctx->activeEnc endEncoding];
        ctx->activeEnc = nil;
    }
    ctx->activeEncColor = nil;
    ctx->activeEncDepth = nil;
    ctx->activeEncIsShadow = NO;
    mtl_reset_enc_state(ctx);
}

static void configure_msaa_resolve_pass(
    FLETCH_MTL_CTX *ctx,
    MTLRenderPassDescriptor *rp,
    BOOL clearColor,
    BOOL clearDepth,
    BOOL clearStencil
) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            if (rt->msaaSamples > 1u && rt->msaaColorTex != nil) {
                id<MTLTexture> resolveTex = ((size_t)rt->tex_slot < ctx->texLen &&
                                             ctx->texSlots[rt->tex_slot].alive &&
                                             ctx->texSlots[rt->tex_slot].gen == rt->tex_gen)
                                                ? ctx->texSlots[rt->tex_slot].tex
                                                : nil;
                rp.colorAttachments[0].resolveTexture = resolveTex;
                if (rt->msaaDepthTex != nil && rt->depthTex != nil) {
                    rp.depthAttachment.resolveTexture = rt->depthTex;
                    rp.depthAttachment.depthResolveFilter = MTLMultisampleDepthResolveFilterSample0;
                }
                if (rt->msaaMemoryless) {
                    rp.colorAttachments[0].loadAction = clearColor ? MTLLoadActionClear : MTLLoadActionDontCare;
                    rp.colorAttachments[0].storeAction = (resolveTex != nil) ? MTLStoreActionMultisampleResolve : MTLStoreActionDontCare;
                    rp.depthAttachment.loadAction = clearDepth ? MTLLoadActionClear : MTLLoadActionDontCare;
                    rp.depthAttachment.storeAction = (rt->depthTex != nil) ? MTLStoreActionMultisampleResolve : MTLStoreActionDontCare;
                    rp.stencilAttachment.loadAction = clearStencil ? MTLLoadActionClear : MTLLoadActionDontCare;
                    rp.stencilAttachment.storeAction = MTLStoreActionDontCare;
                } else {
                    rp.colorAttachments[0].loadAction = clearColor ? MTLLoadActionClear : MTLLoadActionLoad;
                    rp.colorAttachments[0].storeAction = (resolveTex != nil) ? MTLStoreActionStoreAndMultisampleResolve : MTLStoreActionStore;
                    rp.depthAttachment.loadAction = clearDepth ? MTLLoadActionClear : MTLLoadActionLoad;
                    rp.depthAttachment.storeAction = (rt->depthTex != nil) ? MTLStoreActionStoreAndMultisampleResolve : MTLStoreActionStore;
                    rp.stencilAttachment.loadAction = clearStencil ? MTLLoadActionClear : MTLLoadActionLoad;
                    rp.stencilAttachment.storeAction = MTLStoreActionStore;
                }
                return;
            }
        }
    }
    rp.colorAttachments[0].loadAction = clearColor ? MTLLoadActionClear : MTLLoadActionLoad;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rp.depthAttachment.loadAction = clearDepth ? MTLLoadActionClear : MTLLoadActionLoad;
    rp.depthAttachment.storeAction = MTLStoreActionStore;
    rp.stencilAttachment.loadAction = clearStencil ? MTLLoadActionClear : MTLLoadActionLoad;
    rp.stencilAttachment.storeAction = MTLStoreActionStore;
}

static id<MTLRenderPipelineState> get_builtin_2d_pso(FLETCH_MTL_CTX *ctx, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr);
static id<MTLRenderPipelineState> build_render_pso(FLETCH_MTL_CTX *ctx, id<MTLFunction> vsFn, id<MTLFunction> fsFn, MTLPixelFormat colorFmt, uint32_t bi, uint32_t sampleCount, BOOL hasBlend, const char *label);

static BOOL promote_active_rt_msaa_to_private(FLETCH_MTL_CTX *ctx, FletchRtSlot *rt, BOOL needRestore) {
    if (ctx == NULL || rt == NULL || !rt->msaaMemoryless || rt->msaaSamples <= 1u || rt->width == 0u || rt->height == 0u) {
        return YES;
    }
    MTLPixelFormat colorFmt = rt->hdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
    MTLTextureDescriptor *mc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
                                                         width:rt->width
                                                        height:rt->height
                                                     mipmapped:NO];
    mc.textureType = MTLTextureType2DMultisample;
    mc.sampleCount = rt->msaaSamples;
    mc.storageMode = MTLStorageModePrivate;
    mc.usage = MTLTextureUsageRenderTarget;
    id<MTLTexture> privColor = [ctx->device newTextureWithDescriptor:mc];

    MTLTextureDescriptor *md =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float_Stencil8
                                                         width:rt->width
                                                        height:rt->height
                                                     mipmapped:NO];
    md.textureType = MTLTextureType2DMultisample;
    md.sampleCount = rt->msaaSamples;
    md.storageMode = MTLStorageModePrivate;
    md.usage = MTLTextureUsageRenderTarget;
    id<MTLTexture> privDepth = [ctx->device newTextureWithDescriptor:md];
    if (privColor == nil || privDepth == nil) {
        return NO;
    }
    id<MTLTexture> resolveTex = ((size_t)rt->tex_slot < ctx->texLen &&
                                 ctx->texSlots[rt->tex_slot].alive &&
                                 ctx->texSlots[rt->tex_slot].gen == rt->tex_gen)
                                    ? ctx->texSlots[rt->tex_slot].tex
                                    : nil;
    if (!needRestore || resolveTex == nil || ctx->currentCmdBuf == nil) {
        rt->msaaColorTex = privColor;
        rt->msaaDepthTex = privDepth;
        rt->msaaMemoryless = 0u;
        return YES;
    }
    // Metal forbids blit copies across sample counts (1x -> 4x), so restore color (and resolved depth when available)
    // via a fullscreen quad. Acquire pipeline + encoder before swapping handles so failure leaves the active RT intact.
    BOOL restoreDepth = (rt->depthTex != nil && ctx->fnFsRestore != nil && ctx->depthStateRestore != nil);
    id<MTLRenderPipelineState> rpso = nil;
    if (restoreDepth) {
        int hi = rt->hdr ? 1 : 0;
        if (ctx->pipelineRestoreMsaa[hi] == nil) {
            ctx->pipelineRestoreMsaa[hi] = build_render_pso(ctx, ctx->fnVs, ctx->fnFsRestore, colorFmt, 4u, rt->msaaSamples, YES, "msaa_restore");
        }
        rpso = ctx->pipelineRestoreMsaa[hi];
        if (rpso == nil) restoreDepth = NO;
    }
    if (rpso == nil) {
        rpso = get_builtin_2d_pso(ctx, active_format_index(ctx), 4u, rt->msaaSamples, rt->hdr != 0u);
    }
    if (rpso == nil) {
        return NO;
    }
    MTLRenderPassDescriptor *rrp = [MTLRenderPassDescriptor renderPassDescriptor];
    rrp.colorAttachments[0].texture = privColor;
    rrp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
    rrp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rrp.depthAttachment.texture = privDepth;
    rrp.depthAttachment.loadAction = restoreDepth ? MTLLoadActionDontCare : MTLLoadActionClear;
    rrp.depthAttachment.clearDepth = 1.0;
    rrp.depthAttachment.storeAction = MTLStoreActionStore;
    rrp.stencilAttachment.texture = privDepth;
    rrp.stencilAttachment.loadAction = MTLLoadActionClear;
    rrp.stencilAttachment.clearStencil = active_clear_stencil(ctx);
    rrp.stencilAttachment.storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> renc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rrp];
    if (renc == nil) {
        return NO;
    }
    rt->msaaColorTex = privColor;
    rt->msaaDepthTex = privDepth;
    rt->msaaMemoryless = 0u;
    float w = (float)rt->width;
    float h = (float)rt->height;
    FletchVertex2D quad[6] = {
        { 0.0f, 0.0f, 0.0f, 0.0f, 255u, 255u, 255u, 255u },
        { w,    0.0f, 1.0f, 0.0f, 255u, 255u, 255u, 255u },
        { w,    h,    1.0f, 1.0f, 255u, 255u, 255u, 255u },
        { 0.0f, 0.0f, 0.0f, 0.0f, 255u, 255u, 255u, 255u },
        { w,    h,    1.0f, 1.0f, 255u, 255u, 255u, 255u },
        { 0.0f, h,    0.0f, 1.0f, 255u, 255u, 255u, 255u },
    };
    FletchUniforms u = { .viewport_w = w, .viewport_h = h, .pad0 = 0.0f, .pad1 = 0.0f };
    MTLViewport vp = { 0.0, 0.0, (double)rt->width, (double)rt->height, 0.0, 1.0 };
    MTLScissorRect sr = { .x = 0u, .y = 0u, .width = rt->width, .height = rt->height };
    [renc setViewport:vp];
    [renc setScissorRect:sr];
    [renc setRenderPipelineState:rpso];
    [renc setDepthStencilState:(restoreDepth ? ctx->depthStateRestore : ctx->depthState2d)];
    [renc setCullMode:MTLCullModeNone];
    [renc setVertexBytes:quad length:sizeof(quad) atIndex:0];
    [renc setVertexBytes:&u length:sizeof(u) atIndex:1];
    [renc setFragmentTexture:resolveTex atIndex:0];
    if (restoreDepth) {
        [renc setFragmentTexture:rt->depthTex atIndex:1];
    }
    [renc setFragmentSamplerState:ctx->samplers[0] atIndex:0];
    [renc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
    [renc endEncoding];
    ctx->frameEncoderCount += 1u;
    return YES;
}

static id<MTLRenderCommandEncoder> acquire_render_encoder(
    FLETCH_MTL_CTX *ctx,
    id<MTLTexture> target,
    id<MTLTexture> depth,
    BOOL isShadow,
    BOOL *outCreatedBuf
) {
    if (outCreatedBuf != NULL) *outCreatedBuf = NO;
    BOOL needClear = isShadow ? ctx->shadowPendingClear : (active_pending_clear(ctx) || active_pending_depth_clear(ctx) || active_pending_stencil_clear(ctx));
    if (ctx->activeEnc != nil && !needClear &&
        ctx->activeEncIsShadow == isShadow &&
        ctx->activeEncColor == target &&
        ctx->activeEncDepth == depth) {
        return ctx->activeEnc;
    }
    end_active_encoder(ctx);
    BOOL createdBuf = NO;
    if (ctx->currentCmdBuf == nil) {
        ctx->currentCmdBuf = [ctx->queue commandBuffer];
        createdBuf = (ctx->currentCmdBuf != nil);
        if (outCreatedBuf != NULL) *outCreatedBuf = createdBuf;
    }
    if (ctx->currentCmdBuf == nil) return nil;
    if (!isShadow && ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            BOOL needRestore = (rt->msaaHasDrawn && !rt->pendingClear);
            BOOL stencilWrite = (ctx->stencilMode == 1u || ctx->stencilMode == 4u);
            if (rt->msaaSamples > 1u && rt->msaaMemoryless && rt->msaaColorTex != nil &&
                (needRestore || stencilWrite)) {
                if (!promote_active_rt_msaa_to_private(ctx, rt, needRestore)) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return nil;
                }
                target = rt->msaaColorTex;
                depth = rt->msaaDepthTex;
            }
        }
    }
    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
    if (isShadow) {
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = ctx->shadowPendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;
    } else {
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.clearDepth = 1.0;
        rp.stencilAttachment.texture = depth;
        rp.stencilAttachment.clearStencil = active_clear_stencil(ctx);
        configure_msaa_resolve_pass(ctx, rp, active_pending_clear(ctx), active_pending_depth_clear(ctx), active_pending_stencil_clear(ctx));
    }
    id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
    if (enc == nil) {
        if (createdBuf) ctx->currentCmdBuf = nil;
        return nil;
    }
    if (isShadow) {
        ctx->shadowPendingClear = NO;
    } else {
        mark_active_cleared(ctx);
        if (ctx->rtDepth > 0) {
            int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
            if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive && ctx->rtSlots[rti].msaaSamples > 1u) {
                ctx->rtSlots[rti].msaaHasDrawn = 1u;
            }
        }
    }
    ctx->activeEnc = enc;
    ctx->activeEncColor = target;
    ctx->activeEncDepth = depth;
    ctx->activeEncIsShadow = isShadow;
    mtl_reset_enc_state(ctx);
    ctx->frameEncoderCount += 1u;
    return enc;
}

static BOOL encode_empty_clear(FLETCH_MTL_CTX *ctx) {
    end_active_encoder(ctx);
    id<MTLTexture> target = active_target_texture(ctx);
    id<MTLTexture> depth = ensure_depth_texture(ctx, target);
    if (target == nil || depth == nil) {
        return NO;
    }
    BOOL createdBuf = NO;
    if (ctx->currentCmdBuf == nil) {
        ctx->currentCmdBuf = [ctx->queue commandBuffer];
        createdBuf = (ctx->currentCmdBuf != nil);
    }
    if (ctx->currentCmdBuf == nil) {
        return NO;
    }
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            BOOL needRestore = (rt->msaaHasDrawn && !rt->pendingClear);
            if (rt->msaaSamples > 1u && rt->msaaMemoryless && rt->msaaColorTex != nil &&
                (needRestore || !rt->pendingDepthClear)) {
                if (!promote_active_rt_msaa_to_private(ctx, rt, needRestore)) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return NO;
                }
                target = rt->msaaColorTex;
                depth = rt->msaaDepthTex;
            }
        }
    }
    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = target;
    rp.colorAttachments[0].clearColor = active_clear_color(ctx);
    rp.depthAttachment.texture = depth;
    rp.depthAttachment.clearDepth = 1.0;
    rp.stencilAttachment.texture = depth;
    rp.stencilAttachment.clearStencil = active_clear_stencil(ctx);
    configure_msaa_resolve_pass(ctx, rp, active_pending_clear(ctx), active_pending_depth_clear(ctx), active_pending_stencil_clear(ctx));
    id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
    if (enc == nil) {
        if (createdBuf) {
            ctx->currentCmdBuf = nil;
        }
        return NO;
    }
    [enc endEncoding];
    ctx->frameEncoderCount += 1u;
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive && ctx->rtSlots[rti].msaaSamples > 1u && ctx->rtSlots[rti].msaaMemoryless) {
            ctx->rtSlots[rti].msaaHasDrawn = 1u;
        }
    }
    mark_active_cleared(ctx);
    return YES;
}


#elif defined(FLETCH_MTL_IMPL_API)

static void sync_gpu_before_tex_mutate(FLETCH_MTL_CTX *ctx) {
    end_active_encoder(ctx);
    if (ctx->currentCmdBuf != nil) {
        [ctx->currentCmdBuf commit];
        [ctx->currentCmdBuf waitUntilCompleted];
        ctx->currentCmdBuf = nil;
    }
    if (ctx->lastSubmittedCmdBuf != nil) {
        [ctx->lastSubmittedCmdBuf waitUntilCompleted];
        ctx->lastSubmittedCmdBuf = nil;
    }
    fletch_epoch_advance(ctx->epochObj, ctx->frameSeq);
    ctx->frameSeq += 1u;
}

static MTLPixelFormat fletch_mtl_format_for_idx(FLETCH_MTL_CTX *ctx, uint32_t fi) {
    if (fi == 1u) return MTLPixelFormatRGBA8Unorm;
    if (fi == 2u) return MTLPixelFormatRGBA16Float;
    return ctx->mainColorFormat;
}

static id<MTLRenderPipelineState> build_render_pso(
    FLETCH_MTL_CTX *ctx,
    id<MTLFunction> vsFn,
    id<MTLFunction> fsFn,
    MTLPixelFormat colorFmt,
    uint32_t blendMode,
    uint32_t sampleCount,
    BOOL hasBlend,
    const char *label
) {
    if (vsFn == nil) return nil;
    MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
    desc.vertexFunction = vsFn;
    desc.fragmentFunction = fsFn;
    if (sampleCount > 1u) {
        desc.rasterSampleCount = sampleCount;
    }
    if (colorFmt != MTLPixelFormatInvalid) {
        desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float_Stencil8;
        desc.stencilAttachmentPixelFormat = MTLPixelFormatDepth32Float_Stencil8;
        MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[0];
        att.pixelFormat = colorFmt;
        if (hasBlend) {
            configure_blend(att, blendMode);
        }
    } else {
        desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    }
    NSError *err = nil;
    id<MTLRenderPipelineState> pso = [ctx->device newRenderPipelineStateWithDescriptor:desc error:&err];
    if (pso == nil) {
        NSLog(@"fletch_metal: %s PSO failed: %@", label, err.localizedDescription);
    }
    return pso;
}

static id<MTLRenderPipelineState> get_builtin_2d_pso(FLETCH_MTL_CTX *ctx, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr) {
    if (bi >= 8u) bi = 0u;
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot = useHdr ? &ctx->pipeline2dMsaaHdr[bi] : &ctx->pipeline2dMsaa[bi];
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, ctx->fnVs, ctx->fnFs, fmt, bi, 4u, YES, "builtin2d_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    if (ctx->pipeline2d[fi][bi] == nil) {
        ctx->pipeline2d[fi][bi] = build_render_pso(ctx, ctx->fnVs, ctx->fnFs, fletch_mtl_format_for_idx(ctx, fi), bi, 1u, YES, "builtin2d");
    }
    return ctx->pipeline2d[fi][bi];
}

static id<MTLRenderPipelineState> get_builtin_3d_pso(FLETCH_MTL_CTX *ctx, uint32_t kind, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr) {
    if (bi >= 7u) bi = 0u;
    id<MTLFunction> vsFn = (kind == 2u) ? ctx->fnVs3dSkinInst : ((kind == 1u) ? ctx->fnVs3dInst : ctx->fnVs3d);
    id<MTLFunction> fsFn = (bi == 4u) ? ctx->fnFs3dOpaque : ctx->fnFs3d;
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot =
            (kind == 2u) ? (useHdr ? &ctx->pipeline3dSkinInstMsaaHdr[bi] : &ctx->pipeline3dSkinInstMsaa[bi]) :
            (kind == 1u) ? (useHdr ? &ctx->pipeline3dInstMsaaHdr[bi] : &ctx->pipeline3dInstMsaa[bi]) :
                           (useHdr ? &ctx->pipeline3dMsaaHdr[bi] : &ctx->pipeline3dMsaa[bi]);
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, vsFn, fsFn, fmt, bi, 4u, YES, "builtin3d_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    __strong id<MTLRenderPipelineState> *slot =
        (kind == 2u) ? &ctx->pipeline3dSkinInst[fi][bi] :
        (kind == 1u) ? &ctx->pipeline3dInst[fi][bi] :
                       &ctx->pipeline3d[fi][bi];
    if (*slot == nil) {
        *slot = build_render_pso(ctx, vsFn, fsFn, fletch_mtl_format_for_idx(ctx, fi), bi, 1u, YES, "builtin3d");
    }
    return *slot;
}

static id<MTLRenderPipelineState> get_builtin_shadow_pso(FLETCH_MTL_CTX *ctx, uint32_t kind) {
    __strong id<MTLRenderPipelineState> *slot = (kind == 2u) ? &ctx->pipelineShadowSkinInst : ((kind == 1u) ? &ctx->pipelineShadowInst : &ctx->pipelineShadow);
    if (*slot == nil) {
        id<MTLFunction> vsFn = (kind == 2u) ? ctx->fnVsShadowSkinInst : ((kind == 1u) ? ctx->fnVsShadowInst : ctx->fnVsShadow);
        *slot = build_render_pso(ctx, vsFn, nil, MTLPixelFormatInvalid, 0u, 1u, NO, "builtin_shadow");
    }
    return *slot;
}

static id<MTLRenderPipelineState> get_builtin_skybox_pso(FLETCH_MTL_CTX *ctx, uint32_t fi, uint32_t msaa, BOOL useHdr) {
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot = useHdr ? &ctx->pipelineSkyboxMsaaHdr : &ctx->pipelineSkyboxMsaa;
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, ctx->fnVsSky, ctx->fnFsSky, fmt, 0u, 4u, NO, "builtin_skybox_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    if (ctx->pipelineSkybox[fi] == nil) {
        ctx->pipelineSkybox[fi] = build_render_pso(ctx, ctx->fnVsSky, ctx->fnFsSky, fletch_mtl_format_for_idx(ctx, fi), 0u, 1u, NO, "builtin_skybox");
    }
    return ctx->pipelineSkybox[fi];
}

static id<MTLRenderPipelineState> get_shader2d_pso(FLETCH_MTL_CTX *ctx, FletchShaderSlot *ss, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr) {
    if (bi >= 8u) bi = 0u;
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot = useHdr ? &ss->psoMsaaHdr[bi] : &ss->psoMsaa[bi];
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, ss->vs, ss->fs, fmt, bi, 4u, YES, "shader2d_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    if (ss->pso[fi][bi] == nil) {
        ss->pso[fi][bi] = build_render_pso(ctx, ss->vs, ss->fs, fletch_mtl_format_for_idx(ctx, fi), bi, 1u, YES, "shader2d");
    }
    return ss->pso[fi][bi];
}

static id<MTLRenderPipelineState> get_shader2d_quad_pso(FLETCH_MTL_CTX *ctx, FletchShaderSlot *ss, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr) {
    if (ss->vsQuad == nil) return nil;
    if (bi >= 8u) bi = 0u;
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot = useHdr ? &ss->psoQuadMsaaHdr[bi] : &ss->psoQuadMsaa[bi];
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, ss->vsQuad, ss->fs, fmt, bi, 4u, YES, "shader2d_quad_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    if (ss->psoQuad[fi][bi] == nil) {
        ss->psoQuad[fi][bi] = build_render_pso(ctx, ss->vsQuad, ss->fs, fletch_mtl_format_for_idx(ctx, fi), bi, 1u, YES, "shader2d_quad");
    }
    return ss->psoQuad[fi][bi];
}

static id<MTLRenderPipelineState> get_shader3d_pso(FLETCH_MTL_CTX *ctx, FletchShader3DSlot *cs, uint32_t kind, uint32_t fi, uint32_t bi, uint32_t msaa, BOOL useHdr) {
    if (bi >= 7u) bi = 0u;
    id<MTLFunction> vsFn = (kind == 2u) ? cs->vsSkinInst : ((kind == 1u) ? cs->vsInst : cs->vs);
    if (vsFn == nil) return nil;
    if (msaa > 1u && ctx->supportsMsaa4) {
        __strong id<MTLRenderPipelineState> *slot =
            (kind == 2u) ? (useHdr ? &cs->psoSkinInstMsaaHdr[bi] : &cs->psoSkinInstMsaa[bi]) :
            (kind == 1u) ? (useHdr ? &cs->psoInstMsaaHdr[bi] : &cs->psoInstMsaa[bi]) :
                           (useHdr ? &cs->psoMsaaHdr[bi] : &cs->psoMsaa[bi]);
        if (*slot == nil) {
            MTLPixelFormat fmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
            *slot = build_render_pso(ctx, vsFn, cs->fs, fmt, bi, 4u, YES, "shader3d_msaa");
        }
        return *slot;
    }
    if (fi > 2u) fi = 0u;
    __strong id<MTLRenderPipelineState> *slot =
        (kind == 2u) ? &cs->psoSkinInst[fi][bi] :
        (kind == 1u) ? &cs->psoInst[fi][bi] :
                       &cs->pso[fi][bi];
    if (*slot == nil) {
        *slot = build_render_pso(ctx, vsFn, cs->fs, fletch_mtl_format_for_idx(ctx, fi), bi, 1u, YES, "shader3d");
    }
    return *slot;
}

static id<MTLRenderPipelineState> get_shader3d_shadow_pso(FLETCH_MTL_CTX *ctx, FletchShader3DSlot *cs, uint32_t kind) {
    id<MTLFunction> vsFn = (kind == 2u) ? cs->vsShadowSkinInst : ((kind == 1u) ? cs->vsShadowInst : cs->vsShadow);
    if (vsFn == nil) return nil;
    __strong id<MTLRenderPipelineState> *slot = (kind == 2u) ? &cs->psoShadowSkinInst : ((kind == 1u) ? &cs->psoShadowInst : &cs->psoShadow);
    if (*slot == nil) {
        *slot = build_render_pso(ctx, vsFn, nil, MTLPixelFormatInvalid, 0u, 1u, NO, "shader3d_shadow");
    }
    return *slot;
}

static uint64_t mac_tex_create_impl(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len,
    int32_t is_srgb
) {
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) {
        return 0u;
    }
    if ((size_t)w > (SIZE_MAX / 4u) / (size_t)h) {
        return 0u;
    }
    size_t needed = (size_t)w * (size_t)h * 4u;
    if (len < needed) {
        return 0u;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        MTLPixelFormat fmt = is_srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [ctx->device newTextureWithDescriptor:td];
        if (tex == nil) {
            return 0u;
        }
        [tex replaceRegion:MTLRegionMake2D(0, 0, w, h)
               mipmapLevel:0
                 withBytes:rgba
               bytesPerRow:(size_t)w * 4u];
        return alloc_tex_slot(ctx, tex, w, h);
    }
}

uint64_t FLETCH_MTL_FN(tex_create)(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    return mac_tex_create_impl(handle, w, h, rgba, len, 0);
}

uint64_t FLETCH_MTL_FN(tex_create_srgb)(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    return mac_tex_create_impl(handle, w, h, rgba, len, 1);
}

static MTLPixelFormat metal_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return MTLPixelFormatRGBA8Unorm;
        case 1u: return MTLPixelFormatRGBA8Unorm_sRGB;
#if !FLETCH_MTL_IS_IOS && !TARGET_OS_IPHONE
        case 2u: return MTLPixelFormatBC3_RGBA;
        case 3u: return MTLPixelFormatBC3_RGBA_sRGB;
        case 4u: return MTLPixelFormatBC7_RGBAUnorm;
        case 5u: return MTLPixelFormatBC7_RGBAUnorm_sRGB;
#endif
        case 6u: return MTLPixelFormatASTC_4x4_LDR;
        case 7u: return MTLPixelFormatASTC_4x4_sRGB;
        default: return MTLPixelFormatInvalid;
    }
}

static int32_t metal_fmt_is_block(uint32_t fmt) {
    return fmt >= 2u && fmt <= 7u;
}

#if !FLETCH_MTL_IS_IOS && !TARGET_OS_IPHONE
static int32_t metal_fmt_is_bc(uint32_t fmt) {
    return fmt >= 2u && fmt <= 5u;
}
#endif

static int32_t metal_fmt_is_astc(uint32_t fmt) {
    return fmt == 6u || fmt == 7u;
}

int32_t FLETCH_MTL_FN(supports_compressed_texture)(uint64_t handle, uint32_t fmt) {
    if (handle == 0u || fmt > 7u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->device == nil) return 0;
        if (fmt <= 1u) return 1;
#if !FLETCH_MTL_IS_IOS && !TARGET_OS_IPHONE
        if (metal_fmt_is_bc(fmt)) {
            if (@available(macOS 11.0, *)) {
                return [ctx->device supportsBCTextureCompression] ? 1 : 0;
            }
            return 1;
        }
#endif
        if (metal_fmt_is_astc(fmt)) {
#if TARGET_OS_IPHONE
            return [ctx->device supportsFamily:MTLGPUFamilyApple1] ? 1 : 0;
#else
            if (@available(macOS 11.0, *)) {
                return [ctx->device supportsFamily:MTLGPUFamilyApple1] ? 1 : 0;
            }
            return 0;
#endif
        }
        return 0;
    }
}

uint64_t FLETCH_MTL_FN(tex_create_compressed)(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    uint32_t fmt,
    uint32_t mip_count,
    const uint8_t *mip_bytes,
    size_t total_len,
    const uint64_t *mip_offsets,
    size_t offsets_len,
    const uint64_t *mip_sizes,
    size_t sizes_len
) {
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 7u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    if (!FLETCH_MTL_FN(supports_compressed_texture)(handle, fmt)) return 0u;
    if (metal_fmt_is_block(fmt) && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    MTLPixelFormat mfmt = metal_compressed_fmt(fmt);
    if (mfmt == MTLPixelFormatInvalid) return 0u;
    uint32_t is_blk = (uint32_t)metal_fmt_is_block(fmt);
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t need = is_blk ? (size_t)((mw + 3u) / 4u) * (size_t)((mh + 3u) / 4u) * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mfmt
                                                             width:w
                                                            height:h
                                                         mipmapped:(mip_count > 1u ? YES : NO)];
        td.mipmapLevelCount = mip_count;
        td.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [ctx->device newTextureWithDescriptor:td];
        if (tex == nil) return 0u;
        for (uint32_t lv = 0u; lv < mip_count; lv++) {
            uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
            uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
            size_t bpr = is_blk ? (size_t)((mw + 3u) / 4u) * 16u : (size_t)mw * 4u;
            [tex replaceRegion:MTLRegionMake2D(0, 0, mw, mh)
                   mipmapLevel:lv
                     withBytes:(mip_bytes + (size_t)mip_offsets[lv])
                   bytesPerRow:bpr];
        }
        uint64_t packed = alloc_tex_slot(ctx, tex, w, h);
        if (packed != 0u && is_blk) {
            uint32_t slot = (uint32_t)(packed & 0xFFFFFFFFu);
            ctx->texSlots[slot].is_compressed = 1u;
        }
        return packed;
    }
}

static BOOL grow_ring_buffer(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t copy_len,
    size_t required_total,
    FLETCH_MTL_CTX *ctx
);

static BOOL ensure_ring_space(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t *off,
    size_t needed,
    size_t *out_offset,
    FLETCH_MTL_CTX *ctx
);

static int32_t metal_encode_tex_blit(
    FLETCH_MTL_CTX *ctx,
    id<MTLTexture> tex,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t needed
) {
    NSUInteger bpr = (NSUInteger)w * 4u;
    if (ctx->frameOpen) {
        uint32_t slot = ctx->ringIndex;
        size_t prevOff = ctx->texStageOff[slot];
        if (prevOff > SIZE_MAX - 15u) return 0;
        size_t off = (prevOff + 15u) & ~((size_t)15u);
        if (needed > SIZE_MAX - off) return 0;
        size_t total = off + needed;
        if (ctx->texStageBuf[slot] == nil || ctx->texStagePtr[slot] == NULL || total > ctx->texStageCap[slot]) {
            if (!grow_ring_buffer(ctx->device, &ctx->texStageBuf[slot], &ctx->texStagePtr[slot], &ctx->texStageCap[slot], 0u, needed, ctx)) {
                return 0;
            }
            prevOff = 0u;
            off = 0u;
            total = needed;
        }
        ctx->texStageOff[slot] = total;
        memcpy(ctx->texStagePtr[slot] + off, rgba, needed);
        end_active_encoder(ctx);
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (ctx->currentCmdBuf == nil) {
            ctx->texStageOff[slot] = prevOff;
            return 0;
        }
        id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
        if (blit == nil) {
            ctx->texStageOff[slot] = prevOff;
            return 0;
        }
        [blit copyFromBuffer:ctx->texStageBuf[slot]
                sourceOffset:off
           sourceBytesPerRow:bpr
         sourceBytesPerImage:needed
                  sourceSize:MTLSizeMake(w, h, 1)
                   toTexture:tex
            destinationSlice:0u
            destinationLevel:0u
           destinationOrigin:MTLOriginMake(x, y, 0)];
        if (tex.mipmapLevelCount > 1u) {
            [blit generateMipmapsForTexture:tex];
        }
        [blit endEncoding];
        return 1;
    }
    id<MTLBuffer> stg = [ctx->device newBufferWithBytes:rgba length:needed options:MTLResourceStorageModeShared];
    if (stg == nil) return 0;
    id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
    if (cb == nil) return 0;
    id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
    if (blit == nil) return 0;
    [blit copyFromBuffer:stg
            sourceOffset:0u
       sourceBytesPerRow:bpr
     sourceBytesPerImage:needed
              sourceSize:MTLSizeMake(w, h, 1)
               toTexture:tex
        destinationSlice:0u
        destinationLevel:0u
       destinationOrigin:MTLOriginMake(x, y, 0)];
    if (tex.mipmapLevelCount > 1u) {
        [blit generateMipmapsForTexture:tex];
    }
    [blit endEncoding];
    [cb commit];
    ctx->lastSubmittedCmdBuf = cb;
    return 1;
}

int32_t FLETCH_MTL_FN(tex_update)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *rgba,
    size_t len
) {
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned || s->is_compressed) return 0;
        size_t needed = (size_t)s->width * (size_t)s->height * 4u;
        if (len < needed) return 0;
        return metal_encode_tex_blit(ctx, s->tex, 0u, 0u, s->width, s->height, rgba, needed);
    }
}

int32_t FLETCH_MTL_FN(tex_update_rec)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned || s->is_compressed) return 0;
        if (x > s->width || w > s->width - x || y > s->height || h > s->height - y) return 0;
        size_t needed = (size_t)w * (size_t)h * 4u;
        if (len < needed) return 0;
        return metal_encode_tex_blit(ctx, s->tex, x, y, w, h, rgba, needed);
    }
}

void FLETCH_MTL_FN(tex_set_filter)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
    if (handle == 0u || gen == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->filter = (uint8_t)(filter <= 2u ? filter : 1u);
}

int32_t FLETCH_MTL_FN(tex_gen_mipmaps)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned) return 0;
        if (s->is_compressed) return (s->tex.mipmapLevelCount > 1u) ? 1 : 0;
        if (s->width <= 1u && s->height <= 1u) return 1;
        id<MTLTexture> src = s->tex;
        id<MTLTexture> target = src;
        BOOL needCopy = (src.mipmapLevelCount <= 1u);
        if (needCopy) {
            uint32_t maxDim = (s->width > s->height) ? s->width : s->height;
            NSUInteger mips = 1u;
            while (maxDim > 1u) { maxDim >>= 1u; mips += 1u; }
            MTLTextureDescriptor *md =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:src.pixelFormat
                                                                 width:s->width
                                                                height:s->height
                                                             mipmapped:YES];
            md.mipmapLevelCount = mips;
            md.storageMode = MTLStorageModePrivate;
            md.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
            target = [ctx->device newTextureWithDescriptor:md];
            if (target == nil) return 0;
        }
        if (ctx->frameOpen && !needCopy) {
            end_active_encoder(ctx);
            if (ctx->currentCmdBuf == nil) {
                ctx->currentCmdBuf = [ctx->queue commandBuffer];
            }
            if (ctx->currentCmdBuf == nil) return 0;
            id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
            if (blit == nil) return 0;
            [blit generateMipmapsForTexture:target];
            [blit endEncoding];
            return 1;
        }
        if (ctx->frameOpen && needCopy) {
            // One-time storage swap: finish pending writes before copying so
            // abort_frame/failed end_frame cannot leave s->tex uninitialized.
            sync_gpu_before_tex_mutate(ctx);
        }
        id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
        if (cb == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        if (blit == nil) return 0;
        if (needCopy) {
            [blit copyFromTexture:src
                      sourceSlice:0
                      sourceLevel:0
                     sourceOrigin:MTLOriginMake(0, 0, 0)
                       sourceSize:MTLSizeMake(s->width, s->height, 1)
                        toTexture:target
                 destinationSlice:0
                 destinationLevel:0
                destinationOrigin:MTLOriginMake(0, 0, 0)];
        }
        [blit generateMipmapsForTexture:target];
        [blit endEncoding];
        [cb commit];
        if (needCopy) {
            [cb waitUntilCompleted];
            ctx->lastSubmittedCmdBuf = nil;
            if (cb.status != MTLCommandBufferStatusCompleted) return 0;
            s->tex = target;
            return 1;
        }
        ctx->lastSubmittedCmdBuf = cb;
        return 1;
    }
}

void FLETCH_MTL_FN(tex_set_wrap)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
    if (handle == 0u || gen == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen) return;
    s->wrap = (uint8_t)(wrap & 1u);
}

static uint8_t fletch_aniso_bucket(uint32_t max_aniso) {
    if (max_aniso >= 16u) return 4u;
    if (max_aniso >= 8u) return 3u;
    if (max_aniso >= 4u) return 2u;
    if (max_aniso >= 2u) return 1u;
    return 0u;
}

void FLETCH_MTL_FN(tex_set_anisotropy)(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy) {
    if (handle == 0u || gen == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->aniso = fletch_aniso_bucket(max_anisotropy);
}

static int32_t tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned);

uint64_t FLETCH_MTL_FN(rt_create)(uint64_t handle, uint32_t w, uint32_t h) {
    return FLETCH_MTL_FN(rt_create_ex)(handle, w, h, 1u, 0);
}

uint64_t FLETCH_MTL_FN(rt_create_msaa)(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return FLETCH_MTL_FN(rt_create_ex)(handle, w, h, samples, 0);
}

uint64_t FLETCH_MTL_FN(rt_create_ex)(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        BOOL useHdr = (hdr != 0);
        MTLPixelFormat colorFmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
        uint32_t msaa = (samples >= 2u && ctx->supportsMsaa4) ? 4u : 1u;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.storageMode = MTLStorageModePrivate;
        td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> colorTex = [ctx->device newTextureWithDescriptor:td];
        if (colorTex == nil) return 0u;

        MTLTextureDescriptor *dd =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float_Stencil8
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        dd.storageMode = MTLStorageModePrivate;
        dd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> depthTex = [ctx->device newTextureWithDescriptor:dd];
        if (depthTex == nil) return 0u;

        id<MTLTexture> msaaColor = nil;
        id<MTLTexture> msaaDepth = nil;
        BOOL useMemoryless = NO;
        if (msaa > 1u) {
            if (@available(macOS 11.0, iOS 13.0, *)) {
                useMemoryless = [ctx->device supportsFamily:MTLGPUFamilyApple1];
            }
            MTLTextureDescriptor *mc =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
                                                                 width:w
                                                                height:h
                                                             mipmapped:NO];
            mc.textureType = MTLTextureType2DMultisample;
            mc.sampleCount = msaa;
            mc.storageMode = useMemoryless ? MTLStorageModeMemoryless : MTLStorageModePrivate;
            mc.usage = MTLTextureUsageRenderTarget;
            msaaColor = [ctx->device newTextureWithDescriptor:mc];

            MTLTextureDescriptor *md =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float_Stencil8
                                                                 width:w
                                                                height:h
                                                             mipmapped:NO];
            md.textureType = MTLTextureType2DMultisample;
            md.sampleCount = msaa;
            md.storageMode = useMemoryless ? MTLStorageModeMemoryless : MTLStorageModePrivate;
            md.usage = MTLTextureUsageRenderTarget;
            msaaDepth = [ctx->device newTextureWithDescriptor:md];
            if (msaaColor == nil || msaaDepth == nil) {
                msaa = 1u;
                useMemoryless = NO;
                msaaColor = nil;
                msaaDepth = nil;
            }
        }

        uint64_t packedTex = alloc_tex_slot(ctx, colorTex, w, h);
        if (packedTex == 0u) return 0u;
        uint32_t ts = (uint32_t)(packedTex & 0xFFFFFFFFu);
        uint32_t tg = (uint32_t)(packedTex >> 32);
        ctx->texSlots[ts].rt_owned = 1u;
        // LDR render targets default to Point sampling for pixel-art crispness;
        // scaled/offset FXAA passes override sampling via has_dst bit 1 (force_bilinear).
        if (useHdr) ctx->texSlots[ts].filter = 1u;

        uint64_t packedDepth = alloc_tex_slot(ctx, depthTex, w, h);
        if (packedDepth == 0u) {
            (void)tex_destroy_internal(handle, ts, tg, 1);
            return 0u;
        }
        uint32_t ds = (uint32_t)(packedDepth & 0xFFFFFFFFu);
        uint32_t dg = (uint32_t)(packedDepth >> 32);
        ctx->texSlots[ds].rt_owned = 1u;
        ctx->texSlots[ds].is_depth = 1u;
        ctx->texSlots[ds].filter = 0u;

        uint32_t rtSlot = 0u;
        uint32_t rtGen = 1u;
        if (ctx->rtFreeLen > 0u) {
            ctx->rtFreeLen -= 1u;
            rtSlot = ctx->rtFree[ctx->rtFreeLen];
            rtGen = ctx->rtSlots[rtSlot].gen;
        } else {
            if (ctx->rtLen >= ctx->rtCap) {
                size_t newCap = ctx->rtCap * 2u;
                FletchRtSlot *next = calloc(newCap, sizeof(FletchRtSlot));
                if (next == NULL) {
                    (void)tex_destroy_internal(handle, ts, tg, 1);
                    (void)tex_destroy_internal(handle, ds, dg, 1);
                    return 0u;
                }
                for (size_t i = 0; i < ctx->rtCap; i++) {
                    next[i] = ctx->rtSlots[i];
                    ctx->rtSlots[i].depthTex = nil;
                    ctx->rtSlots[i].msaaColorTex = nil;
                    ctx->rtSlots[i].msaaDepthTex = nil;
                }
                free(ctx->rtSlots);
                ctx->rtSlots = next;
                ctx->rtCap = newCap;
            }
            rtSlot = (uint32_t)ctx->rtLen;
            ctx->rtLen += 1u;
            rtGen = 1u;
        }
        ctx->rtSlots[rtSlot].depthTex = depthTex;
        ctx->rtSlots[rtSlot].msaaColorTex = msaaColor;
        ctx->rtSlots[rtSlot].msaaDepthTex = msaaDepth;
        ctx->rtSlots[rtSlot].msaaSamples = msaa;
        ctx->rtSlots[rtSlot].tex_slot = ts;
        ctx->rtSlots[rtSlot].tex_gen = tg;
        ctx->rtSlots[rtSlot].depth_tex_slot = ds;
        ctx->rtSlots[rtSlot].depth_tex_gen = dg;
        ctx->rtSlots[rtSlot].hdr = useHdr ? 1u : 0u;
        ctx->rtSlots[rtSlot].msaaMemoryless = (msaa > 1u && useMemoryless) ? 1u : 0u;
        ctx->rtSlots[rtSlot].msaaHasDrawn = 0u;
        ctx->rtSlots[rtSlot].gen = rtGen;
        ctx->rtSlots[rtSlot].alive = 1u;
        ctx->rtSlots[rtSlot].width = w;
        ctx->rtSlots[rtSlot].height = h;
        ctx->rtSlots[rtSlot].pendingClear = YES;
        ctx->rtSlots[rtSlot].pendingDepthClear = YES;
        ctx->rtSlots[rtSlot].pendingStencilClear = YES;
        ctx->rtSlots[rtSlot].clearStencilVal = 0u;
        ctx->rtSlots[rtSlot].clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 0.0);
        return ((uint64_t)rtGen << 32) | (uint64_t)rtSlot;
    }
}

uint64_t FLETCH_MTL_FN(rt_tex_packed)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0u;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return ((uint64_t)rt->tex_gen << 32) | (uint64_t)rt->tex_slot;
}

uint64_t FLETCH_MTL_FN(rt_depth_tex_packed)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0u;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return ((uint64_t)rt->depth_tex_gen << 32) | (uint64_t)rt->depth_tex_slot;
}

int32_t FLETCH_MTL_FN(rt_valid)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0;
    return (ctx->rtSlots[rt_slot].alive && ctx->rtSlots[rt_slot].gen == rt_gen) ? 1 : 0;
}

int32_t FLETCH_MTL_FN(rt_copy_depth)(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)src_slot >= ctx->rtLen || (size_t)dst_slot >= ctx->rtLen) return 0;
        FletchRtSlot *src = &ctx->rtSlots[src_slot];
        FletchRtSlot *dst = &ctx->rtSlots[dst_slot];
        if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
        if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
        for (int32_t si = 0; si < ctx->rtDepth; si++) {
            if (ctx->rtStack[si] == (int32_t)src_slot || ctx->rtStack[si] == (int32_t)dst_slot) return 0;
        }
        if (src->depthTex == nil || dst->depthTex == nil) return 0;
        if (dst->msaaSamples > 1u) return 0;
        end_active_encoder(ctx);
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        if (src->pendingDepthClear || src->pendingStencilClear) {
            BOOL copyDepthOnly = !src->pendingDepthClear;
            BOOL copyStencilOnly = !src->pendingStencilClear;
            if (copyStencilOnly && src->msaaSamples > 1u && src->msaaMemoryless) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                return 0;
            }
            BOOL needPlaneCopy = (copyDepthOnly || copyStencilOnly);
            id<MTLBuffer> stage = nil;
            size_t rowBytes = 0u;
            size_t imgBytes = 0u;
            MTLBlitOption planeOpt = MTLBlitOptionNone;
            if (needPlaneCopy) {
                if (src->depthTex.pixelFormat != MTLPixelFormatDepth32Float_Stencil8 ||
                    dst->depthTex.pixelFormat != MTLPixelFormatDepth32Float_Stencil8) {
                    if (!(copyDepthOnly &&
                          src->depthTex.pixelFormat == MTLPixelFormatDepth32Float &&
                          dst->depthTex.pixelFormat == MTLPixelFormatDepth32Float)) {
                        if (createdBuf) ctx->currentCmdBuf = nil;
                        return 0;
                    }
                    planeOpt = MTLBlitOptionNone;
                } else {
                    planeOpt = copyDepthOnly ? MTLBlitOptionDepthFromDepthStencil : MTLBlitOptionStencilFromDepthStencil;
                }
                size_t bpp = copyDepthOnly ? 4u : 1u;
                size_t rawRow = (size_t)src->width * bpp;
                if (rawRow > SIZE_MAX - 255u) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                rowBytes = (rawRow + 255u) & ~(size_t)255u;
                if (rowBytes == 0u || (size_t)src->height > SIZE_MAX / rowBytes) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                imgBytes = rowBytes * (size_t)src->height;
                stage = [ctx->device newBufferWithLength:imgBytes options:MTLResourceStorageModePrivate];
                if (stage == nil) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
            }
            MTLRenderPassDescriptor *crp = [MTLRenderPassDescriptor renderPassDescriptor];
            crp.depthAttachment.texture = dst->depthTex;
            crp.depthAttachment.loadAction = src->pendingDepthClear ? MTLLoadActionClear : MTLLoadActionDontCare;
            crp.depthAttachment.storeAction = MTLStoreActionStore;
            crp.depthAttachment.clearDepth = 1.0;
            crp.stencilAttachment.texture = dst->depthTex;
            crp.stencilAttachment.loadAction = src->pendingStencilClear ? MTLLoadActionClear : MTLLoadActionDontCare;
            crp.stencilAttachment.storeAction = MTLStoreActionStore;
            crp.stencilAttachment.clearStencil = (uint32_t)src->clearStencilVal;
            id<MTLRenderCommandEncoder> cenc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:crp];
            if (cenc == nil) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                return 0;
            }
            [cenc endEncoding];
            ctx->frameEncoderCount += 1u;
            if (needPlaneCopy) {
                id<MTLBlitCommandEncoder> dblit = [ctx->currentCmdBuf blitCommandEncoder];
                if (dblit == nil) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                [dblit copyFromTexture:src->depthTex
                           sourceSlice:0
                           sourceLevel:0
                          sourceOrigin:MTLOriginMake(0, 0, 0)
                            sourceSize:MTLSizeMake(src->width, src->height, 1)
                              toBuffer:stage
                     destinationOffset:0
                destinationBytesPerRow:rowBytes
              destinationBytesPerImage:imgBytes
                               options:planeOpt];
                [dblit copyFromBuffer:stage
                         sourceOffset:0
                    sourceBytesPerRow:rowBytes
                  sourceBytesPerImage:imgBytes
                           sourceSize:MTLSizeMake(src->width, src->height, 1)
                            toTexture:dst->depthTex
                     destinationSlice:0
                     destinationLevel:0
                    destinationOrigin:MTLOriginMake(0, 0, 0)
                              options:planeOpt];
                [dblit endEncoding];
            }
            dst->pendingDepthClear = NO;
            if (src->pendingStencilClear || src->msaaSamples <= 1u) {
                dst->pendingStencilClear = NO;
            }
            if (!ctx->frameOpen && createdBuf) {
                [ctx->currentCmdBuf commit];
                ctx->lastSubmittedCmdBuf = ctx->currentCmdBuf;
                ctx->currentCmdBuf = nil;
            }
            return 1;
        }
        if (src->msaaSamples > 1u && src->msaaMemoryless) {
            if (src->depthTex.pixelFormat == MTLPixelFormatDepth32Float_Stencil8 &&
                dst->depthTex.pixelFormat == MTLPixelFormatDepth32Float_Stencil8) {
                size_t rawRow = (size_t)src->width * 4u;
                if (rawRow > SIZE_MAX - 255u) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                size_t rowBytes = (rawRow + 255u) & ~(size_t)255u;
                if (rowBytes == 0u || (size_t)src->height > SIZE_MAX / rowBytes) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                size_t imgBytes = rowBytes * (size_t)src->height;
                id<MTLBuffer> stage = [ctx->device newBufferWithLength:imgBytes options:MTLResourceStorageModePrivate];
                if (stage == nil) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                id<MTLBlitCommandEncoder> dblit = [ctx->currentCmdBuf blitCommandEncoder];
                if (dblit == nil) {
                    if (createdBuf) ctx->currentCmdBuf = nil;
                    return 0;
                }
                [dblit copyFromTexture:src->depthTex
                           sourceSlice:0
                           sourceLevel:0
                          sourceOrigin:MTLOriginMake(0, 0, 0)
                            sourceSize:MTLSizeMake(src->width, src->height, 1)
                              toBuffer:stage
                     destinationOffset:0
                destinationBytesPerRow:rowBytes
              destinationBytesPerImage:imgBytes
                               options:MTLBlitOptionDepthFromDepthStencil];
                [dblit copyFromBuffer:stage
                         sourceOffset:0
                    sourceBytesPerRow:rowBytes
                  sourceBytesPerImage:imgBytes
                           sourceSize:MTLSizeMake(src->width, src->height, 1)
                            toTexture:dst->depthTex
                     destinationSlice:0
                     destinationLevel:0
                    destinationOrigin:MTLOriginMake(0, 0, 0)
                              options:MTLBlitOptionDepthFromDepthStencil];
                [dblit endEncoding];
                if (dst->msaaSamples <= 1u) {
                    dst->pendingDepthClear = NO;
                }
                if (!ctx->frameOpen && createdBuf) {
                    [ctx->currentCmdBuf commit];
                    ctx->lastSubmittedCmdBuf = ctx->currentCmdBuf;
                    ctx->currentCmdBuf = nil;
                }
                return 1;
            }
        }
        id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
        if (blit == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        [blit copyFromTexture:src->depthTex
                  sourceSlice:0
                  sourceLevel:0
                 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(src->width, src->height, 1)
                    toTexture:dst->depthTex
             destinationSlice:0
             destinationLevel:0
            destinationOrigin:MTLOriginMake(0, 0, 0)];
        [blit endEncoding];
        if (dst->msaaSamples <= 1u) {
            dst->pendingDepthClear = NO;
            if (src->msaaSamples <= 1u) {
                dst->pendingStencilClear = NO;
            }
        }
        if (!ctx->frameOpen && createdBuf) {
            [ctx->currentCmdBuf commit];
            ctx->lastSubmittedCmdBuf = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
        }
        return 1;
    }
}

int32_t FLETCH_MTL_FN(rt_copy_color)(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)src_slot >= ctx->rtLen || (size_t)dst_slot >= ctx->rtLen) return 0;
        FletchRtSlot *src = &ctx->rtSlots[src_slot];
        FletchRtSlot *dst = &ctx->rtSlots[dst_slot];
        if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
        if (src->hdr != dst->hdr) return 0;
        if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
        for (int32_t si = 0; si < ctx->rtDepth; si++) {
            if (ctx->rtStack[si] == (int32_t)src_slot || ctx->rtStack[si] == (int32_t)dst_slot) return 0;
        }
        if (dst->msaaSamples > 1u) return 0;
        id<MTLTexture> srcTex = ((size_t)src->tex_slot < ctx->texLen && ctx->texSlots[src->tex_slot].alive && ctx->texSlots[src->tex_slot].gen == src->tex_gen) ? ctx->texSlots[src->tex_slot].tex : nil;
        id<MTLTexture> dstTex = ((size_t)dst->tex_slot < ctx->texLen && ctx->texSlots[dst->tex_slot].alive && ctx->texSlots[dst->tex_slot].gen == dst->tex_gen) ? ctx->texSlots[dst->tex_slot].tex : nil;
        if (srcTex == nil || dstTex == nil) return 0;
        end_active_encoder(ctx);
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        if (src->pendingClear) {
            MTLRenderPassDescriptor *crp = [MTLRenderPassDescriptor renderPassDescriptor];
            crp.colorAttachments[0].texture = dstTex;
            crp.colorAttachments[0].loadAction = MTLLoadActionClear;
            crp.colorAttachments[0].storeAction = MTLStoreActionStore;
            crp.colorAttachments[0].clearColor = src->clearColor;
            id<MTLRenderCommandEncoder> cenc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:crp];
            if (cenc == nil) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                return 0;
            }
            [cenc endEncoding];
            ctx->frameEncoderCount += 1u;
            dst->pendingClear = NO;
            if (!ctx->frameOpen && createdBuf) {
                [ctx->currentCmdBuf commit];
                ctx->lastSubmittedCmdBuf = ctx->currentCmdBuf;
                ctx->currentCmdBuf = nil;
            }
            return 1;
        }
        id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
        if (blit == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        [blit copyFromTexture:srcTex
                  sourceSlice:0
                  sourceLevel:0
                 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(src->width, src->height, 1)
                    toTexture:dstTex
             destinationSlice:0
             destinationLevel:0
            destinationOrigin:MTLOriginMake(0, 0, 0)];
        [blit endEncoding];
        dst->pendingClear = NO;
        if (!ctx->frameOpen && createdBuf) {
            [ctx->currentCmdBuf commit];
            ctx->lastSubmittedCmdBuf = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
        }
        return 1;
    }
}

static id<MTLTexture> capture_screen_grab(FLETCH_MTL_CTX *ctx, id<MTLTexture> target, id<MTLTexture> depth) {
    if (target == nil) return nil;
    if (active_pending_clear(ctx)) {
        if (acquire_render_encoder(ctx, target, depth, NO, NULL) == nil) return nil;
    }
    end_active_encoder(ctx);
    id<MTLTexture> src = target;
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            if (rt->msaaSamples > 1u && (size_t)rt->tex_slot < ctx->texLen &&
                ctx->texSlots[rt->tex_slot].alive && ctx->texSlots[rt->tex_slot].gen == rt->tex_gen &&
                ctx->texSlots[rt->tex_slot].tex != nil) {
                src = ctx->texSlots[rt->tex_slot].tex;
            }
        }
    }
    if (!ctx->offscreen && ctx->rtDepth == 0 && src != nil && src == ctx->currentDrawable.texture && src.framebufferOnly) {
        mtl_ensure_layer_readable(ctx);
        return nil;
    }
    if (src == nil || src.width == 0u || src.height == 0u || src.framebufferOnly) return nil;
    if (ctx->screenGrabTex == nil ||
        ctx->screenGrabTex.width != src.width ||
        ctx->screenGrabTex.height != src.height ||
        ctx->screenGrabTex.pixelFormat != src.pixelFormat) {
        MTLTextureDescriptor *gd =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:src.pixelFormat
                                                             width:src.width
                                                            height:src.height
                                                         mipmapped:NO];
        gd.storageMode = MTLStorageModePrivate;
        gd.usage = MTLTextureUsageShaderRead;
        ctx->screenGrabTex = [ctx->device newTextureWithDescriptor:gd];
        if (ctx->screenGrabTex == nil) return nil;
    }
    BOOL createdBuf = NO;
    if (ctx->currentCmdBuf == nil) {
        ctx->currentCmdBuf = [ctx->queue commandBuffer];
        createdBuf = (ctx->currentCmdBuf != nil);
    }
    if (ctx->currentCmdBuf == nil) return nil;
    id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
    if (blit == nil) {
        if (createdBuf) ctx->currentCmdBuf = nil;
        return nil;
    }
    [blit copyFromTexture:src
              sourceSlice:0
              sourceLevel:0
             sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(src.width, src.height, 1)
                toTexture:ctx->screenGrabTex
         destinationSlice:0
         destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];
    return ctx->screenGrabTex;
}

int32_t FLETCH_MTL_FN(rt_destroy)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)rt_slot >= ctx->rtLen) return 0;
        FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
        if (!rt->alive || rt->gen != rt_gen) return 0;
        for (int32_t si = 0; si < ctx->rtDepth; si++) {
            if (ctx->rtStack[si] == (int32_t)rt_slot) return 0;
        }
        id<MTLTexture> rtColorTex = ((size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive && ctx->texSlots[rt->tex_slot].gen == rt->tex_gen) ? ctx->texSlots[rt->tex_slot].tex : nil;
        if (ctx->activeEncColor == rtColorTex || ctx->activeEncColor == rt->msaaColorTex ||
            ctx->activeEncDepth == rt->depthTex || ctx->activeEncDepth == rt->msaaDepthTex) {
            end_active_encoder(ctx);
        }
        (void)tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
        if (rt->depth_tex_gen != 0u) {
            (void)tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
        }
        rt->depth_tex_slot = 0u;
        rt->depth_tex_gen = 0u;
        rt->hdr = 0u;
        rt->msaaMemoryless = 0u;
        rt->msaaHasDrawn = 0u;
        rt->depthTex = nil;
        rt->msaaColorTex = nil;
        rt->msaaDepthTex = nil;
        rt->msaaSamples = 1u;
        rt->alive = 0u;
        rt->gen = (rt->gen == UINT32_MAX) ? 1u : (rt->gen + 1u);
        if (ctx->rtFreeLen >= ctx->rtFreeCap) {
            size_t newCap = ctx->rtFreeCap * 2u;
            uint32_t *next = realloc(ctx->rtFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->rtFree = next;
                ctx->rtFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->rtFree[ctx->rtFreeLen] = rt_slot;
        ctx->rtFreeLen += 1u;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(rt_begin)(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen || ctx->rtDepth >= 4) return 0;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    for (int32_t si = 0; si < ctx->rtDepth; si++) {
        if (ctx->rtStack[si] == (int32_t)rt_slot) return 0;
    }
    end_active_encoder(ctx);
    ctx->rtStack[ctx->rtDepth] = (int32_t)rt_slot;
    ctx->rtDepth += 1;
    return 1;
}

int32_t FLETCH_MTL_FN(rt_end)(uint64_t handle) {
    if (handle == 0u) return 0;
    int32_t flushOk = FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    end_active_encoder(ctx);
    if (ctx->rtDepth <= 0) return 0;
    if (!flushOk) {
        FLETCH_MTL_FN(clear_2d)(handle);
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen) {
            ctx->rtSlots[rti].pendingClear = NO;
            ctx->rtSlots[rti].pendingDepthClear = NO;
            ctx->rtSlots[rti].pendingStencilClear = NO;
        }
        ctx->rtDepth -= 1;
        return 0;
    }
    // Flush an empty clear if the RT was opened and cleared (color, depth, or stencil) without emitting geometry.
    int32_t rt_top = ctx->rtStack[ctx->rtDepth - 1];
    BOOL has_any_pending_clear = active_pending_clear(ctx);
    if (!has_any_pending_clear && rt_top >= 0 && (size_t)rt_top < ctx->rtLen) {
        has_any_pending_clear = ctx->rtSlots[rt_top].pendingDepthClear || ctx->rtSlots[rt_top].pendingStencilClear;
    }
    if (has_any_pending_clear) {
        BOOL okClear = NO;
        @autoreleasepool {
            okClear = encode_empty_clear(ctx);
        }
        if (!okClear) {
            int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
            if (rti >= 0 && (size_t)rti < ctx->rtLen) {
                ctx->rtSlots[rti].pendingClear = NO;
                ctx->rtSlots[rti].pendingDepthClear = NO;
                ctx->rtSlots[rti].pendingStencilClear = NO;
            }
            ctx->rtDepth -= 1;
            return 0;
        }
    }
    ctx->rtDepth -= 1;
    return 1;
}

void FLETCH_MTL_FN(rt_pop_discard)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    end_active_encoder(ctx);
    if (ctx->rtDepth <= 0) return;
    int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
    if (rti >= 0 && (size_t)rti < ctx->rtLen) {
        ctx->rtSlots[rti].pendingClear = NO;
        ctx->rtSlots[rti].pendingDepthClear = NO;
        ctx->rtSlots[rti].pendingStencilClear = NO;
        ctx->rtSlots[rti].msaaHasDrawn = 0u;
    }
    ctx->rtDepth -= 1;
}

void FLETCH_MTL_FN(abort_frame)(uint64_t handle) {
    if (handle == 0u) return;
    @autoreleasepool {
        FLETCH_MTL_FN(clear_2d)(handle);
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        while (ctx->rtDepth > 0) {
            FLETCH_MTL_FN(rt_pop_discard)(handle);
        }
        end_active_encoder(ctx);
        ctx->currentCmdBuf = nil;
        ctx->currentDrawable = nil;
        if (ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_signal(ctx->frameSem);
            ctx->semAcquired = NO;
        }
        ctx->frameOpen = NO;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->pendingStencilClear = NO;
        ctx->hasSubmitted = NO;
        ctx->shadowActive = NO;
        ctx->shadowPendingClear = NO;
        ctx->pendingTangCount = 0u;
        ctx->pendingSkinCount = 0u;
        ctx->env3d.shadow_params[0] = 0.0f;
    }
}

uint64_t FLETCH_MTL_FN(shader_create)(uint64_t handle, const uint8_t *msl_src, size_t msl_len) {
    if (handle == 0u || msl_src == NULL || msl_len == 0u) return 0u;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        NSString *src = [[NSString alloc] initWithBytes:msl_src length:msl_len encoding:NSUTF8StringEncoding];
        if (src == nil) return 0u;
        MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
#if (defined(__IPHONE_18_0) || defined(__MAC_15_0))
        if (@available(iOS 18.0, macOS 15.0, *)) {
            opts.mathMode = MTLMathModeSafe;
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
        }
#else
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
#endif
        NSError *err = nil;
        id<MTLLibrary> lib = [ctx->device newLibraryWithSource:src options:opts error:&err];
        if (lib == nil) {
            NSLog(@"fletch_metal: shader_create MSL compile failed: %@", err.localizedDescription);
            return 0u;
        }
        id<MTLFunction> vs = [lib newFunctionWithName:@"shader_vs"];
        id<MTLFunction> vsQuad = [lib newFunctionWithName:@"shader_quad_vs"];
        id<MTLFunction> fs = [lib newFunctionWithName:@"shader_fs"];
        if (vs == nil || fs == nil) {
            NSLog(@"fletch_metal: shader_create missing shader_vs/shader_fs");
            return 0u;
        }
        uint32_t slot = 0u;
        uint32_t gen = 1u;
        if (ctx->shaderFreeLen > 0u) {
            ctx->shaderFreeLen -= 1u;
            slot = ctx->shaderFree[ctx->shaderFreeLen];
            gen = ctx->shaderSlots[slot].gen;
        } else {
            if (ctx->shaderLen >= ctx->shaderCap) {
                size_t newCap = ctx->shaderCap * 2u;
                FletchShaderSlot *next = calloc(newCap, sizeof(FletchShaderSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0; i < ctx->shaderCap; i++) {
                    next[i] = ctx->shaderSlots[i];
                    ctx->shaderSlots[i].vs = nil;
                    ctx->shaderSlots[i].vsQuad = nil;
                    ctx->shaderSlots[i].fs = nil;
                    for (int f = 0; f < 3; f++) {
                        for (int b = 0; b < 8; b++) {
                            ctx->shaderSlots[i].pso[f][b] = nil;
                            ctx->shaderSlots[i].psoQuad[f][b] = nil;
                        }
                    }
                    for (int b = 0; b < 8; b++) {
                        ctx->shaderSlots[i].psoMsaa[b] = nil;
                        ctx->shaderSlots[i].psoMsaaHdr[b] = nil;
                        ctx->shaderSlots[i].psoQuadMsaa[b] = nil;
                        ctx->shaderSlots[i].psoQuadMsaaHdr[b] = nil;
                    }
                }
                free(ctx->shaderSlots);
                ctx->shaderSlots = next;
                ctx->shaderCap = newCap;
            }
            slot = (uint32_t)ctx->shaderLen;
            ctx->shaderLen += 1u;
            gen = 1u;
        }
        ctx->shaderSlots[slot].vs = vs;
        ctx->shaderSlots[slot].vsQuad = vsQuad;
        ctx->shaderSlots[slot].fs = fs;
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 8; b++) {
                ctx->shaderSlots[slot].pso[f][b] = nil;
                ctx->shaderSlots[slot].psoQuad[f][b] = nil;
            }
        }
        for (int b = 0; b < 8; b++) {
            ctx->shaderSlots[slot].psoMsaa[b] = nil;
            ctx->shaderSlots[slot].psoMsaaHdr[b] = nil;
            ctx->shaderSlots[slot].psoQuadMsaa[b] = nil;
            ctx->shaderSlots[slot].psoQuadMsaaHdr[b] = nil;
        }
        ctx->shaderSlots[slot].gen = gen;
        ctx->shaderSlots[slot].alive = 1u;
        ctx->shaderSlots[slot].usesScreen = msl_src_has_token(src, @"[[texture(3)]]") ? 1u : 0u;
        ctx->shaderSlots[slot].usesAux = msl_src_has_token(src, @"[[texture(4)]]") ? 1u : 0u;
        return ((uint64_t)gen << 32) | (uint64_t)slot;
    }
}

int32_t FLETCH_MTL_FN(shader_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shaderLen) return 0;
        FletchShaderSlot *ss = &ctx->shaderSlots[slot];
        if (!ss->alive || ss->gen != gen) return 0;
        ss->vs = nil;
        ss->vsQuad = nil;
        ss->fs = nil;
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 8; b++) {
                ss->pso[f][b] = nil;
                ss->psoQuad[f][b] = nil;
            }
        }
        for (int b = 0; b < 8; b++) {
            ss->psoMsaa[b] = nil;
            ss->psoMsaaHdr[b] = nil;
            ss->psoQuadMsaa[b] = nil;
            ss->psoQuadMsaaHdr[b] = nil;
        }
        ss->alive = 0u;
        ss->usesScreen = 0u;
        ss->usesAux = 0u;
        ss->gen = (ss->gen == UINT32_MAX) ? 1u : (ss->gen + 1u);
        if (ctx->shaderFreeLen >= ctx->shaderFreeCap) {
            size_t newCap = ctx->shaderFreeCap * 2u;
            uint32_t *next = realloc(ctx->shaderFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->shaderFree = next;
                ctx->shaderFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->shaderFree[ctx->shaderFreeLen] = slot;
        ctx->shaderFreeLen += 1u;
        return 1;
    }
}

static int32_t shader_draw_quads_ex(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    const float *quads_f32,
    size_t quads_f32_len,
    BOOL forceBilinear
) {
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    size_t quad_count = quads_f32_len / 16u;
    if (quad_count == 0u || quads_f32 == NULL) return 1;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shaderLen) return 0;
        FletchShaderSlot *ss = &ctx->shaderSlots[slot];
        if (!ss->alive || ss->gen != gen || ss->vsQuad == nil) return 0;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        if (params_bytes != NULL && params_len > 4096u) return 0;
        id<MTLTexture> scTex = ss->usesScreen ? capture_screen_grab(ctx, target, depth) : nil;
        size_t quad_bytes = quad_count * 64u;
        id<MTLBuffer> qbuf = nil;
        size_t qoff = 0u;
        if (quad_bytes > 4096u) {
            uint32_t rslot = ctx->ringIndex;
            if (!ensure_ring_space(ctx->device, &ctx->quadBuf[rslot], NULL, &ctx->quadBufCap[rslot], &ctx->quadBufOff[rslot], quad_bytes, &qoff, ctx)) {
                return 0;
            }
            qbuf = ctx->quadBuf[rslot];
            memcpy((uint8_t *)qbuf.contents + qoff, quads_f32, quad_bytes);
        }
        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        mtl_reset_enc_state(ctx);
        if (enc == nil) return 0;
        MTLViewport vp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        [enc setViewport:vp];
        uint32_t fi = active_format_index(ctx);
        uint32_t sm = ctx->stencilMode < 5u ? ctx->stencilMode : 0u;
        uint32_t bi = (sm == 1u) ? 7u : (ctx->blendMode < 7u ? ctx->blendMode : 0u);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> shPso = get_shader2d_quad_pso(ctx, ss, fi, bi, msaa, active_is_hdr(ctx));
        if (shPso == nil) return 0;
        [enc setRenderPipelineState:shPso];
        [enc setDepthStencilState:ctx->depthState2dStencil[sm]];
        [enc setStencilReferenceValue:ctx->stencilRef];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            uint8_t dummyParams[16] = {0};
            id<MTLSamplerState> srcSamp = nil;
            id<MTLTexture> srcTex = lookup_texture_and_sampler(ctx, tex_slot, tex_gen, &srcSamp);
            if (srcTex == target || is_active_rt_tex_slot(ctx, tex_slot, tex_gen)) {
                srcTex = ctx->whiteTex;
                srcSamp = ctx->samplers[0];
            } else if (forceBilinear) {
                srcSamp = ctx->samplers[10];
            }
            float frameFixed[8];
            memcpy(frameFixed, frame_bytes, 32u);
            frameFixed[0] = (float)target.width;
            frameFixed[1] = (float)target.height;
            frameFixed[3] = active_backing_scale(ctx);
            float qframe[8];
            memcpy(qframe, frameFixed, 32u);
            qframe[0] = active_viewport_w(ctx);
            qframe[1] = active_viewport_h(ctx);
            [enc setVertexBytes:qframe length:32u atIndex:0];
            if (quad_bytes <= 4096u) {
                [enc setVertexBytes:quads_f32 length:quad_bytes atIndex:1];
            } else {
                [enc setVertexBuffer:qbuf offset:qoff atIndex:1];
            }
            [enc setFragmentBytes:frameFixed length:32u atIndex:0];
            if (params_bytes != NULL && params_len >= 16u) {
                [enc setFragmentBytes:params_bytes length:params_len atIndex:1];
            } else {
                if (params_bytes != NULL && params_len > 0u) {
                    memcpy(dummyParams, params_bytes, params_len);
                }
                [enc setFragmentBytes:dummyParams length:16u atIndex:1];
            }
            [enc setFragmentTexture:srcTex atIndex:0];
            [enc setFragmentSamplerState:srcSamp atIndex:0];
            id<MTLTexture> depthBindTex = ctx->dummyShadowTex;
            if (depth_gen != 0u && (size_t)depth_slot < ctx->texLen && !is_active_rt_tex_slot(ctx, depth_slot, depth_gen)) {
                FletchTexSlot *ds = &ctx->texSlots[depth_slot];
                if (ds->alive && ds->gen == depth_gen && ds->is_depth && ds->tex != nil && ds->tex != depth) {
                    depthBindTex = ds->tex;
                }
            }
            [enc setFragmentTexture:depthBindTex atIndex:1];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:1];
            id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
            [enc setFragmentTexture:shTex atIndex:2];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:2];
            if (ss->usesScreen) {
                [enc setFragmentTexture:(scTex != nil ? scTex : ctx->whiteTex) atIndex:3];
                [enc setFragmentSamplerState:ctx->samplers[10] atIndex:3];
            }
            if (ss->usesAux) {
                for (uint32_t ai = 0u; ai < 4u; ai++) {
                    uint32_t aslot = ctx->shader2dAuxSlot[ai];
                    uint32_t agen = ctx->shader2dAuxGen[ai];
                    id<MTLSamplerState> aSamp = nil;
                    id<MTLTexture> aTex = lookup_texture_and_sampler(ctx, aslot, agen, &aSamp);
                    if (agen == 0u || (size_t)aslot >= ctx->texLen || ctx->texSlots[aslot].is_depth || aTex == target || is_active_rt_tex_slot(ctx, aslot, agen)) {
                        aTex = ctx->whiteTex;
                        aSamp = ctx->samplers[0];
                    }
                    [enc setFragmentTexture:aTex atIndex:(4u + ai)];
                    [enc setFragmentSamplerState:aSamp atIndex:(4u + ai)];
                }
            }
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:(NSUInteger)quad_count];
        }
        return 1;
    }
}

int32_t FLETCH_MTL_FN(shader_draw_quads)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    const float *quads,
    size_t quad_count
) {
    if (quad_count > SIZE_MAX / 16u) return 0;
    return shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len, quads, quad_count * 16u, NO);
}

int32_t FLETCH_MTL_FN(shader_draw_tex_depth)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    (void)time_sec; (void)seed;
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shaderLen) return 0;
        FletchShaderSlot *ss = &ctx->shaderSlots[slot];
        if (!ss->alive || ss->gen != gen) return 0;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        if (params_bytes != NULL && params_len > 4096u) return 0;
        BOOL useDst = (has_dst & 1) != 0;
        BOOL forceBilinear = (has_dst & 2) != 0;
        if (ss->vsQuad != nil) {
            float qx = useDst ? dst_x : 0.0f;
            float qy = useDst ? dst_y : 0.0f;
            float qw = useDst ? dst_w : active_viewport_w(ctx);
            float qh = useDst ? dst_h : active_viewport_h(ctx);
            if (!isfinite(qx) || !isfinite(qy) || !isfinite(qw) || !isfinite(qh) || qw <= 0.0f || qh <= 0.0f) {
                return 1;
            }
            float single_quad[16] = {
                qx, qy, qw, qh,
                0.0f, 0.0f, 1.0f, 1.0f,
                1.0f, 1.0f, 1.0f, 1.0f,
                0.0f, 0.0f, 0.0f, 0.0f,
            };
            return shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, depth_slot, depth_gen, frame_bytes, frame_len, params_bytes, params_len, single_quad, 16u, forceBilinear);
        }
        BOOL useExtra = useDst;
        int32_t ex = 0, ey = 0, ew = 0, eh = 0;
        if (useExtra) {
            if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) {
                return 1;
            }
            float clx = fmaxf(-1000000.0f, fminf(1000000.0f, dst_x));
            float cly = fmaxf(-1000000.0f, fminf(1000000.0f, dst_y));
            float clw = fminf(1000000.0f, dst_w);
            float clh = fminf(1000000.0f, dst_h);
            ex = (int32_t)clx; ey = (int32_t)cly;
            ew = (int32_t)(clw + 0.5f); eh = (int32_t)(clh + 0.5f);
        }
        id<MTLTexture> scTex = ss->usesScreen ? capture_screen_grab(ctx, target, depth) : nil;
        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        mtl_reset_enc_state(ctx);
        if (enc == nil) return 0;
        MTLViewport vp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        [enc setViewport:vp];
        uint32_t fi = active_format_index(ctx);
        uint32_t sm = ctx->stencilMode < 5u ? ctx->stencilMode : 0u;
        uint32_t bi = (sm == 1u) ? 7u : (ctx->blendMode < 7u ? ctx->blendMode : 0u);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> shPso = get_shader2d_pso(ctx, ss, fi, bi, msaa, active_is_hdr(ctx));
        if (shPso == nil) return 0;
        [enc setRenderPipelineState:shPso];
        [enc setDepthStencilState:ctx->depthState2dStencil[sm]];
        [enc setStencilReferenceValue:ctx->stencilRef];
        [enc setCullMode:MTLCullModeNone];
        BOOL drawOk = apply_scissor_rect(ctx, enc, target, useExtra, ex, ey, ew, eh);
        if (drawOk) {
            uint8_t dummyParams[16] = {0};
            id<MTLSamplerState> srcSamp = nil;
            id<MTLTexture> srcTex = lookup_texture_and_sampler(ctx, tex_slot, tex_gen, &srcSamp);
            if (srcTex == target || is_active_rt_tex_slot(ctx, tex_slot, tex_gen)) {
                srcTex = ctx->whiteTex;
                srcSamp = ctx->samplers[0];
            } else if (forceBilinear) {
                srcSamp = ctx->samplers[10];
            }
            id<MTLTexture> dTex = ctx->dummyShadowTex;
            if (depth_gen != 0u && (size_t)depth_slot < ctx->texLen && !is_active_rt_tex_slot(ctx, depth_slot, depth_gen)) {
                FletchTexSlot *ds = &ctx->texSlots[depth_slot];
                if (ds->alive && ds->gen == depth_gen && ds->is_depth && ds->tex != nil && ds->tex != depth) {
                    dTex = ds->tex;
                }
            }
            float frameFixed[8];
            memcpy(frameFixed, frame_bytes, 32u);
            frameFixed[0] = (float)target.width;
            frameFixed[1] = (float)target.height;
            frameFixed[3] = active_backing_scale(ctx);
            [enc setFragmentBytes:frameFixed length:32u atIndex:0];
            if (params_bytes != NULL && params_len >= 16u) {
                [enc setFragmentBytes:params_bytes length:params_len atIndex:1];
            } else {
                if (params_bytes != NULL && params_len > 0u) {
                    memcpy(dummyParams, params_bytes, params_len);
                }
                [enc setFragmentBytes:dummyParams length:16u atIndex:1];
            }
            [enc setFragmentTexture:srcTex atIndex:0];
            [enc setFragmentSamplerState:srcSamp atIndex:0];
            [enc setFragmentTexture:dTex atIndex:1];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:1];
            id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
            [enc setFragmentTexture:shTex atIndex:2];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:2];
            if (ss->usesScreen) {
                [enc setFragmentTexture:(scTex != nil ? scTex : ctx->whiteTex) atIndex:3];
                [enc setFragmentSamplerState:ctx->samplers[10] atIndex:3];
            }
            if (ss->usesAux) {
                for (uint32_t ai = 0u; ai < 4u; ai++) {
                    uint32_t aslot = ctx->shader2dAuxSlot[ai];
                    uint32_t agen = ctx->shader2dAuxGen[ai];
                    id<MTLSamplerState> aSamp = nil;
                    id<MTLTexture> aTex = lookup_texture_and_sampler(ctx, aslot, agen, &aSamp);
                    if (agen == 0u || (size_t)aslot >= ctx->texLen || ctx->texSlots[aslot].is_depth || aTex == target || is_active_rt_tex_slot(ctx, aslot, agen)) {
                        aTex = ctx->whiteTex;
                        aSamp = ctx->samplers[0];
                    }
                    [enc setFragmentTexture:aTex atIndex:(4u + ai)];
                    [enc setFragmentSamplerState:aSamp atIndex:(4u + ai)];
                }
            }
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        }
        return 1;
    }
}

int32_t FLETCH_MTL_FN(shader_draw_tex)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    return FLETCH_MTL_FN(shader_draw_tex_depth)(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h, time_sec, seed
    );
}

int32_t FLETCH_MTL_FN(shader_draw)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    return FLETCH_MTL_FN(shader_draw_tex)(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h, time_sec, seed
    );
}

void FLETCH_MTL_FN(set_blend_mode)(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->blendMode = (mode < 7u) ? mode : 0u;
}

void FLETCH_MTL_FN(set_stencil_mode)(uint64_t handle, uint32_t mode, uint32_t ref_val) {
    if (handle == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->stencilMode = (mode < 5u) ? mode : 0u;
    ctx->stencilRef = (uint8_t)(ref_val & 0xFFu);
}

void FLETCH_MTL_FN(clear_stencil)(uint64_t handle, uint32_t val) {
    if (handle == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    end_active_encoder(ctx);
    uint8_t sv = (uint8_t)(val & 0xFFu);
    if (ctx->rtDepth > 0) {
        FletchRtSlot *rt = &ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]];
        rt->pendingStencilClear = YES;
        rt->clearStencilVal = sv;
    } else {
        ctx->pendingStencilClear = YES;
        ctx->clearStencilVal = sv;
    }
}

void FLETCH_MTL_FN(set_render_state_3d)(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode, uint32_t blend_mode) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->depthTest3d = (depth_test <= 2u) ? depth_test : 0u;
    ctx->depthWrite3d = (depth_write != 0u) ? 1u : 0u;
    ctx->cullMode3d = (cull_mode <= 2u) ? cull_mode : 0u;
    ctx->blendMode3d = (blend_mode <= 3u) ? blend_mode : 0u;
}

void FLETCH_MTL_FN(set_scissor)(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    (void)FLETCH_MTL_FN(flush_2d)(handle);
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->scissorEnabled = (enabled != 0);
    ctx->scissorX = x;
    ctx->scissorY = y;
    ctx->scissorW = w;
    ctx->scissorH = h;
}

int32_t FLETCH_MTL_FN(clear_active)(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    end_active_encoder(ctx);
    if (ctx->rtDepth > 0) {
        FLETCH_MTL_FN(clear_2d)(handle);
        FletchRtSlot *rt = &ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]];
        rt->clearColor = MTLClearColorMake((double)r / 255.0, (double)g / 255.0, (double)b / 255.0, (double)a / 255.0);
        rt->pendingClear = YES;
        rt->pendingDepthClear = YES;
        rt->pendingStencilClear = YES;
        rt->clearStencilVal = 0u;
        rt->msaaHasDrawn = 0u;
        return 1;
    }
    return FLETCH_MTL_FN(begin_frame)(handle, r, g, b, a);
}

static int32_t tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) {
            return 0;
        }
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) {
            return 0;
        }
        if (ctx->activeEncColor == s->tex || ctx->activeEncDepth == s->tex) {
            end_active_encoder(ctx);
        }
        if (ctx->envMapSlot == slot && ctx->envMapGen == gen) {
            ctx->envMapSlot = 0u;
            ctx->envMapGen = 0u;
        }
        if (ctx->pbrNormalSlot == slot && ctx->pbrNormalGen == gen) {
            ctx->pbrNormalSlot = 0u;
            ctx->pbrNormalGen = 0u;
        }
        if (ctx->pbrMrSlot == slot && ctx->pbrMrGen == gen) {
            ctx->pbrMrSlot = 0u;
            ctx->pbrMrGen = 0u;
        }
        if (ctx->pbrEmSlot == slot && ctx->pbrEmGen == gen) {
            ctx->pbrEmSlot = 0u;
            ctx->pbrEmGen = 0u;
        }
        for (int ai = 0; ai < 8; ai++) {
            if (ctx->customAuxSlot[ai] == slot && ctx->customAuxGen[ai] == gen) {
                ctx->customAuxSlot[ai] = 0u;
                ctx->customAuxGen[ai] = 0u;
            }
        }
        for (int ai = 0; ai < 4; ai++) {
            if (ctx->shader2dAuxSlot[ai] == slot && ctx->shader2dAuxGen[ai] == gen) {
                ctx->shader2dAuxSlot[ai] = 0u;
                ctx->shader2dAuxGen[ai] = 0u;
            }
        }
        if (ctx->customSceneDepthSlot == slot && ctx->customSceneDepthGen == gen) {
            ctx->customSceneDepthSlot = 0u;
            ctx->customSceneDepthGen = 0u;
        }
        s->tex = nil;
        s->alive = 0u;
        s->rt_owned = 0u;
        s->is_depth = 0u;
        s->gen = (s->gen == UINT32_MAX) ? 1u : (s->gen + 1u);
        if (ctx->texFreeLen >= ctx->texFreeCap) {
            size_t newCap = ctx->texFreeCap * 2u;
            uint32_t *next = realloc(ctx->texFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->texFree = next;
                ctx->texFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->texFree[ctx->texFreeLen] = slot;
        ctx->texFreeLen += 1u;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(tex_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
    return tex_destroy_internal(handle, slot, gen, 0);
}

int32_t FLETCH_MTL_FN(tex_valid)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) {
        return 0;
    }
    FletchTexSlot *s = &ctx->texSlots[slot];
    return (s->alive && s->gen == gen) ? 1 : 0;
}

int32_t FLETCH_MTL_FN(begin_frame)(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) {
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->frameOpen && !ctx->hasSubmitted && ctx->currentCmdBuf == nil) {
            uint32_t slot = ctx->ringIndex;
            ctx->vbufOff[slot] = 0u;
            ctx->ibufOff[slot] = 0u;
            ctx->stagedVStart = 0u;
            ctx->stagedIStart = 0u;
            ctx->stagedVertCount = 0u;
            ctx->stagedIndexCount = 0u;
            ctx->stagedCmdLen = 0u;
            ctx->vbuf3dOff[slot] = 0u;
            ctx->ibuf3dOff[slot] = 0u;
            ctx->instBufOff[slot] = 0u;
            ctx->tbuf3dOff[slot] = 0u;
        ctx->skinBoneOff[slot] = 0u;
        ctx->texStageOff[slot] = 0u;
        ctx->quadBufOff[slot] = 0u;
        ctx->ubufOff[slot] = 0u;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
            ctx->cam2dActive = NO;
            ctx->clearColor = MTLClearColorMake(
                (double)r / 255.0,
                (double)g / 255.0,
                (double)b / 255.0,
                (double)a / 255.0
            );
            ctx->pendingClear = YES;
            ctx->pendingDepthClear = YES;
            ctx->pendingStencilClear = YES;
            ctx->clearStencilVal = 0u;
            ctx->frameEncoderCount = 0u;
            return 1;
        }
        if (ctx->frameOpen && ctx->currentCmdBuf != nil) {
            end_active_encoder(ctx);
            id<MTLCommandBuffer> prev = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            ctx->currentDrawable = nil;
            [prev commit];
            [prev waitUntilCompleted];
            if (ctx->epochObj != nil) {
                fletch_epoch_advance(ctx->epochObj, ctx->frameSeq);
            }
            if (prev.status != MTLCommandBufferStatusCompleted) {
                if (ctx->semAcquired && ctx->frameSem != nil) {
                    dispatch_semaphore_signal(ctx->frameSem);
                    ctx->semAcquired = NO;
                }
                ctx->frameOpen = NO;
                return 0;
            }
        }
        if (ctx->frameOpen && ctx->lastSubmittedCmdBuf != nil) {
            id<MTLCommandBuffer> last = ctx->lastSubmittedCmdBuf;
            ctx->lastSubmittedCmdBuf = nil;
            [last waitUntilCompleted];
            if (last.status != MTLCommandBufferStatusCompleted) {
                if (ctx->semAcquired && ctx->frameSem != nil) {
                    dispatch_semaphore_signal(ctx->frameSem);
                    ctx->semAcquired = NO;
                }
                ctx->frameOpen = NO;
                return 0;
            }
        }
        BOOL hadSem = ctx->semAcquired;
        if (!hadSem && ctx->frameSem != nil) {
            dispatch_semaphore_wait(ctx->frameSem, DISPATCH_TIME_FOREVER);
            ctx->semAcquired = YES;
        }
        if (ctx->offscreen || !hadSem) {
            ctx->ringIndex = (ctx->ringIndex + 1u) % FLETCH_RING_SLOTS;
        }
        ctx->frameSeq += 1u;
        uint32_t slot = ctx->ringIndex;
        ctx->vbufOff[slot] = 0u;
        ctx->ibufOff[slot] = 0u;
        ctx->vbuf3dOff[slot] = 0u;
        ctx->ibuf3dOff[slot] = 0u;
        ctx->instBufOff[slot] = 0u;
        ctx->tbuf3dOff[slot] = 0u;
        ctx->skinBoneOff[slot] = 0u;
        ctx->texStageOff[slot] = 0u;
        ctx->quadBufOff[slot] = 0u;
        ctx->ubufOff[slot] = 0u;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
        ctx->stagedVStart = 0u;
        ctx->stagedIStart = 0u;
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        ctx->cam2dActive = NO;
        ctx->clearColor = MTLClearColorMake(
            (double)r / 255.0,
            (double)g / 255.0,
            (double)b / 255.0,
            (double)a / 255.0
        );
        ctx->frameOpen = YES;
        ctx->pendingClear = YES;
        ctx->pendingDepthClear = YES;
        ctx->pendingStencilClear = YES;
        ctx->clearStencilVal = 0u;
        ctx->hasSubmitted = NO;
        ctx->frameEncoderCount = 0u;
        return 1;
    }
}

static size_t align16(size_t n) {
    return (n + 15u) & ~((size_t)15u);
}

static BOOL grow_ring_buffer(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t copy_len,
    size_t required_total,
    FLETCH_MTL_CTX *ctx
) {
    @autoreleasepool {
        size_t maxLen = (size_t)device.maxBufferLength;
        if (maxLen > 0u && required_total > maxLen) {
            return NO;
        }
        const void *oldBufPtr = (__bridge const void *)(*buf);
        size_t nextCap = (*cap == 0u) ? 65536u : *cap;
        while (nextCap < required_total) {
            if (nextCap > SIZE_MAX / 2u) {
                nextCap = required_total;
                break;
            }
            nextCap *= 2u;
        }
        if (maxLen > 0u && nextCap > maxLen) {
            nextCap = maxLen;
        }
        id<MTLBuffer> nb = [device newBufferWithLength:nextCap options:MTLResourceStorageModeShared];
        if (nb == nil) {
            return NO;
        }
        uint8_t *newPtr = (uint8_t *)nb.contents;
        if (*buf != nil && copy_len > 0u) {
            memcpy(newPtr, (*buf).contents, copy_len);
        }
        if (oldBufPtr != NULL && ctx != NULL) {
            for (int si = 0; si < 8; si++) {
                if (ctx->encState.vsBuf[si] == oldBufPtr) ctx->encState.vsBuf[si] = NULL;
                if (ctx->encState.fsBuf[si] == oldBufPtr) ctx->encState.fsBuf[si] = NULL;
            }
        }
        *buf = nb;
        if (ptr_out != NULL) {
            *ptr_out = newPtr;
        }
        *cap = nextCap;
        return YES;
    }
}

static BOOL ensure_ring_space(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t *off,
    size_t needed,
    size_t *out_offset,
    FLETCH_MTL_CTX *ctx
) {
    size_t start = align16(*off);
    if (needed > SIZE_MAX - start) {
        return NO;
    }
    size_t total = start + needed;
    if (*buf != nil && total <= *cap) {
        *out_offset = start;
        *off = total;
        return YES;
    }
    if (!grow_ring_buffer(device, buf, ptr_out, cap, *off, total, ctx)) {
        return NO;
    }
    *out_offset = start;
    *off = total;
    return YES;
}

static BOOL mtl_alloc_ubuf(FLETCH_MTL_CTX *ctx, const void *data, size_t len, size_t *out_off) {
    uint32_t slot = ctx->ringIndex;
    size_t start = (ctx->ubufOff[slot] + 255u) & ~((size_t)255u);
    if (len > SIZE_MAX - start) return NO;
    size_t total = start + len;
    if (ctx->ubuf[slot] == nil || total > ctx->ubufCap[slot]) {
        if (!grow_ring_buffer(ctx->device, &ctx->ubuf[slot], &ctx->ubufPtr[slot], &ctx->ubufCap[slot], ctx->ubufOff[slot], total, ctx)) {
            return NO;
        }
    }
    memcpy(ctx->ubufPtr[slot] + start, data, len);
    ctx->ubufOff[slot] = total;
    *out_off = start;
    return YES;
}

static inline FletchVertex2D apply_cam2d(const FLETCH_MTL_CTX *ctx, FletchVertex2D v) {
    float dx = (v.px - ctx->cam2dTargetX) * ctx->cam2dZoom;
    float dy = (v.py - ctx->cam2dTargetY) * ctx->cam2dZoom;
    v.px = dx * ctx->cam2dCos - dy * ctx->cam2dSin + ctx->cam2dOffsetX;
    v.py = dx * ctx->cam2dSin + dy * ctx->cam2dCos + ctx->cam2dOffsetY;
    return v;
}

static inline BOOL append_staged_cmd(
    FLETCH_MTL_CTX *ctx,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t added_indices
) {
    if (added_indices == 0u) {
        return YES;
    }
    if (ctx->stagedCmdLen > 0u) {
        FletchDrawCmd *last = &ctx->stagedCmds[ctx->stagedCmdLen - 1u];
        if (last->tex_slot == tex_slot && last->tex_gen == tex_gen) {
            last->index_count += added_indices;
            return YES;
        }
    }
    if (ctx->stagedCmdLen >= ctx->stagedCmdCap) {
        size_t newCap = (ctx->stagedCmdCap == 0u) ? 256u : ctx->stagedCmdCap * 2u;
        FletchDrawCmd *next = realloc(ctx->stagedCmds, newCap * sizeof(FletchDrawCmd));
        if (next == NULL) {
            return NO;
        }
        ctx->stagedCmds = next;
        ctx->stagedCmdCap = newCap;
    }
    FletchDrawCmd cmd = {
        .first_index = ctx->stagedIndexCount - added_indices,
        .index_count = added_indices,
        .tex_slot = tex_slot,
        .tex_gen = tex_gen,
    };
    ctx->stagedCmds[ctx->stagedCmdLen] = cmd;
    ctx->stagedCmdLen += 1u;
    return YES;
}

static inline BOOL ensure_staged_2d_space(
    FLETCH_MTL_CTX *ctx,
    uint32_t slot,
    size_t vbytes,
    size_t ibytes
) {
    if (ctx->stagedVertCount == 0u) {
        ctx->vbufOff[slot] = align16(ctx->vbufOff[slot]);
        ctx->ibufOff[slot] = align16(ctx->ibufOff[slot]);
        ctx->stagedVStart = ctx->vbufOff[slot];
        ctx->stagedIStart = ctx->ibufOff[slot];
    }
    size_t voff = ctx->vbufOff[slot];
    size_t ioff = ctx->ibufOff[slot];
    if (vbytes > SIZE_MAX - voff || ibytes > SIZE_MAX - ioff) {
        return NO;
    }
    if (__builtin_expect(ctx->vbufPtr[slot] == NULL || voff + vbytes > ctx->vbufCap[slot], 0)) {
        if (!grow_ring_buffer(ctx->device, &ctx->vbuf[slot], &ctx->vbufPtr[slot], &ctx->vbufCap[slot], voff, voff + vbytes, ctx)) {
            return NO;
        }
    }
    if (__builtin_expect(ctx->ibufPtr[slot] == NULL || ioff + ibytes > ctx->ibufCap[slot], 0)) {
        if (!grow_ring_buffer(ctx->device, &ctx->ibuf[slot], &ctx->ibufPtr[slot], &ctx->ibufCap[slot], ioff, ioff + ibytes, ctx)) {
            return NO;
        }
    }
    return YES;
}

void FLETCH_MTL_FN(set_camera_2d)(
    uint64_t handle,
    float target_x,
    float target_y,
    float offset_x,
    float offset_y,
    float zoom,
    float rot_sin,
    float rot_cos
) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = YES;
    ctx->cam2dTargetX = target_x;
    ctx->cam2dTargetY = target_y;
    ctx->cam2dOffsetX = offset_x;
    ctx->cam2dOffsetY = offset_y;
    ctx->cam2dZoom = zoom;
    ctx->cam2dSin = rot_sin;
    ctx->cam2dCos = rot_cos;
}

void FLETCH_MTL_FN(clear_camera_2d)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = NO;
}

void FLETCH_MTL_FN(clear_2d)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    uint32_t slot = ctx->ringIndex;
    ctx->vbufOff[slot] = ctx->stagedVStart;
    ctx->ibufOff[slot] = ctx->stagedIStart;
    ctx->stagedVertCount = 0u;
    ctx->stagedIndexCount = 0u;
    ctx->stagedCmdLen = 0u;
    ctx->cam2dActive = NO;
}

int32_t FLETCH_MTL_FN(push_triangle_2d)(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL) {
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 3u || UINT32_MAX - ctx->stagedIndexCount < 3u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 3u * sizeof(FletchVertex2D);
    const size_t ibytes = 3u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    if (ctx->cam2dActive) {
        dstV[0] = apply_cam2d(ctx, *v0);
        dstV[1] = apply_cam2d(ctx, *v1);
        dstV[2] = apply_cam2d(ctx, *v2);
    } else {
        dstV[0] = *v0;
        dstV[1] = *v1;
        dstV[2] = *v2;
    }
    uint32_t base = ctx->stagedVertCount;
    dstI[0] = base;
    dstI[1] = base + 1u;
    dstI[2] = base + 2u;
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + 3u;
    ctx->stagedIndexCount += 3u;
    return append_staged_cmd(ctx, tex_slot, tex_gen, 3u) ? 1 : 0;
}

int32_t FLETCH_MTL_FN(push_quad_2d)(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    const FletchVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL || v3 == NULL) {
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 4u || UINT32_MAX - ctx->stagedIndexCount < 6u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 4u * sizeof(FletchVertex2D);
    const size_t ibytes = 6u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    if (ctx->cam2dActive) {
        dstV[0] = apply_cam2d(ctx, *v0);
        dstV[1] = apply_cam2d(ctx, *v1);
        dstV[2] = apply_cam2d(ctx, *v2);
        dstV[3] = apply_cam2d(ctx, *v3);
    } else {
        dstV[0] = *v0;
        dstV[1] = *v1;
        dstV[2] = *v2;
        dstV[3] = *v3;
    }
    uint32_t base = ctx->stagedVertCount;
    dstI[0] = base;
    dstI[1] = base + 1u;
    dstI[2] = base + 2u;
    dstI[3] = base;
    dstI[4] = base + 2u;
    dstI[5] = base + 3u;
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + 4u;
    ctx->stagedIndexCount += 6u;
    return append_staged_cmd(ctx, tex_slot, tex_gen, 6u) ? 1 : 0;
}

int32_t FLETCH_MTL_FN(push_mesh_2d)(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u) {
        return 0;
    }
    if (vert_count == 0u || index_count < 3u || (index_count % 3u) != 0u) {
        return 1;
    }
    if (verts == NULL || indices == NULL) {
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (vert_count > (size_t)(UINT32_MAX - ctx->stagedVertCount) ||
        index_count > (size_t)(UINT32_MAX - ctx->stagedIndexCount)) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    size_t vbytes = vert_count * sizeof(FletchVertex2D);
    size_t ibytes = index_count * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    uint32_t base = ctx->stagedVertCount;
    uint32_t oob = 0u;
    for (size_t k = 0u; k < index_count; k++) {
        uint32_t idx = indices[k];
        oob |= (uint32_t)((size_t)idx >= vert_count);
        dstI[k] = base + idx;
    }
    if (oob != 0u) {
        return 0;
    }
    if (ctx->cam2dActive) {
        for (size_t i = 0u; i < vert_count; i++) {
            dstV[i] = apply_cam2d(ctx, verts[i]);
        }
    } else {
        memcpy(dstV, verts, vbytes);
    }
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + (uint32_t)vert_count;
    ctx->stagedIndexCount += (uint32_t)index_count;
    return append_staged_cmd(ctx, tex_slot, tex_gen, (uint32_t)index_count) ? 1 : 0;
}

int32_t FLETCH_MTL_FN(flush_2d)(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (ctx->stagedIndexCount == 0u || ctx->stagedCmdLen == 0u) {
        return 1;
    }
    @autoreleasepool {
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        mtl_reset_enc_state(ctx);
        if (enc == nil) return 0;
        MTLViewport vp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        [enc setViewport:vp];
        uint32_t fi = active_format_index(ctx);
        uint32_t sm = ctx->stencilMode < 5u ? ctx->stencilMode : 0u;
        uint32_t bi = (sm == 1u) ? 7u : (ctx->blendMode < 7u ? ctx->blendMode : 0u);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> p2d = get_builtin_2d_pso(ctx, fi, bi, msaa, active_is_hdr(ctx));
        if (p2d == nil) return 0;
        [enc setRenderPipelineState:p2d];
        [enc setDepthStencilState:ctx->depthState2dStencil[sm]];
        [enc setStencilReferenceValue:ctx->stencilRef];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            [enc setVertexBuffer:ctx->vbuf[slot] offset:ctx->stagedVStart atIndex:0];
            FletchUniforms u = {
                .viewport_w = active_viewport_w(ctx),
                .viewport_h = active_viewport_h(ctx),
                .pad0 = 0.0f,
                .pad1 = 0.0f,
            };
            [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

            for (size_t i = 0u; i < ctx->stagedCmdLen; i++) {
                FletchDrawCmd cmd = ctx->stagedCmds[i];
                if (cmd.index_count == 0u) {
                    continue;
                }
                if ((size_t)cmd.first_index > (size_t)ctx->stagedIndexCount ||
                    (size_t)cmd.index_count > (size_t)ctx->stagedIndexCount - (size_t)cmd.first_index) {
                    continue;
                }
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                [enc setFragmentTexture:tex atIndex:0];
                [enc setFragmentSamplerState:smp atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ctx->ibuf[slot]
                         indexBufferOffset:ctx->stagedIStart + (size_t)cmd.first_index * sizeof(uint32_t)];
            }
        }
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        ctx->stagedVStart = ctx->vbufOff[slot];
        ctx->stagedIStart = ctx->ibufOff[slot];
        return 1;
    }
}

static BOOL fletch_mtl_validate_cmd_indices(
    const uint32_t *indices,
    size_t vert_count,
    size_t index_count,
    FletchDrawCmd cmd
) {
    if (cmd.index_count == 0u) return NO;
    size_t first = (size_t)cmd.first_index;
    size_t count = (size_t)cmd.index_count;
    if (first > index_count || count > index_count - first) return NO;
    if (indices != NULL) {
        for (size_t k = first; k < first + count; k++) {
            if ((size_t)indices[k] >= vert_count) return NO;
        }
    }
    return YES;
}

int32_t FLETCH_MTL_FN(submit_batch)(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count
) {
    if (handle == 0u) {
        return 0;
    }
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) {
        return 1;
    }
    if (verts == NULL || indices == NULL || cmds == NULL) {
        return 0;
    }
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        if (vert_count > SIZE_MAX / sizeof(FletchVertex2D) || index_count > SIZE_MAX / sizeof(uint32_t)) {
            return 0;
        }
        size_t vbytes = vert_count * sizeof(FletchVertex2D);
        size_t ibytes = index_count * sizeof(uint32_t);
        size_t voff = 0u;
        size_t ioff = 0u;
        if (!ensure_ring_space(ctx->device, &ctx->vbuf[slot], &ctx->vbufPtr[slot], &ctx->vbufCap[slot], &ctx->vbufOff[slot], vbytes, &voff, ctx)) {
            return 0;
        }
        if (!ensure_ring_space(ctx->device, &ctx->ibuf[slot], &ctx->ibufPtr[slot], &ctx->ibufCap[slot], &ctx->ibufOff[slot], ibytes, &ioff, ctx)) {
            return 0;
        }
        memcpy((uint8_t *)ctx->vbuf[slot].contents + voff, verts, vbytes);
        memcpy((uint8_t *)ctx->ibuf[slot].contents + ioff, indices, ibytes);

        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        if (enc == nil) return 0;
        mtl_reset_enc_state(ctx);
        MTLViewport vp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        [enc setViewport:vp];
        uint32_t fi = active_format_index(ctx);
        uint32_t sm = ctx->stencilMode < 5u ? ctx->stencilMode : 0u;
        uint32_t bi = (sm == 1u) ? 7u : (ctx->blendMode < 7u ? ctx->blendMode : 0u);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> p2d = get_builtin_2d_pso(ctx, fi, bi, msaa, active_is_hdr(ctx));
        if (p2d == nil) return 0;
        [enc setRenderPipelineState:p2d];
        [enc setDepthStencilState:ctx->depthState2dStencil[sm]];
        [enc setStencilReferenceValue:ctx->stencilRef];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            [enc setVertexBuffer:ctx->vbuf[slot] offset:voff atIndex:0];
            FletchUniforms u = {
                .viewport_w = active_viewport_w(ctx),
                .viewport_h = active_viewport_h(ctx),
                .pad0 = 0.0f,
                .pad1 = 0.0f,
            };
            [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (!fletch_mtl_validate_cmd_indices(indices, vert_count, index_count, cmd)) {
                    continue;
                }
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                [enc setFragmentTexture:tex atIndex:0];
                [enc setFragmentSamplerState:smp atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ctx->ibuf[slot]
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)];
            }
        }
        return 1;
    }
}

int32_t FLETCH_MTL_FN(shadow_begin)(
    uint64_t handle,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
        end_active_encoder(ctx);
        if (ctx->shadowTex == nil || ctx->shadowTex.width != map_size || ctx->shadowTex.height != map_size) {
            MTLTextureDescriptor *sd =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                                 width:map_size
                                                                height:map_size
                                                             mipmapped:NO];
            sd.storageMode = MTLStorageModePrivate;
            sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            id<MTLTexture> nt = [ctx->device newTextureWithDescriptor:sd];
            if (nt == nil) {
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            ctx->shadowTex = nt;
            ctx->shadowSize = map_size;
        }
        ctx->env3d = *env;
        ctx->shadowCsm = NO;
        ctx->shadowCascade = 0u;
        ctx->shadowActive = YES;
        ctx->shadowPendingClear = YES;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(begin_shadow_cascade_3d)(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
        uint32_t aw = map_size * 2u;
        if (ctx->shadowTex == nil || ctx->shadowTex.width != aw || ctx->shadowTex.height != map_size) {
            MTLTextureDescriptor *sd =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                                 width:aw
                                                                height:map_size
                                                             mipmapped:NO];
            sd.storageMode = MTLStorageModePrivate;
            sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            id<MTLTexture> nt = [ctx->device newTextureWithDescriptor:sd];
            if (nt == nil) {
                end_active_encoder(ctx);
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->shadowCsm = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            ctx->shadowTex = nt;
            ctx->shadowSize = map_size;
            ctx->shadowPendingClear = YES;
        } else if (cascade == 0u) {
            ctx->shadowPendingClear = YES;
        }
        if (cascade == 0u || !ctx->shadowCsm || !ctx->activeEncIsShadow || ctx->activeEncDepth != ctx->shadowTex) {
            end_active_encoder(ctx);
        }
        if (cascade == 0u) {
            ctx->env3d = *env;
            ctx->shadowCascade = 0u;
        } else {
            ctx->shadowVp1 = *env;
            ctx->shadowCascade = 1u;
        }
        ctx->shadowCsm = YES;
        ctx->shadowActive = YES;
        return 1;
    }
}

void FLETCH_MTL_FN(set_ext_3d)(uint64_t handle, const FletchExt3DUniforms *ext) {
    if (handle == 0u || ext == NULL) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->ext3d = *ext;
    ctx->ext3dRingValid = 0u;
}

uint64_t FLETCH_MTL_FN(shader3d_create)(uint64_t handle, const uint8_t *msl_src, size_t msl_len) {
    if (handle == 0u || msl_src == NULL || msl_len == 0u) return 0u;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        NSString *src = [[NSString alloc] initWithBytes:msl_src length:msl_len encoding:NSUTF8StringEncoding];
        if (src == nil) return 0u;
        MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
#if (defined(__IPHONE_18_0) || defined(__MAC_15_0))
        if (@available(iOS 18.0, macOS 15.0, *)) {
            opts.mathMode = MTLMathModeSafe;
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
        }
#else
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
#endif
        NSError *err = nil;
        id<MTLLibrary> lib = [ctx->device newLibraryWithSource:src options:opts error:&err];
        if (lib == nil) {
            NSLog(@"fletch_metal: shader3d_create MSL compile failed: %@", err.localizedDescription);
            return 0u;
        }
        id<MTLFunction> vs = [lib newFunctionWithName:@"fletch_vs_c3d"];
        id<MTLFunction> vsi = [lib newFunctionWithName:@"fletch_vs_c3d_inst"];
        id<MTLFunction> vsSkinI = [lib newFunctionWithName:@"f3d_vs_skin_inst"];
        id<MTLFunction> vsSh = [lib newFunctionWithName:@"fletch_vs_c3d_shadow"];
        id<MTLFunction> vsShI = [lib newFunctionWithName:@"fletch_vs_c3d_shadow_inst"];
        id<MTLFunction> vsShSkinI = [lib newFunctionWithName:@"f3d_vs_shadow_skin_inst"];
        id<MTLFunction> fs = [lib newFunctionWithName:@"fletch_fs_c3d"];
        if (vs == nil || vsi == nil || fs == nil) {
            NSLog(@"fletch_metal: shader3d_create missing required entry point");
            return 0u;
        }
        uint32_t slot = 0u, gen = 1u;
        if (ctx->shader3dFreeLen > 0u) {
            slot = ctx->shader3dFree[--ctx->shader3dFreeLen];
            gen = ctx->shader3dSlots[slot].gen;
        } else {
            if (ctx->shader3dLen >= ctx->shader3dCap) {
                size_t nc = ctx->shader3dCap == 0u ? 16u : ctx->shader3dCap * 2u;
                FletchShader3DSlot *next = calloc(nc, sizeof(FletchShader3DSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0; i < ctx->shader3dLen; i++) {
                    next[i] = ctx->shader3dSlots[i];
                    ctx->shader3dSlots[i].vs = nil;
                    ctx->shader3dSlots[i].vsInst = nil;
                    ctx->shader3dSlots[i].vsSkinInst = nil;
                    ctx->shader3dSlots[i].vsShadow = nil;
                    ctx->shader3dSlots[i].vsShadowInst = nil;
                    ctx->shader3dSlots[i].vsShadowSkinInst = nil;
                    ctx->shader3dSlots[i].fs = nil;
                    for (int f = 0; f < 3; f++) for (int b = 0; b < 7; b++) {
                        ctx->shader3dSlots[i].pso[f][b] = nil;
                        ctx->shader3dSlots[i].psoInst[f][b] = nil;
                        ctx->shader3dSlots[i].psoSkinInst[f][b] = nil;
                    }
                    for (int b = 0; b < 7; b++) {
                        ctx->shader3dSlots[i].psoMsaa[b] = nil;
                        ctx->shader3dSlots[i].psoInstMsaa[b] = nil;
                        ctx->shader3dSlots[i].psoSkinInstMsaa[b] = nil;
                        ctx->shader3dSlots[i].psoMsaaHdr[b] = nil;
                        ctx->shader3dSlots[i].psoInstMsaaHdr[b] = nil;
                        ctx->shader3dSlots[i].psoSkinInstMsaaHdr[b] = nil;
                    }
                    ctx->shader3dSlots[i].psoShadow = nil;
                    ctx->shader3dSlots[i].psoShadowInst = nil;
                    ctx->shader3dSlots[i].psoShadowSkinInst = nil;
                }
                free(ctx->shader3dSlots);
                ctx->shader3dSlots = next;
                ctx->shader3dCap = nc;
            }
            slot = (uint32_t)ctx->shader3dLen++;
            gen = 1u;
        }
        ctx->shader3dSlots[slot].vs = vs;
        ctx->shader3dSlots[slot].vsInst = vsi;
        ctx->shader3dSlots[slot].vsSkinInst = vsSkinI;
        ctx->shader3dSlots[slot].vsShadow = vsSh;
        ctx->shader3dSlots[slot].vsShadowInst = vsShI;
        ctx->shader3dSlots[slot].vsShadowSkinInst = vsShSkinI;
        ctx->shader3dSlots[slot].fs = fs;
        for (int f = 0; f < 3; f++) for (int b = 0; b < 7; b++) {
            ctx->shader3dSlots[slot].pso[f][b] = nil;
            ctx->shader3dSlots[slot].psoInst[f][b] = nil;
            ctx->shader3dSlots[slot].psoSkinInst[f][b] = nil;
        }
        for (int b = 0; b < 7; b++) {
            ctx->shader3dSlots[slot].psoMsaa[b] = nil;
            ctx->shader3dSlots[slot].psoInstMsaa[b] = nil;
            ctx->shader3dSlots[slot].psoSkinInstMsaa[b] = nil;
            ctx->shader3dSlots[slot].psoMsaaHdr[b] = nil;
            ctx->shader3dSlots[slot].psoInstMsaaHdr[b] = nil;
            ctx->shader3dSlots[slot].psoSkinInstMsaaHdr[b] = nil;
        }
        ctx->shader3dSlots[slot].psoShadow = nil;
        ctx->shader3dSlots[slot].psoShadowInst = nil;
        ctx->shader3dSlots[slot].psoShadowSkinInst = nil;
        ctx->shader3dSlots[slot].gen = gen;
        ctx->shader3dSlots[slot].alive = 1u;
        ctx->shader3dSlots[slot].usesTangent = msl_src_has_token(src, @"_tangs [[buffer(4)]]") ? 1u : 0u;
        return ((uint64_t)gen << 32) | (uint64_t)slot;
    }
}

int32_t FLETCH_MTL_FN(shader3d_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shader3dLen) return 0;
        FletchShader3DSlot *cs = &ctx->shader3dSlots[slot];
        if (!cs->alive || cs->gen != gen) return 0;
        cs->vs = nil;
        cs->vsInst = nil;
        cs->vsSkinInst = nil;
        cs->vsShadow = nil;
        cs->vsShadowInst = nil;
        cs->vsShadowSkinInst = nil;
        cs->fs = nil;
        for (int f = 0; f < 3; f++) for (int b = 0; b < 7; b++) { cs->pso[f][b] = nil; cs->psoInst[f][b] = nil; cs->psoSkinInst[f][b] = nil; }
        for (int b = 0; b < 7; b++) { cs->psoMsaa[b] = nil; cs->psoInstMsaa[b] = nil; cs->psoSkinInstMsaa[b] = nil; cs->psoMsaaHdr[b] = nil; cs->psoInstMsaaHdr[b] = nil; cs->psoSkinInstMsaaHdr[b] = nil; }
        cs->psoShadow = nil;
        cs->psoShadowInst = nil;
        cs->psoShadowSkinInst = nil;
        cs->alive = 0u;
        cs->gen = (cs->gen == UINT32_MAX) ? 1u : (cs->gen + 1u);
        if (ctx->customShader3dActive && ctx->customShader3dSlot == slot && ctx->customShader3dGen == gen) {
            ctx->customShader3dActive = NO;
        }
        if (ctx->shader3dFreeLen >= ctx->shader3dFreeCap) {
            size_t nc = ctx->shader3dFreeCap == 0u ? 16u : ctx->shader3dFreeCap * 2u;
            uint32_t *next = realloc(ctx->shader3dFree, nc * sizeof(uint32_t));
            if (next != NULL) { ctx->shader3dFree = next; ctx->shader3dFreeCap = nc; } else { return 1; }
        }
        ctx->shader3dFree[ctx->shader3dFreeLen++] = slot;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(set_custom_shader_3d)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->shader3dLen) return 0;
    if (!ctx->shader3dSlots[slot].alive || ctx->shader3dSlots[slot].gen != gen) return 0;
    ctx->customShader3dActive = YES;
    ctx->customShader3dSlot = slot;
    ctx->customShader3dGen = gen;
    ctx->customAuxSlot[0] = aux_tex_slot;
    ctx->customAuxGen[0] = aux_tex_gen;
    ctx->customScene3d = *scene;
    memset(ctx->customParams3d, 0, sizeof(ctx->customParams3d));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < sizeof(ctx->customParams3d) ? params_len : sizeof(ctx->customParams3d);
        memcpy(ctx->customParams3d, params_ptr, cp);
    }
    return 1;
}

void FLETCH_MTL_FN(set_shader_aux_texture)(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u || slot_idx >= 4u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->shader2dAuxSlot[slot_idx] = tex_slot;
    ctx->shader2dAuxGen[slot_idx] = tex_gen;
}

void FLETCH_MTL_FN(clear_shader_aux_textures)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    for (uint32_t i = 0u; i < 4u; i++) {
        ctx->shader2dAuxSlot[i] = 0u;
        ctx->shader2dAuxGen[i] = 0u;
    }
}

void FLETCH_MTL_FN(set_custom_shader_3d_slot)(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        ctx->customAuxSlot[slot_idx] = tex_slot;
        ctx->customAuxGen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        ctx->customSceneDepthSlot = tex_slot;
        ctx->customSceneDepthGen = tex_gen;
    }
}

void FLETCH_MTL_FN(clear_custom_shader_3d)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->customShader3dActive = NO;
}

int32_t FLETCH_MTL_FN(shadow_end)(uint64_t handle) {
    if (handle == 0u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
        end_active_encoder(ctx);
        if (ctx->shadowActive && ctx->shadowPendingClear && ctx->shadowTex != nil) {
            BOOL createdBuf = NO;
            if (ctx->currentCmdBuf == nil) {
                ctx->currentCmdBuf = [ctx->queue commandBuffer];
                createdBuf = (ctx->currentCmdBuf != nil);
            }
            if (ctx->currentCmdBuf == nil) {
                end_active_encoder(ctx);
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.depthAttachment.texture = ctx->shadowTex;
            rp.depthAttachment.loadAction = MTLLoadActionClear;
            rp.depthAttachment.storeAction = MTLStoreActionStore;
            rp.depthAttachment.clearDepth = 1.0;
            id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
            if (enc == nil) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            [enc endEncoding];
            ctx->frameEncoderCount += 1u;
            ctx->shadowPendingClear = NO;
        }
        end_active_encoder(ctx);
        ctx->shadowActive = NO;
        return 1;
    }
}

void FLETCH_MTL_FN(shadow_clear)(uint64_t handle) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (ctx->activeEncIsShadow) {
        end_active_encoder(ctx);
    }
    ctx->shadowActive = NO;
    ctx->shadowPendingClear = NO;
    ctx->shadowCsm = NO;
    ctx->shadowCascade = 0u;
    ctx->env3d.shadow_params[0] = 0.0f;
    ctx->ext3d.csm_params[0] = 0.0f;
    ctx->ext3d.csm_params[2] = 0.0f;
    ctx->env3dRingValid = 0u;
    ctx->ext3dRingValid = 0u;
}

void FLETCH_MTL_FN(set_env_3d)(uint64_t handle, const FletchEnvShadowUniforms *env) {
    if (handle == 0u || env == NULL) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->env3d = *env;
    ctx->env3dRingValid = 0u;
}

int32_t FLETCH_MTL_FN(tex_is_valid)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return 0;
    FletchTexSlot *ts = &ctx->texSlots[slot];
    return (ts->alive && ts->gen == gen && ts->tex != nil) ? 1 : 0;
}

void FLETCH_MTL_FN(set_material_maps)(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    ctx->pbrNormalSlot = normal_slot;
    ctx->pbrNormalGen = normal_gen;
    ctx->pbrMrSlot = mr_slot;
    ctx->pbrMrGen = mr_gen;
    ctx->pbrEmSlot = em_slot;
    ctx->pbrEmGen = em_gen;
}

void FLETCH_MTL_FN(set_env_map_3d)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx->env3dRingValid = 0u;
        ctx->ext3dRingValid = 0u;
    if (gen != 0u && ((size_t)slot >= ctx->texLen || !ctx->texSlots[slot].alive || ctx->texSlots[slot].gen != gen || ctx->texSlots[slot].is_depth)) {
        ctx->envMapSlot = 0u;
        ctx->envMapGen = 0u;
        return;
    }
    ctx->envMapSlot = slot;
    ctx->envMapGen = gen;
}

uint32_t FLETCH_MTL_FN(last_frame_encoder_count)(uint64_t handle) {
    if (handle == 0u) return 0u;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    return ctx->lastFrameEncoderCount;
}

int32_t FLETCH_MTL_FN(draw_skybox_3d)(
    uint64_t handle,
    const FletchSkyboxUniforms *sky_u,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->shadowActive) return 0;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        mtl_reset_enc_state(ctx);
        if (enc == nil) return 0;
        MTLViewport vp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        [enc setViewport:vp];
        uint32_t fi = active_format_index(ctx);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> pso = get_builtin_skybox_pso(ctx, fi, msaa, active_is_hdr(ctx));
        if (pso == nil) return 0;
        [enc setRenderPipelineState:pso];
        [enc setDepthStencilState:ctx->depthStateSkybox];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            FletchSkyboxUniforms skyCopy = *sky_u;
            skyCopy.cam_pos[3] = active_is_hdr(ctx) ? 2.0f : 1.0f;
            [enc setFragmentBytes:&skyCopy length:sizeof(FletchSkyboxUniforms) atIndex:0];
            [enc setFragmentBytes:env length:sizeof(FletchEnvShadowUniforms) atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        }
        return 1;
    }
}

static id<MTLBuffer> ensure_fallback_tang_buf(FLETCH_MTL_CTX *ctx, size_t vert_count) {
    if (ctx->fallbackTangBuf != nil && ctx->fallbackTangCount >= vert_count) return ctx->fallbackTangBuf;
    size_t nc = vert_count < 64u ? 64u : vert_count;
    if (nc > SIZE_MAX / (4u * sizeof(float))) return nil;
    size_t nbytes = nc * 4u * sizeof(float);
    id<MTLBuffer> nb = [ctx->device newBufferWithLength:nbytes options:MTLResourceStorageModeShared];
    if (nb == nil) return nil;
    float *p = (float *)nb.contents;
    for (size_t i = 0u; i < nc; i++) {
        p[i * 4u + 0u] = 1.0f; p[i * 4u + 1u] = 0.0f; p[i * 4u + 2u] = 0.0f; p[i * 4u + 3u] = 1.0f;
    }
    ctx->fallbackTangBuf = nb;
    ctx->fallbackTangCount = nc;
    return nb;
}

static id<MTLBuffer> resolve_tang_buf_for_draw(
    FLETCH_MTL_CTX *ctx,
    uint32_t ringSlot,
    size_t vert_count,
    int useStatic,
    id<MTLBuffer> staticTbuf,
    uint32_t staticTangCount,
    size_t *outOff
) {
    *outOff = 0u;
    if (useStatic && staticTbuf != nil && (size_t)staticTangCount >= vert_count) {
        return staticTbuf;
    }
    if (!useStatic && ctx->pendingTangs != NULL && ctx->pendingTangCount >= vert_count &&
        vert_count <= SIZE_MAX / (4u * sizeof(float))) {
        size_t tbytes = vert_count * 4u * sizeof(float);
        size_t toff = 0u;
        if (ensure_ring_space(ctx->device, &ctx->tbuf3d[ringSlot], NULL, &ctx->tbuf3dCap[ringSlot], &ctx->tbuf3dOff[ringSlot], tbytes, &toff, ctx)) {
            memcpy((uint8_t *)ctx->tbuf3d[ringSlot].contents + toff, ctx->pendingTangs, tbytes);
            *outOff = toff;
            return ctx->tbuf3d[ringSlot];
        }
    }
    return ensure_fallback_tang_buf(ctx, vert_count);
}

static id<MTLBuffer> resolve_skin_bone_buf_for_draw(
    FLETCH_MTL_CTX *ctx,
    uint32_t ringSlot,
    size_t *outOff
) {
    *outOff = 0u;
    size_t start = (ctx->skinBoneOff[ringSlot] + 255u) & ~(size_t)255u;
    size_t need = 4096u;
    if (ctx->skinBoneBuf[ringSlot] == nil || start + need > ctx->skinBoneCap[ringSlot]) {
        size_t maxLen = (size_t)ctx->device.maxBufferLength;
        if (need > maxLen) return nil;
        size_t curCap = ctx->skinBoneCap[ringSlot];
        size_t newCap = curCap == 0u ? 65536u : (curCap > SIZE_MAX / 2u ? maxLen : curCap * 2u);
        if (newCap < need) newCap = need;
        if (newCap > maxLen) newCap = maxLen;
        if (need > newCap) return nil;
        id<MTLBuffer> nb = [ctx->device newBufferWithLength:newCap options:MTLResourceStorageModeShared];
        if (nb == nil) return nil;
        ctx->skinBoneBuf[ringSlot] = nb;
        ctx->skinBoneCap[ringSlot] = newCap;
        ctx->skinBoneOff[ringSlot] = 0u;
        ctx->encState.vsBuf[6] = nil;
        start = 0u;
    }
    memcpy((uint8_t *)ctx->skinBoneBuf[ringSlot].contents + start, ctx->pendingSkinBones, need);
    ctx->skinBoneOff[ringSlot] = start + need;
    *outOff = start;
    return ctx->skinBoneBuf[ringSlot];
}

static int32_t submit_batch_3d_impl(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms,
    id<MTLBuffer> staticVbuf,
    id<MTLBuffer> staticIbuf,
    id<MTLBuffer> staticTbuf,
    uint32_t staticTangCount,
    id<MTLBuffer> staticSbuf,
    uint32_t staticSkinCount
) {
    if (handle == 0u) return 0;
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_CTX *ctx_fail = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx_fail->pendingTangCount = 0u;
        ctx_fail->pendingSkinCount = 0u;
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    FLETCH_MTL_CTX *ctx_clr = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) { ctx_clr->pendingTangCount = 0u; ctx_clr->pendingSkinCount = 0u; return 1; }
    if (instances != NULL && instance_count == 0u) { ctx_clr->pendingTangCount = 0u; ctx_clr->pendingSkinCount = 0u; return 1; }
    int useStatic = (staticVbuf != nil && staticIbuf != nil);
    if ((!useStatic && (verts == NULL || indices == NULL)) || cmds == NULL || uniforms == NULL) { ctx_clr->pendingTangCount = 0u; ctx_clr->pendingSkinCount = 0u; return 0; }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        uint32_t slot = ctx->ringIndex;
        if ((!useStatic && (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t))) ||
            (instances != NULL && instance_count > SIZE_MAX / sizeof(FletchInstance3D))) {
            ctx->pendingTangCount = 0u;
            ctx->pendingSkinCount = 0u;
            return 0;
        }
        id<MTLBuffer> vbuf = staticVbuf;
        id<MTLBuffer> ibuf = staticIbuf;
        size_t voff = 0u;
        size_t ioff = 0u;
        if (!useStatic) {
            size_t vbytes = vert_count * sizeof(FletchVertex3D);
            size_t ibytes = index_count * sizeof(uint32_t);
            if (!ensure_ring_space(ctx->device, &ctx->vbuf3d[slot], NULL, &ctx->vbuf3dCap[slot], &ctx->vbuf3dOff[slot], vbytes, &voff, ctx)) { ctx->pendingTangCount = 0u; ctx->pendingSkinCount = 0u; return 0; }
            if (!ensure_ring_space(ctx->device, &ctx->ibuf3d[slot], NULL, &ctx->ibuf3dCap[slot], &ctx->ibuf3dOff[slot], ibytes, &ioff, ctx)) { ctx->pendingTangCount = 0u; ctx->pendingSkinCount = 0u; return 0; }
            memcpy((uint8_t *)ctx->vbuf3d[slot].contents + voff, verts, vbytes);
            memcpy((uint8_t *)ctx->ibuf3d[slot].contents + ioff, indices, ibytes);
            vbuf = ctx->vbuf3d[slot];
            ibuf = ctx->ibuf3d[slot];
        }

        id<MTLBuffer> instBuf = nil;
        size_t instOff = 0u;
        if (instances != NULL) {
            size_t instBytes = instance_count * sizeof(FletchInstance3D);
            if (!ensure_ring_space(ctx->device, &ctx->instBuf[slot], NULL, &ctx->instBufCap[slot], &ctx->instBufOff[slot], instBytes, &instOff, ctx)) { ctx->pendingTangCount = 0u; ctx->pendingSkinCount = 0u; return 0; }
            memcpy((uint8_t *)ctx->instBuf[slot].contents + instOff, instances, instBytes);
            instBuf = ctx->instBuf[slot];
        }

        // Pre-resolve dynamic tangent and skin bone buffers BEFORE acquire_render_encoder so any ring growth never ends an active encoder.
        BOOL wantsTang = NO;
        if (ctx->customShader3dActive && (size_t)ctx->customShader3dSlot < ctx->shader3dLen &&
            ctx->shader3dSlots[ctx->customShader3dSlot].alive &&
            ctx->shader3dSlots[ctx->customShader3dSlot].gen == ctx->customShader3dGen &&
            ctx->shader3dSlots[ctx->customShader3dSlot].usesTangent) {
            wantsTang = YES;
        }
        id<MTLBuffer> preTangBuf = nil;
        size_t preTangOff = 0u;
        if (wantsTang) {
            preTangBuf = resolve_tang_buf_for_draw(ctx, slot, vert_count, useStatic, staticTbuf, staticTangCount, &preTangOff);
        }
        ctx->pendingTangCount = 0u;

        BOOL useSkin = (ctx->pendingSkinCount > 0u && useStatic && instances != NULL &&
                        staticSbuf != nil && (size_t)staticSkinCount >= vert_count);
        id<MTLBuffer> preBoneBuf = nil;
        size_t preBoneOff = 0u;
        if (useSkin) {
            preBoneBuf = resolve_skin_bone_buf_for_draw(ctx, slot, &preBoneOff);
            if (preBoneBuf == nil) useSkin = NO;
        }
        ctx->pendingSkinCount = 0u;

        if (ctx->shadowActive && ctx->shadowTex != nil) {
            id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, nil, ctx->shadowTex, YES, NULL);
            if (enc == nil) return 0;
            BOOL useC3dSh = (ctx->customShader3dActive && (size_t)ctx->customShader3dSlot < ctx->shader3dLen &&
                ctx->shader3dSlots[ctx->customShader3dSlot].alive &&
                ctx->shader3dSlots[ctx->customShader3dSlot].gen == ctx->customShader3dGen &&
                ctx->shader3dSlots[ctx->customShader3dSlot].vsShadow != nil);
            const FletchEnvShadowUniforms *senv = (ctx->shadowCsm && ctx->shadowCascade) ? &ctx->shadowVp1 : &ctx->env3d;
            if (useC3dSh) {
                FletchShader3DSlot *cs = &ctx->shader3dSlots[ctx->customShader3dSlot];
                BOOL bindSkinSh = (useSkin && cs->vsShadowSkinInst != nil);
                uint32_t shKind = bindSkinSh ? 2u : ((instances != NULL && cs->vsShadowInst != nil) ? 1u : 0u);
                id<MTLRenderPipelineState> shPso = get_shader3d_shadow_pso(ctx, cs, shKind);
                if (shPso == nil) return 0;
                [enc setRenderPipelineState:shPso];
                [enc setDepthStencilState:ctx->depthState3d];
                [enc setCullMode:MTLCullModeNone];
                if (ctx->shadowCsm) {
                    MTLViewport cvp = { (double)(ctx->shadowCascade ? ctx->shadowSize : 0u), 0.0, (double)ctx->shadowSize, (double)ctx->shadowSize, 0.0, 1.0 };
                    [enc setViewport:cvp];
                } else {
                    MTLViewport fvp = { 0.0, 0.0, (double)ctx->shadowTex.width, (double)ctx->shadowTex.height, 0.0, 1.0 };
                    [enc setViewport:fvp];
                }
                FletchShader3DScene scSh = ctx->customScene3d;
                memcpy(scSh.vp, senv->light_vp, sizeof(scSh.vp));
                [enc setVertexBuffer:vbuf offset:voff atIndex:0];
                [enc setVertexBytes:&scSh length:sizeof(FletchShader3DScene) atIndex:1];
                if (instBuf != nil) {
                    [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
                }
                [enc setVertexBytes:ctx->customParams3d length:1024 atIndex:3];
                if (cs->usesTangent) {
                    if (preTangBuf == nil) return 0;
                    [enc setVertexBuffer:preTangBuf offset:preTangOff atIndex:4];
                }
                if (bindSkinSh) {
                    [enc setVertexBuffer:staticSbuf offset:0u atIndex:5];
                    [enc setVertexBuffer:preBoneBuf offset:preBoneOff atIndex:6];
                }
                for (uint32_t ai = 0u; ai < 8u; ai++) {
                    id<MTLSamplerState> as = ctx->samplers[0];
                    id<MTLTexture> at = lookup_texture_and_sampler(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai], &as);
                    if (is_active_rt_tex_slot(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai]) || at == ctx->shadowTex) {
                        at = ctx->whiteTex; as = ctx->samplers[0];
                    }
                    [enc setVertexTexture:at atIndex:ai];
                    [enc setVertexSamplerState:as atIndex:ai];
                }
            } else {
                uint32_t shKind = useSkin ? 2u : (instances != NULL ? 1u : 0u);
                id<MTLRenderPipelineState> shPso = get_builtin_shadow_pso(ctx, shKind);
                if (shPso == nil) return 0;
                [enc setRenderPipelineState:shPso];
                [enc setDepthStencilState:ctx->depthState3d];
                [enc setCullMode:MTLCullModeNone];
                if (ctx->shadowCsm) {
                    MTLViewport cvp = { (double)(ctx->shadowCascade ? ctx->shadowSize : 0u), 0.0, (double)ctx->shadowSize, (double)ctx->shadowSize, 0.0, 1.0 };
                    [enc setViewport:cvp];
                } else {
                    MTLViewport fvp = { 0.0, 0.0, (double)ctx->shadowTex.width, (double)ctx->shadowTex.height, 0.0, 1.0 };
                    [enc setViewport:fvp];
                }
                [enc setVertexBuffer:vbuf offset:voff atIndex:0];
                [enc setVertexBytes:senv length:sizeof(FletchEnvShadowUniforms) atIndex:1];
                if (instBuf != nil) {
                    [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
                }
                if (useSkin) {
                    [enc setVertexBuffer:staticSbuf offset:0u atIndex:5];
                    [enc setVertexBuffer:preBoneBuf offset:preBoneOff atIndex:6];
                }
            }
            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (!fletch_mtl_validate_cmd_indices(useStatic ? NULL : indices, vert_count, index_count, cmd)) continue;
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ibuf
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                             instanceCount:(instances != NULL ? instance_count : 1u)];
            }
            return 1;
        }

        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        id<MTLRenderCommandEncoder> enc = acquire_render_encoder(ctx, target, depth, NO, NULL);
        if (enc == nil) return 0;
        MTLViewport fullVp = { 0.0, 0.0, (double)target.width, (double)target.height, 0.0, 1.0 };
        mtl_enc_set_vp(ctx, enc, fullVp);
        uint32_t uSlot = ctx->ringIndex;
        uint32_t fi = active_format_index(ctx);
        uint32_t bi = (ctx->blendMode3d == 1u) ? 0u : (ctx->blendMode3d == 2u) ? 1u : (ctx->blendMode3d == 3u) ? 4u : (ctx->blendMode < 7u ? ctx->blendMode : 0u);
        uint32_t msaa = active_msaa_samples(ctx);
        BOOL useHdr = active_is_hdr(ctx);
        if (ctx->customShader3dActive && (size_t)ctx->customShader3dSlot < ctx->shader3dLen &&
            ctx->shader3dSlots[ctx->customShader3dSlot].alive &&
            ctx->shader3dSlots[ctx->customShader3dSlot].gen == ctx->customShader3dGen) {
            FletchShader3DSlot *cs = &ctx->shader3dSlots[ctx->customShader3dSlot];
            BOOL bindSkinCustom = (useSkin && cs->vsSkinInst != nil);
            uint32_t kind = bindSkinCustom ? 2u : (instances != NULL ? 1u : 0u);
            id<MTLRenderPipelineState> cpso = get_shader3d_pso(ctx, cs, kind, fi, bi, msaa, useHdr);
            if (cpso == nil) return 0;
            mtl_enc_set_pso(ctx, enc, cpso);
            mtl_enc_set_dss(ctx, enc, ctx->depthStates3d[ctx->depthTest3d <= 2u ? ctx->depthTest3d : 0u][ctx->depthWrite3d ? 1u : 0u]);
            mtl_enc_set_winding(ctx, enc, MTLWindingCounterClockwise);
            mtl_enc_set_cull(ctx, enc, ctx->cullMode3d == 1u ? MTLCullModeBack : (ctx->cullMode3d == 2u ? MTLCullModeFront : MTLCullModeNone));
            if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
                FletchShader3DScene sc = ctx->customScene3d;
                sc.env_params[0] = useHdr ? 65504.0f : 1.0f;
                size_t scOff = 0u, prmOff = 0u;
                if (!mtl_alloc_ubuf(ctx, &sc, sizeof(FletchShader3DScene), &scOff)) return 0;
                if (!mtl_alloc_ubuf(ctx, ctx->customParams3d, 1024u, &prmOff)) return 0;
                id<MTLBuffer> ub = ctx->ubuf[uSlot];
                mtl_enc_set_vs_buf(ctx, enc, 0u, vbuf, voff);
                mtl_enc_set_vs_buf(ctx, enc, 1u, ub, scOff);
                if (instBuf != nil) mtl_enc_set_vs_buf(ctx, enc, 2u, instBuf, instOff);
                mtl_enc_set_vs_buf(ctx, enc, 3u, ub, prmOff);
                if (cs->usesTangent) {
                    if (preTangBuf == nil) return 0;
                    mtl_enc_set_vs_buf(ctx, enc, 4u, preTangBuf, preTangOff);
                }
                if (bindSkinCustom) {
                    mtl_enc_set_vs_buf(ctx, enc, 5u, staticSbuf, 0u);
                    mtl_enc_set_vs_buf(ctx, enc, 6u, preBoneBuf, preBoneOff);
                }
                mtl_enc_set_fs_buf(ctx, enc, 0u, ub, scOff);
                mtl_enc_set_fs_buf(ctx, enc, 1u, ub, prmOff);
                id<MTLTexture> cEnvTex = ctx->whiteTex;
                BOOL cHasEnvTex = NO;
                if (ctx->envMapGen != 0u && (size_t)ctx->envMapSlot < ctx->texLen &&
                    !ctx->texSlots[ctx->envMapSlot].is_depth &&
                    !is_active_rt_tex_slot(ctx, ctx->envMapSlot, ctx->envMapGen)) {
                    id<MTLSamplerState> unusedEnvSmp = ctx->envSampler;
                    id<MTLTexture> candEnv = lookup_texture_and_sampler(ctx, ctx->envMapSlot, ctx->envMapGen, &unusedEnvSmp);
                    if (candEnv != nil && candEnv != ctx->whiteTex) {
                        cEnvTex = candEnv;
                        cHasEnvTex = YES;
                    }
                }
                uint8_t cEnvMode = cHasEnvTex ? 2u : 0u;
                if (!ctx->env3dRingValid || ctx->env3dRingMode != cEnvMode) {
                    FletchEnvShadowUniforms cEnvCopy = ctx->env3d;
                    if (cHasEnvTex) {
                        cEnvCopy.sky_zenith[3] = (cEnvCopy.sky_zenith[3] > 0.5f) ? 2.0f : -1.0f;
                    }
                    if (!mtl_alloc_ubuf(ctx, &cEnvCopy, sizeof(FletchEnvShadowUniforms), &ctx->env3dRingOff)) return 0;
                    ctx->env3dRingMode = cEnvMode;
                    ctx->env3dRingValid = 1u;
                    ub = ctx->ubuf[uSlot];
                }
                mtl_enc_set_fs_buf(ctx, enc, 2u, ub, ctx->env3dRingOff);
                uint32_t tw = (uint32_t)target.width, th = (uint32_t)target.height;
                if (!ctx->ext3dRingValid || ctx->ext3dRingW != tw || ctx->ext3dRingH != th) {
                    FletchExt3DUniforms extCopy = ctx->ext3d;
                    extCopy.extra_meta[2] = (float)tw;
                    extCopy.extra_meta[3] = (float)th;
                    if (!mtl_alloc_ubuf(ctx, &extCopy, sizeof(FletchExt3DUniforms), &ctx->ext3dRingOff)) return 0;
                    ctx->ext3dRingW = tw;
                    ctx->ext3dRingH = th;
                    ctx->ext3dRingValid = 1u;
                    ub = ctx->ubuf[uSlot];
                }
                mtl_enc_set_fs_buf(ctx, enc, 3u, ub, ctx->ext3dRingOff);
                id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
                mtl_enc_set_fs_tex(ctx, enc, 1u, shTex);
                for (uint32_t ai = 0u; ai < 8u; ai++) {
                    id<MTLSamplerState> auxSmp = ctx->samplers[0];
                    id<MTLTexture> auxTex = lookup_texture_and_sampler(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai], &auxSmp);
                    if (is_active_rt_tex_slot(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai])) { auxTex = ctx->whiteTex; auxSmp = ctx->samplers[0]; }
                    mtl_enc_set_vs_tex(ctx, enc, ai, auxTex);
                    mtl_enc_set_vs_smp(ctx, enc, ai, auxSmp);
                    mtl_enc_set_fs_tex(ctx, enc, 2u + ai, auxTex);
                    mtl_enc_set_fs_smp(ctx, enc, 1u + ai, auxSmp);
                }
                id<MTLTexture> sdepthTex = ctx->dummyShadowTex;
                if (ctx->customSceneDepthGen != 0u && (size_t)ctx->customSceneDepthSlot < ctx->texLen &&
                    !is_active_rt_tex_slot(ctx, ctx->customSceneDepthSlot, ctx->customSceneDepthGen)) {
                    FletchTexSlot *ds = &ctx->texSlots[ctx->customSceneDepthSlot];
                    if (ds->alive && ds->gen == ctx->customSceneDepthGen && ds->tex != nil &&
                        (ds->tex.pixelFormat == MTLPixelFormatDepth32Float_Stencil8 || ds->tex.pixelFormat == MTLPixelFormatDepth32Float)) {
                        sdepthTex = ds->tex;
                    }
                }
                mtl_enc_set_fs_tex(ctx, enc, 10u, sdepthTex);
                mtl_enc_set_fs_tex(ctx, enc, 11u, cEnvTex);
                mtl_enc_set_fs_smp(ctx, enc, 9u, ctx->envSampler);
                for (size_t i = 0; i < cmd_count; i++) {
                    FletchDrawCmd cmd = cmds[i];
                    if (!fletch_mtl_validate_cmd_indices(useStatic ? NULL : indices, vert_count, index_count, cmd)) continue;
                    id<MTLSamplerState> smp = nil;
                    id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                    if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) { tex = ctx->whiteTex; smp = ctx->samplers[0]; }
                    mtl_enc_set_fs_tex(ctx, enc, 0u, tex);
                    mtl_enc_set_fs_smp(ctx, enc, 0u, smp);
                    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                    indexCount:cmd.index_count
                                     indexType:MTLIndexTypeUInt32
                                   indexBuffer:ibuf
                             indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                                 instanceCount:(instances != NULL ? instance_count : 1u)];
                }
            }
            return 1;
        }
        uint32_t kind = useSkin ? 2u : (instances != NULL ? 1u : 0u);
        id<MTLRenderPipelineState> pso = get_builtin_3d_pso(ctx, kind, fi, bi, msaa, useHdr);
        if (pso == nil) return 0;
        mtl_enc_set_pso(ctx, enc, pso);
        mtl_enc_set_dss(ctx, enc, ctx->depthStates3d[ctx->depthTest3d <= 2u ? ctx->depthTest3d : 0u][ctx->depthWrite3d ? 1u : 0u]);
        mtl_enc_set_winding(ctx, enc, MTLWindingCounterClockwise);
        mtl_enc_set_cull(ctx, enc, ctx->cullMode3d == 1u ? MTLCullModeBack : (ctx->cullMode3d == 2u ? MTLCullModeFront : MTLCullModeNone));
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            FletchUniforms3D uCopy = *uniforms;
            uCopy.l3_cone[3] = useHdr ? 1.0f : 0.0f;
            size_t uOff = 0u;
            if (!mtl_alloc_ubuf(ctx, &uCopy, sizeof(FletchUniforms3D), &uOff)) return 0;
            id<MTLTexture> envTex = ctx->whiteTex;
            BOOL hasEnvTex = NO;
            if (ctx->envMapGen != 0u && (size_t)ctx->envMapSlot < ctx->texLen &&
                !ctx->texSlots[ctx->envMapSlot].is_depth &&
                !is_active_rt_tex_slot(ctx, ctx->envMapSlot, ctx->envMapGen)) {
                id<MTLSamplerState> unusedEnvSmp = ctx->envSampler;
                id<MTLTexture> candEnv = lookup_texture_and_sampler(ctx, ctx->envMapSlot, ctx->envMapGen, &unusedEnvSmp);
                if (candEnv != nil && candEnv != ctx->whiteTex) {
                    envTex = candEnv;
                    hasEnvTex = YES;
                }
            }
            uint8_t envMode = hasEnvTex ? 1u : 0u;
            if (!ctx->env3dRingValid || ctx->env3dRingMode != envMode) {
                FletchEnvShadowUniforms envCopy = ctx->env3d;
                if (hasEnvTex && envCopy.sky_zenith[3] > 0.5f) {
                    envCopy.sky_zenith[3] = 2.0f;
                }
                if (!mtl_alloc_ubuf(ctx, &envCopy, sizeof(FletchEnvShadowUniforms), &ctx->env3dRingOff)) return 0;
                ctx->env3dRingMode = envMode;
                ctx->env3dRingValid = 1u;
            }
            if (!ctx->ext3dRingValid || ctx->ext3dRingW != 0u || ctx->ext3dRingH != 0u) {
                if (!mtl_alloc_ubuf(ctx, &ctx->ext3d, sizeof(FletchExt3DUniforms), &ctx->ext3dRingOff)) return 0;
                ctx->ext3dRingW = 0u;
                ctx->ext3dRingH = 0u;
                ctx->ext3dRingValid = 1u;
            }
            id<MTLBuffer> ub = ctx->ubuf[uSlot];
            mtl_enc_set_vs_buf(ctx, enc, 0u, vbuf, voff);
            mtl_enc_set_vs_buf(ctx, enc, 1u, ub, uOff);
            if (instBuf != nil) {
                mtl_enc_set_vs_buf(ctx, enc, 2u, instBuf, instOff);
            }
            mtl_enc_set_vs_buf(ctx, enc, 3u, ub, ctx->env3dRingOff);
            mtl_enc_set_vs_buf(ctx, enc, 4u, ub, ctx->ext3dRingOff);
            if (useSkin) {
                mtl_enc_set_vs_buf(ctx, enc, 5u, staticSbuf, 0u);
                mtl_enc_set_vs_buf(ctx, enc, 6u, preBoneBuf, preBoneOff);
            }
            id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
            int pbrFlags = (int)(uniforms->camera_pos[3] + 0.5f);
            id<MTLTexture> nmTex = ctx->whiteTex;
            id<MTLTexture> mrTex = ctx->whiteTex;
            id<MTLTexture> emTex = ctx->whiteTex;
            id<MTLSamplerState> nmSmp = ctx->samplers[0];
            id<MTLSamplerState> mrSmp = ctx->samplers[0];
            id<MTLSamplerState> emSmp = ctx->samplers[0];
            if (pbrFlags != 0) {
                if ((pbrFlags & 1) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrNormalSlot, ctx->pbrNormalGen)) {
                    nmTex = lookup_texture_and_sampler(ctx, ctx->pbrNormalSlot, ctx->pbrNormalGen, &nmSmp);
                }
                if ((pbrFlags & 2) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrMrSlot, ctx->pbrMrGen)) {
                    mrTex = lookup_texture_and_sampler(ctx, ctx->pbrMrSlot, ctx->pbrMrGen, &mrSmp);
                }
                if ((pbrFlags & 4) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrEmSlot, ctx->pbrEmGen)) {
                    emTex = lookup_texture_and_sampler(ctx, ctx->pbrEmSlot, ctx->pbrEmGen, &emSmp);
                }
            }
            mtl_enc_set_fs_tex(ctx, enc, 1u, shTex);
            mtl_enc_set_fs_tex(ctx, enc, 2u, nmTex);
            mtl_enc_set_fs_tex(ctx, enc, 3u, mrTex);
            mtl_enc_set_fs_tex(ctx, enc, 4u, emTex);
            mtl_enc_set_fs_tex(ctx, enc, 5u, envTex);
            mtl_enc_set_fs_smp(ctx, enc, 1u, nmSmp);
            mtl_enc_set_fs_smp(ctx, enc, 2u, mrSmp);
            mtl_enc_set_fs_smp(ctx, enc, 3u, emSmp);
            mtl_enc_set_fs_smp(ctx, enc, 4u, ctx->envSampler);
            mtl_enc_set_fs_buf(ctx, enc, 0u, ub, ctx->env3dRingOff);
            mtl_enc_set_fs_buf(ctx, enc, 1u, ub, uOff);
            mtl_enc_set_fs_buf(ctx, enc, 2u, ub, ctx->ext3dRingOff);
            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (!fletch_mtl_validate_cmd_indices(useStatic ? NULL : indices, vert_count, index_count, cmd)) continue;
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                mtl_enc_set_fs_tex(ctx, enc, 0u, tex);
                mtl_enc_set_fs_smp(ctx, enc, 0u, smp);
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ibuf
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                             instanceCount:(instances != NULL ? instance_count : 1u)];
            }
        }
        return 1;
    }
}

int32_t FLETCH_MTL_FN(submit_batch_3d)(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchUniforms3D *uniforms
) {
    return submit_batch_3d_impl(handle, verts, vert_count, indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, nil, nil, nil, 0u, nil, 0u);
}

int32_t FLETCH_MTL_FN(submit_batch_3d_inst)(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (instance_count == 0u) return 1;
    if (instances == NULL) return 0;
    return submit_batch_3d_impl(handle, verts, vert_count, indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, nil, nil, nil, 0u, nil, 0u);
}

uint64_t FLETCH_MTL_FN(mesh_create)(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->device == nil) return 0u;
        size_t vbytes = vert_count * sizeof(FletchVertex3D);
        size_t ibytes = index_count * sizeof(uint32_t);
        BOOL uma = YES;
#if !TARGET_OS_IPHONE
        uma = ctx->device.hasUnifiedMemory;
#endif
        id<MTLBuffer> vb = nil;
        id<MTLBuffer> ib = nil;
        if (uma) {
            vb = [ctx->device newBufferWithBytes:verts length:vbytes options:MTLResourceStorageModeShared];
            if (vb == nil) return 0u;
            ib = [ctx->device newBufferWithBytes:indices length:ibytes options:MTLResourceStorageModeShared];
            if (ib == nil) return 0u;
        } else {
            id<MTLBuffer> svb = [ctx->device newBufferWithBytes:verts length:vbytes options:MTLResourceStorageModeShared];
            id<MTLBuffer> sib = [ctx->device newBufferWithBytes:indices length:ibytes options:MTLResourceStorageModeShared];
            vb = [ctx->device newBufferWithLength:vbytes options:MTLResourceStorageModePrivate];
            ib = [ctx->device newBufferWithLength:ibytes options:MTLResourceStorageModePrivate];
            if (svb == nil || sib == nil || vb == nil || ib == nil) return 0u;
            id<MTLCommandBuffer> bcb = [ctx->queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = bcb != nil ? [bcb blitCommandEncoder] : nil;
            if (blit == nil) return 0u;
            [blit copyFromBuffer:svb sourceOffset:0u toBuffer:vb destinationOffset:0u size:vbytes];
            [blit copyFromBuffer:sib sourceOffset:0u toBuffer:ib destinationOffset:0u size:ibytes];
            [blit endEncoding];
            [bcb commit];
        }
        uint32_t slot = 0u;
        if (ctx->meshFreeLen > 0u) {
            slot = ctx->meshFree[--ctx->meshFreeLen];
        } else {
            if (ctx->meshLen == ctx->meshCap) {
                size_t nc = ctx->meshCap == 0u ? 16u : ctx->meshCap * 2u;
                FletchMeshSlot *next = calloc(nc, sizeof(FletchMeshSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0u; i < ctx->meshLen; i++) {
                    next[i].vbuf = ctx->meshSlots[i].vbuf;
                    next[i].ibuf = ctx->meshSlots[i].ibuf;
                    next[i].tbuf = ctx->meshSlots[i].tbuf;
                    next[i].sbuf = ctx->meshSlots[i].sbuf;
                    for (int r = 0; r < FLETCH_RING_SLOTS; r++) {
                        next[i].vbufRing[r] = ctx->meshSlots[i].vbufRing[r];
                        next[i].ibufRing[r] = ctx->meshSlots[i].ibufRing[r];
                        next[i].ringDrawnSeq[r] = ctx->meshSlots[i].ringDrawnSeq[r];
                        ctx->meshSlots[i].vbufRing[r] = nil;
                        ctx->meshSlots[i].ibufRing[r] = nil;
                    }
                    next[i].activeRing = ctx->meshSlots[i].activeRing;
                    next[i].vertCount = ctx->meshSlots[i].vertCount;
                    next[i].indexCount = ctx->meshSlots[i].indexCount;
                    next[i].tangCount = ctx->meshSlots[i].tangCount;
                    next[i].skinCount = ctx->meshSlots[i].skinCount;
                    next[i].gen = ctx->meshSlots[i].gen;
                    next[i].alive = ctx->meshSlots[i].alive;
                    ctx->meshSlots[i].vbuf = nil;
                    ctx->meshSlots[i].ibuf = nil;
                    ctx->meshSlots[i].tbuf = nil;
                    ctx->meshSlots[i].sbuf = nil;
                }
                free(ctx->meshSlots);
                ctx->meshSlots = next;
                ctx->meshCap = nc;
            }
            if (ctx->meshLen >= UINT32_MAX) return 0u;
            slot = (uint32_t)ctx->meshLen++;
            ctx->meshSlots[slot].gen = 1u;
        }
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (s->gen == 0u) s->gen = 1u;
        s->vbuf = vb;
        s->ibuf = ib;
        s->tbuf = nil;
        s->sbuf = nil;
        for (int r = 0; r < FLETCH_RING_SLOTS; r++) {
            s->vbufRing[r] = nil;
            s->ibufRing[r] = nil;
            s->ringDrawnSeq[r] = 0u;
        }
        s->vbufRing[0] = vb;
        s->ibufRing[0] = ib;
        s->activeRing = 0u;
        s->vertCount = (uint32_t)vert_count;
        s->indexCount = (uint32_t)index_count;
        s->tangCount = 0u;
        s->skinCount = 0u;
        s->alive = 1u;
        return (uint64_t)slot | ((uint64_t)s->gen << 32u);
    }
}

int32_t FLETCH_MTL_FN(mesh_update)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->device == nil || (size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        uint64_t done = ctx->epochObj != nil
            ? __atomic_load_n(&ctx->epochObj->completed, __ATOMIC_ACQUIRE)
            : 0u;
        uint32_t chosen = UINT32_MAX;
        for (uint32_t k = 0u; k < FLETCH_RING_SLOTS; k++) {
            uint32_t cand = (s->activeRing + k) % FLETCH_RING_SLOTS;
            if (s->ringDrawnSeq[cand] <= done) {
                chosen = cand;
                break;
            }
        }
        int forceAlloc = 0;
        if (chosen == UINT32_MAX) {
            chosen = (s->activeRing + 1u) % FLETCH_RING_SLOTS;
            forceAlloc = 1;
        }
        size_t vb_bytes = vert_count * sizeof(FletchVertex3D);
        size_t ib_bytes = index_count * sizeof(uint32_t);
        id<MTLBuffer> curVb = s->vbufRing[chosen];
        id<MTLBuffer> curIb = s->ibufRing[chosen];
        id<MTLBuffer> newVb = nil;
        id<MTLBuffer> newIb = nil;
        int needVb = forceAlloc || !(curVb != nil && curVb.storageMode == MTLStorageModeShared && curVb.contents != NULL && curVb.length >= vb_bytes);
        int needIb = forceAlloc || !(curIb != nil && curIb.storageMode == MTLStorageModeShared && curIb.contents != NULL && curIb.length >= ib_bytes);
        if (needVb) {
            newVb = [ctx->device newBufferWithBytes:verts length:vb_bytes options:MTLResourceStorageModeShared];
            if (newVb == nil) return 0;
        }
        if (needIb) {
            newIb = [ctx->device newBufferWithBytes:indices length:ib_bytes options:MTLResourceStorageModeShared];
            if (newIb == nil) return 0;
        }
        if (needVb) {
            s->vbufRing[chosen] = newVb;
        } else {
            memcpy(curVb.contents, verts, vb_bytes);
        }
        if (needIb) {
            s->ibufRing[chosen] = newIb;
        } else {
            memcpy(curIb.contents, indices, ib_bytes);
        }
        if (forceAlloc) {
            s->ringDrawnSeq[chosen] = 0u;
        }
        s->activeRing = chosen;
        s->vbuf = s->vbufRing[chosen];
        s->ibuf = s->ibufRing[chosen];
        if (s->vertCount != (uint32_t)vert_count) {
            s->sbuf = nil;
            s->skinCount = 0u;
        }
        s->tbuf = nil;
        s->tangCount = 0u;
        s->vertCount = (uint32_t)vert_count;
        s->indexCount = (uint32_t)index_count;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(mesh_destroy)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        s->vbuf = nil;
        s->ibuf = nil;
        s->tbuf = nil;
        s->sbuf = nil;
        for (int r = 0; r < FLETCH_RING_SLOTS; r++) {
            s->vbufRing[r] = nil;
            s->ibufRing[r] = nil;
            s->ringDrawnSeq[r] = 0u;
        }
        s->activeRing = 0u;
        s->vertCount = 0u;
        s->indexCount = 0u;
        s->tangCount = 0u;
        s->skinCount = 0u;
        s->alive = 0u;
        s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : (s->gen + 1u);
        if (ctx->meshFreeLen == ctx->meshFreeCap) {
            size_t nc = ctx->meshFreeCap == 0u ? 16u : ctx->meshFreeCap * 2u;
            uint32_t *nf = realloc(ctx->meshFree, nc * sizeof(uint32_t));
            if (nf == NULL) return 1;
            ctx->meshFree = nf;
            ctx->meshFreeCap = nc;
        }
        ctx->meshFree[ctx->meshFreeLen++] = slot;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(mesh_valid)(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->meshLen) return 0;
    FletchMeshSlot *s = &ctx->meshSlots[slot];
    return (s->alive && s->gen == gen && s->vbuf != nil && s->ibuf != nil) ? 1 : 0;
}

void FLETCH_MTL_FN(set_pending_tangents)(uint64_t handle, const float *tangs, size_t vec4_count) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (tangs == NULL || vec4_count == 0u) {
        ctx->pendingTangCount = 0u;
        return;
    }
    if (vec4_count > SIZE_MAX / (4u * sizeof(float))) return;
    size_t vcount = vec4_count;
    size_t nfloats = vcount * 4u;
    if (nfloats > ctx->pendingTangCap) {
        float *nf = realloc(ctx->pendingTangs, nfloats * sizeof(float));
        if (nf == NULL) { ctx->pendingTangCount = 0u; return; }
        ctx->pendingTangs = nf;
        ctx->pendingTangCap = nfloats;
    }
    memcpy(ctx->pendingTangs, tangs, nfloats * sizeof(float));
    ctx->pendingTangCount = vcount;
}

int32_t FLETCH_MTL_FN(mesh_set_tangents)(uint64_t handle, uint32_t slot, uint32_t gen, const float *tangs, size_t vec4_count) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->device == nil || (size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        if (tangs == NULL || vec4_count == 0u) {
            s->tbuf = nil;
            s->tangCount = 0u;
            return 1;
        }
        size_t vcount = vec4_count;
        if (vcount > UINT32_MAX || vcount > SIZE_MAX / (4u * sizeof(float))) return 0;
        size_t tbytes = vcount * 4u * sizeof(float);
        id<MTLBuffer> tb = [ctx->device newBufferWithBytes:tangs length:tbytes options:MTLResourceStorageModeShared];
        if (tb == nil) return 0;
        s->tbuf = tb;
        s->tangCount = (uint32_t)vcount;
        return 1;
    }
}

void FLETCH_MTL_FN(set_pending_skin_palette)(uint64_t handle, const float *bones, size_t float_count) {
    if (handle == 0u) return;
    FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
    if (bones == NULL || float_count < 16u) {
        ctx->pendingSkinCount = 0u;
        return;
    }
    size_t active = float_count / 16u;
    if (active > 64u) active = 64u;
    for (size_t i = 0u; i < active; i++) {
        float *dst = &ctx->pendingSkinBones[i * 16u];
        const float *src = &bones[i * 16u];
        int finite = 1;
        for (int k = 0; k < 16; k++) {
            if (!isfinite(src[k])) { finite = 0; break; }
        }
        if (finite) {
            memcpy(dst, src, 16u * sizeof(float));
        } else {
            memset(dst, 0, 16u * sizeof(float));
            dst[0] = 1.0f; dst[5] = 1.0f; dst[10] = 1.0f; dst[15] = 1.0f;
        }
    }
    size_t prevTail = (size_t)ctx->pendingSkinTail;
    for (size_t i = active; i < prevTail; i++) {
        float *dst = &ctx->pendingSkinBones[i * 16u];
        memset(dst, 0, 16u * sizeof(float));
        dst[0] = 1.0f; dst[5] = 1.0f; dst[10] = 1.0f; dst[15] = 1.0f;
    }
    ctx->pendingSkinTail = (uint32_t)active;
    ctx->pendingSkinCount = (uint32_t)active;
}

int32_t FLETCH_MTL_FN(mesh_set_skin)(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *joints,
    size_t joint_count,
    const float *weights,
    size_t weight_count
) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (ctx->device == nil || (size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        if (joints == NULL || joint_count == 0u || weights == NULL || weight_count == 0u) {
            s->sbuf = nil;
            s->skinCount = 0u;
            return 1;
        }
        size_t vcount = (size_t)s->vertCount;
        if (vcount == 0u || vcount > SIZE_MAX / 4u || vcount > SIZE_MAX / sizeof(FletchSkinVert)) return 0;
        size_t need = vcount * 4u;
        if (joint_count != need || weight_count != need) return 0;
        size_t sbytes = vcount * sizeof(FletchSkinVert);
        FletchSkinVert *tmp = malloc(sbytes);
        if (tmp == NULL) return 0;
        for (size_t i = 0u; i < vcount; i++) {
            size_t b = i * 4u;
            uint8_t j0 = joints[b] < 64u ? joints[b] : 0u;
            uint8_t j1 = joints[b + 1u] < 64u ? joints[b + 1u] : 0u;
            uint8_t j2 = joints[b + 2u] < 64u ? joints[b + 2u] : 0u;
            uint8_t j3 = joints[b + 3u] < 64u ? joints[b + 3u] : 0u;
            float w0 = (joints[b] < 64u && isfinite(weights[b]) && weights[b] > 0.0f) ? weights[b] : 0.0f;
            float w1 = (joints[b + 1u] < 64u && isfinite(weights[b + 1u]) && weights[b + 1u] > 0.0f) ? weights[b + 1u] : 0.0f;
            float w2 = (joints[b + 2u] < 64u && isfinite(weights[b + 2u]) && weights[b + 2u] > 0.0f) ? weights[b + 2u] : 0.0f;
            float w3 = (joints[b + 3u] < 64u && isfinite(weights[b + 3u]) && weights[b + 3u] > 0.0f) ? weights[b + 3u] : 0.0f;
            float wsum = w0 + w1 + w2 + w3;
            if (isfinite(wsum) && wsum > 1e-6f) {
                float inv_w = 1.0f / wsum;
                tmp[i] = (FletchSkinVert){ j0, j1, j2, j3, w0 * inv_w, w1 * inv_w, w2 * inv_w, w3 * inv_w };
            } else {
                tmp[i] = (FletchSkinVert){ 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, 0.0f };
            }
        }
        id<MTLBuffer> sb = [ctx->device newBufferWithBytes:tmp length:sbytes options:MTLResourceStorageModeShared];
        free(tmp);
        if (sb == nil) return 0;
        s->sbuf = sb;
        s->skinCount = (uint32_t)vcount;
        return 1;
    }
}

int32_t FLETCH_MTL_FN(submit_mesh_3d)(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
) {
    if (handle == 0u || uniforms == NULL) {
        if (handle != 0u) {
            FLETCH_MTL_CTX *ctx_c = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
            ctx_c->pendingSkinCount = 0u;
        }
        return 0;
    }
    if (instance_count == 0u) {
        FLETCH_MTL_CTX *ctx_c = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx_c->pendingSkinCount = 0u;
        return 1;
    }
    if (instances == NULL) {
        FLETCH_MTL_CTX *ctx_c = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        ctx_c->pendingSkinCount = 0u;
        return 0;
    }
    id<MTLBuffer> vbuf = nil;
    id<MTLBuffer> ibuf = nil;
    id<MTLBuffer> tbuf = nil;
    id<MTLBuffer> sbuf = nil;
    uint32_t vcount = 0u;
    uint32_t icount = 0u;
    uint32_t tcount = 0u;
    uint32_t scount = 0u;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (!ctx) return 0;
        if (mesh_gen == 0u || (size_t)mesh_slot >= ctx->meshLen) { ctx->pendingSkinCount = 0u; return 1; }
        FletchMeshSlot *s = &ctx->meshSlots[mesh_slot];
        if (!s->alive || s->gen != mesh_gen || s->vbuf == nil || s->ibuf == nil) { ctx->pendingSkinCount = 0u; return 1; }
        vbuf = s->vbuf;
        ibuf = s->ibuf;
        tbuf = s->tbuf;
        sbuf = s->sbuf;
        vcount = s->vertCount;
        icount = s->indexCount;
        tcount = s->tangCount;
        scount = s->skinCount;
        s->ringDrawnSeq[s->activeRing] = ctx->frameSeq;
    }
    FletchDrawCmd cmd = { 0u, icount, tex_slot, tex_gen };
    return submit_batch_3d_impl(handle, NULL, vcount, NULL, icount, &cmd, 1u, instances, instance_count, uniforms, vbuf, ibuf, tbuf, tcount, sbuf, scount);
}

int32_t FLETCH_MTL_FN(end_frame)(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
        int32_t flushOk = FLETCH_MTL_FN(flush_2d)(handle);
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        end_active_encoder(ctx);
        ctx->lastFrameEncoderCount = ctx->frameEncoderCount;
        ctx->frameEncoderCount = 0u;
        if (!flushOk) {
            FLETCH_MTL_FN(clear_2d)(handle);
        }
        BOOL clearOk = (flushOk != 0);
        if (clearOk && (ctx->pendingClear || !ctx->hasSubmitted)) {
            clearOk = encode_empty_clear(ctx);
        }
        if (clearOk && ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        int32_t ok = clearOk ? 1 : 0;
        if (clearOk && !ctx->offscreen && ctx->currentDrawable != nil && ctx->currentCmdBuf == nil) {
            ok = 0;
        }
        if (ok != 0 && ctx->currentCmdBuf != nil) {
            id<MTLCommandBuffer> cb = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            if (!ctx->offscreen && ctx->currentDrawable != nil) {
                [cb presentDrawable:ctx->currentDrawable];
            }
            uint64_t cbSeq = ctx->frameSeq;
            FletchEpoch *ep = ctx->epochObj;
            if (ctx->semAcquired && ctx->frameSem != nil) {
                dispatch_semaphore_t sem = ctx->frameSem;
                [cb addCompletedHandler:^(id<MTLCommandBuffer> _Nonnull completed) {
                    (void)completed;
                    fletch_epoch_advance(ep, cbSeq);
                    dispatch_semaphore_signal(sem);
                }];
                ctx->semAcquired = NO;
            } else if (ep != nil) {
                [cb addCompletedHandler:^(id<MTLCommandBuffer> _Nonnull completed) {
                    (void)completed;
                    fletch_epoch_advance(ep, cbSeq);
                }];
            }
            [cb commit];
            ctx->frameSeq += 1u;
            ctx->lastSubmittedCmdBuf = cb;
        } else {
            FLETCH_MTL_FN(clear_2d)(handle);
            ctx->currentCmdBuf = nil;
            if (ctx->semAcquired && ctx->frameSem != nil) {
                dispatch_semaphore_signal(ctx->frameSem);
                ctx->semAcquired = NO;
            }
        }
        ctx->currentDrawable = nil;
        ctx->frameOpen = NO;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->pendingStencilClear = NO;
        ctx->hasSubmitted = NO;
        return ok;
    }
}

static uint8_t fletch_f16_to_u8(uint16_t h) {
    uint32_t sign = (uint32_t)(h >> 15);
    uint32_t exp = (uint32_t)((h >> 10) & 0x1Fu);
    uint32_t mant = (uint32_t)(h & 0x3FFu);
    if (sign != 0u) return 0u;
    if (exp == 31u) return (mant == 0u) ? 255u : 0u;
    float f = 0.0f;
    if (exp == 0u) {
        if (mant == 0u) return 0u;
        f = ldexpf((float)mant, -24);
    } else {
        f = ldexpf((float)(mant | 0x400u), (int)exp - 25);
    }
    if (f <= 0.0f) return 0u;
    if (f >= 1.0f) return 255u;
    return (uint8_t)(f * 255.0f + 0.5f);
}

static int32_t metal_readback_tex_rgba8(
    FLETCH_MTL_CTX *ctx,
    id<MTLTexture> readTex,
    uint8_t *out_rgba,
    size_t out_len
) {
    if (ctx == nil || readTex == nil || out_rgba == NULL || readTex.sampleCount > 1u) return 0;
    if (readTex.storageMode == MTLStorageModeMemoryless) return 0;
    NSUInteger tw = readTex.width;
    NSUInteger th = readTex.height;
    if (tw == 0u || th == 0u || (size_t)tw > SIZE_MAX / 4u || (size_t)th > SIZE_MAX / 4u / (size_t)tw) return 0;
    size_t dstRowBytes = (size_t)tw * 4u;
    size_t dstNeeded = dstRowBytes * (size_t)th;
    if (out_len < dstNeeded) return 0;

    MTLPixelFormat pf = readTex.pixelFormat;
    size_t bpp = 0u;
    if (pf == MTLPixelFormatRGBA8Unorm || pf == MTLPixelFormatBGRA8Unorm) {
        bpp = 4u;
    } else if (pf == MTLPixelFormatRGBA16Float) {
        bpp = 8u;
    } else {
        return 0;
    }
    if ((size_t)tw > SIZE_MAX / bpp || (size_t)th > SIZE_MAX / bpp / (size_t)tw) return 0;
    size_t srcRowBytes = (size_t)tw * bpp;
    size_t srcNeeded = srcRowBytes * (size_t)th;

    if (readTex.storageMode == MTLStorageModePrivate) {
        id<MTLBuffer> stg = [ctx->device newBufferWithLength:srcNeeded options:MTLResourceStorageModeShared];
        if (stg == nil) return 0;
        id<MTLCommandBuffer> bcb = [ctx->queue commandBuffer];
        if (bcb == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [bcb blitCommandEncoder];
        if (blit == nil) return 0;
        [blit copyFromTexture:readTex
                  sourceSlice:0
                  sourceLevel:0
                 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(tw, th, 1)
                     toBuffer:stg
            destinationOffset:0
       destinationBytesPerRow:srcRowBytes
     destinationBytesPerImage:srcNeeded];
        [blit endEncoding];
        [bcb commit];
        [bcb waitUntilCompleted];
        if (bcb.status != MTLCommandBufferStatusCompleted) return 0;
        if (bpp == 8u) {
            const uint16_t *src = (const uint16_t *)stg.contents;
            size_t count = (size_t)tw * (size_t)th * 4u;
            for (size_t i = 0u; i < count; i++) out_rgba[i] = fletch_f16_to_u8(src[i]);
        } else {
            memcpy(out_rgba, stg.contents, dstNeeded);
        }
    } else {
#if !TARGET_OS_IPHONE
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        if (readTex.storageMode == MTLStorageModeManaged) {
            id<MTLCommandBuffer> bcb = [ctx->queue commandBuffer];
            if (bcb == nil) return 0;
            id<MTLBlitCommandEncoder> blit = [bcb blitCommandEncoder];
            if (blit == nil) return 0;
            [blit synchronizeResource:readTex];
            [blit endEncoding];
            [bcb commit];
            [bcb waitUntilCompleted];
            if (bcb.status != MTLCommandBufferStatusCompleted) return 0;
        }
#pragma clang diagnostic pop
#endif
        if (bpp == 8u) {
            uint16_t *tmp = (uint16_t *)malloc(srcNeeded);
            if (tmp == NULL) return 0;
            [readTex getBytes:tmp
                  bytesPerRow:srcRowBytes
                   fromRegion:MTLRegionMake2D(0, 0, tw, th)
                  mipmapLevel:0];
            size_t count = (size_t)tw * (size_t)th * 4u;
            for (size_t i = 0u; i < count; i++) out_rgba[i] = fletch_f16_to_u8(tmp[i]);
            free(tmp);
        } else {
            [readTex getBytes:out_rgba
                  bytesPerRow:srcRowBytes
                   fromRegion:MTLRegionMake2D(0, 0, tw, th)
                  mipmapLevel:0];
        }
    }
    if (pf == MTLPixelFormatBGRA8Unorm) {
        for (size_t i = 0u; i < dstNeeded; i += 4u) {
            uint8_t tmp = out_rgba[i];
            out_rgba[i] = out_rgba[i + 2u];
            out_rgba[i + 2u] = tmp;
        }
    }
    return 1;
}

int32_t FLETCH_MTL_FN(offscreen_readback)(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) {
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        if (!ctx->offscreen || ctx->offscreenTex == nil || ctx->rtDepth > 0) {
            return 0;
        }
        if (ctx->width == 0u || ctx->height == 0u || (size_t)ctx->width > SIZE_MAX / 4u || (size_t)ctx->height > SIZE_MAX / 4u / (size_t)ctx->width) {
            return 0;
        }
        size_t needed = (size_t)ctx->width * 4u * (size_t)ctx->height;
        if (out_len < needed) {
            return 0;
        }
        if (ctx->stagedIndexCount > 0u || ctx->pendingClear || ctx->currentCmdBuf != nil) {
            if (!FLETCH_MTL_FN(end_frame)(handle)) {
                return 0;
            }
        } else {
            end_active_encoder(ctx);
        }
        if (ctx->lastSubmittedCmdBuf != nil) {
            id<MTLCommandBuffer> last = ctx->lastSubmittedCmdBuf;
            ctx->lastSubmittedCmdBuf = nil;
            [last waitUntilCompleted];
            if (last.status != MTLCommandBufferStatusCompleted) return 0;
        }
        return metal_readback_tex_rgba8(ctx, ctx->offscreenTex, out_rgba, out_len);
    }
}

uint64_t FLETCH_MTL_FN(window_readback_size)(uint64_t handle) {
    if (handle == 0u) return 0u;
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        id<MTLTexture> readTex = nil;
        if (ctx->offscreen) {
            if (ctx->rtDepth > 0) return 0u;
            readTex = ctx->offscreenTex;
        } else {
            mtl_ensure_layer_readable(ctx);
            id<MTLTexture> target = active_target_texture(ctx);
            if (target == nil) return 0u;
            readTex = target;
            if (ctx->rtDepth > 0) {
                int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
                if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
                    FletchRtSlot *rt = &ctx->rtSlots[rti];
                    if (rt->msaaSamples > 1u && rt->msaaColorTex != nil &&
                        (size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive &&
                        ctx->texSlots[rt->tex_slot].gen == rt->tex_gen) {
                        readTex = ctx->texSlots[rt->tex_slot].tex;
                    }
                }
            }
        }
        if (readTex == nil || readTex.sampleCount > 1u) return 0u;
        NSUInteger tw = readTex.width;
        NSUInteger th = readTex.height;
        if (tw == 0u || th == 0u || tw > 0xFFFFFFFFu || th > 0xFFFFFFFFu) return 0u;
        return (((uint64_t)tw) << 32u) | ((uint64_t)th);
    }
}

int32_t FLETCH_MTL_FN(window_readback)(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) {
        return 0;
    }
    if (!FLETCH_MTL_FN(flush_2d)(handle)) {
        FLETCH_MTL_FN(clear_2d)(handle);
        return 0;
    }
    @autoreleasepool {
        FLETCH_MTL_CTX *ctx = (__bridge FLETCH_MTL_CTX *)(void *)(uintptr_t)handle;
        end_active_encoder(ctx);
        if (ctx->offscreen) {
            return FLETCH_MTL_FN(offscreen_readback)(handle, out_rgba, out_len);
        }
        mtl_ensure_layer_readable(ctx);
        id<MTLTexture> target = active_target_texture(ctx);
        if (target == nil) return 0;
        id<MTLTexture> readTex = target;
        if (ctx->rtDepth > 0) {
            int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
            if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
                FletchRtSlot *rt = &ctx->rtSlots[rti];
                if (rt->msaaSamples > 1u && rt->msaaColorTex != nil &&
                    (size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive &&
                    ctx->texSlots[rt->tex_slot].gen == rt->tex_gen) {
                    readTex = ctx->texSlots[rt->tex_slot].tex;
                }
            }
        }
        if (readTex == nil || readTex.sampleCount > 1u || readTex.framebufferOnly) return 0;
        NSUInteger tw = readTex.width;
        NSUInteger th = readTex.height;
        if (tw == 0u || th == 0u || (size_t)tw > SIZE_MAX / 4u || (size_t)th > SIZE_MAX / 4u / (size_t)tw) return 0;
        size_t needed = (size_t)tw * 4u * (size_t)th;
        if (out_len < needed) return 0;
        if (active_pending_clear(ctx) || (ctx->rtDepth == 0 && !ctx->hasSubmitted)) {
            if (!encode_empty_clear(ctx)) return 0;
        }
        if (ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (ctx->currentCmdBuf != nil) {
            id<MTLCommandBuffer> cb = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            ctx->lastSubmittedCmdBuf = nil;
            uint64_t cbSeq = ctx->frameSeq;
            FletchEpoch *ep = ctx->epochObj;
            [cb addCompletedHandler:^(id<MTLCommandBuffer> _Nonnull completed) {
                (void)completed;
                if (ep != nil) fletch_epoch_advance(ep, cbSeq);
            }];
            [cb commit];
            [cb waitUntilCompleted];
            fletch_epoch_advance(ep, cbSeq);
            ctx->frameSeq += 1u;
            if (cb.status != MTLCommandBufferStatusCompleted) return 0;
        }
        if (ctx->lastSubmittedCmdBuf != nil) {
            id<MTLCommandBuffer> last = ctx->lastSubmittedCmdBuf;
            ctx->lastSubmittedCmdBuf = nil;
            [last waitUntilCompleted];
            if (last.status != MTLCommandBufferStatusCompleted) return 0;
        }
        return metal_readback_tex_rgba8(ctx, readTex, out_rgba, out_len);
    }
}

#endif // FLETCH_MTL_*
