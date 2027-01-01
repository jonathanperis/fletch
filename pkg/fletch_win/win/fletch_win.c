// Windows native backend shim: Win32 + D3D11 (WARP fallback) + HLSL 5.0 + WASAPI + XInput.
#include "fletch_win.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <commdlg.h>
#include <imm.h>
#include <shellapi.h>
#include <mmreg.h>
#include <audioclient.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <mmdeviceapi.h>
#include <objbase.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <xinput.h>

#include "fletch_spsc_audio.h"

#define FLETCH_WIN_EV_CAP 512u
#define FLETCH_WIN_EV_KEY_DOWN 1u
#define FLETCH_WIN_EV_KEY_UP 2u
#define FLETCH_WIN_EV_KEY_REPEAT 3u
#define FLETCH_WIN_EV_CHAR 4u
#define FLETCH_WIN_EV_MOUSE_DOWN 5u
#define FLETCH_WIN_EV_MOUSE_UP 6u
#define FLETCH_WIN_EV_MOUSE_MOVE 7u
#define FLETCH_WIN_EV_MOUSE_WHEEL 8u
#define FLETCH_WIN_EV_RESIZE 9u
#define FLETCH_WIN_EV_CLOSE 10u

static const GUID kFletchClsidMMDeviceEnumerator = {
    0xbcde0395u, 0xe52fu, 0x467cu, { 0x8eu, 0x3du, 0xc4u, 0x57u, 0x92u, 0x91u, 0x69u, 0x2eu }
};
static const GUID kFletchIidIMMDeviceEnumerator = {
    0xa95664d2u, 0x9614u, 0x4f35u, { 0xa7u, 0x46u, 0xdeu, 0x8du, 0xb6u, 0x36u, 0x17u, 0xe6u }
};
static const GUID kFletchIidIUnknown = {
    0x00000000u, 0x0000u, 0x0000u, { 0xc0u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x46u }
};
static const GUID kFletchIidIMMNotificationClient = {
    0x7991eec9u, 0x7e89u, 0x4d85u, { 0x83u, 0x90u, 0x6cu, 0x70u, 0x3cu, 0xecu, 0x60u, 0xc0u }
};
static const GUID kFletchIidIAudioClient = {
    0x1cb9ad4cu, 0xdbfau, 0x4c32u, { 0xb1u, 0x78u, 0xc2u, 0xf5u, 0x68u, 0xa7u, 0x03u, 0xb2u }
};
static const GUID kFletchIidIAudioRenderClient = {
    0xf294acfcu, 0x3146u, 0x4483u, { 0xa7u, 0xbfu, 0xadu, 0xdcu, 0xa7u, 0xc2u, 0x60u, 0xe2u }
};
static const GUID kFletchSubtypeIeeeFloat = {
    0x00000003u, 0x0000u, 0x0010u, { 0x80u, 0x00u, 0x00u, 0xaau, 0x00u, 0x38u, 0x9bu, 0x71u }
};
static const GUID kFletchIidID3D11Texture2D = {
    0x6f15aaf2u, 0xd208u, 0x4e89u, { 0x9au, 0xb4u, 0x48u, 0x95u, 0x35u, 0xd3u, 0x4fu, 0x9cu }
};

static const char *const kFletchHlsl2D =
    "cbuffer U2D : register(b0) {\n"
    "    float viewport_w;\n"
    "    float viewport_h;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "struct VSIn {\n"
    "    float2 pos : POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos : SV_POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "VSOut vs_main(VSIn v) {\n"
    "    VSOut o;\n"
    "    float nx = (v.pos.x / viewport_w) * 2.0 - 1.0;\n"
    "    float ny = 1.0 - (v.pos.y / viewport_h) * 2.0;\n"
    "    o.pos = float4(nx, ny, 0.0, 1.0);\n"
    "    o.uv = v.uv;\n"
    "    o.col = v.col;\n"
    "    return o;\n"
    "}\n";

#define FLETCH_HLSL_CB_ENV \
    "cbuffer CBEnv : register(b1) {\n" \
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n" \
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n" \
    "};\n"

#define FLETCH_HLSL_CB_COMMON \
    FLETCH_HLSL_CB_ENV \
    "cbuffer CBExt3D : register(b2) {\n" \
    "    float4 ext_pbr;\n" \
    "    float4 ext_sss;\n" \
    "    float4 ext_fog_color_mode;\n" \
    "    float4 ext_fog_params;\n" \
    "    float4 ext_fog_height;\n" \
    "    float4 ext_lvp1_x; float4 ext_lvp1_y; float4 ext_lvp1_z; float4 ext_lvp1_w;\n" \
    "    float4 ext_csm_params;\n" \
    "    float4 ext_extra_meta;\n" \
    "    float4 ext_extra_lights[48];\n" \
    "    float4 ext_sheen_color_rough;\n" \
    "};\n"

#define FLETCH_HLSL_EXT_ACTIVE \
    "bool ext_is_active() {\n" \
    "    return ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0 ||\n" \
    "           (ext_sheen_color_rough.x + ext_sheen_color_rough.y + ext_sheen_color_rough.z) > 0.0 ||\n" \
    "           ext_fog_color_mode.w > 0.5 || ext_extra_meta.x > 0.5 ||\n" \
    "           ext_csm_params.x > 0.5 || ext_csm_params.z > 0.0;\n" \
    "}\n"

static const char *const kFletchHlsl3D =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    FLETCH_HLSL_CB_COMMON
    FLETCH_HLSL_EXT_ACTIVE
    "struct VSIn {\n"
    "    float3 pos : POSITION;\n"
    "    float3 nrm : NORMAL;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 srgb_to_lin3(float3 c) {\n"
    "    float3 cl = saturate(c);\n"
    "    return float3(cl.x <= 0.04045 ? cl.x / 12.92 : pow((cl.x + 0.055) / 1.055, 2.4), cl.y <= 0.04045 ? cl.y / 12.92 : pow((cl.y + 0.055) / 1.055, 2.4), cl.z <= 0.04045 ? cl.z / 12.92 : pow((cl.z + 0.055) / 1.055, 2.4));\n"
    "}\n"
    "float3 eval_light(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_factor, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "VSOut vs_main(VSIn v) {\n"
    "    VSOut o;\n"
    "    o.pos = mvp_x * v.pos.x + mvp_y * v.pos.y + mvp_z * v.pos.z + mvp_w;\n"
    "    o.uv = v.uv;\n"
    "    o.wpos = v.pos;\n"
    "    float3 base_rgb = v.col.rgb * mat_albedo.rgb;\n"
    "    float base_a = v.col.a * mat_albedo.a;\n"
    "    float nl = length(v.nrm);\n"
    "    float3 nn = (nl > 1e-8) ? (v.nrm / nl) : float3(0.0, 0.0, 0.0);\n"
    "    o.wnrm = nn;\n"
    "    float3 vd = camera_pos.xyz - v.pos;\n"
    "    float vl = length(vd);\n"
    "    float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 0.0);\n"
    "    float metal = saturate(mat_pbr.x);\n"
    "    float sm = saturate(1.0 - mat_pbr.y);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diff_factor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || ext_is_active()) {\n"
    "        o.other = float3(0.0, 0.0, 0.0);\n"
    "        o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "    } else {\n"
    "        bool v_hdr = (l3_cp.w > 0.5);\n"
    "        float3 v_base = v_hdr ? srgb_to_lin3(base_rgb) : base_rgb;\n"
    "        float3 v_em = v_hdr ? srgb_to_lin3(mat_emissive.rgb) : mat_emissive.rgb;\n"
    "        float3 spec_tint = float3(1.0, 1.0, 1.0) + (v_base - float3(1.0, 1.0, 1.0)) * metal;\n"
    "        float3 other = v_base * (ambient.rgb * max(ambient.w, 0.0));\n"
    "        float3 dir0 = eval_light(v.pos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        other += v_em * max(mat_pbr.w, 0.0);\n"
    "        if (shadow_params.x < 0.5) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = v_hdr ? 65504.0 : 1.0;\n"
    "            o.other = (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "        } else {\n"
    "            o.other = other;\n"
    "            o.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    o.base_rgb = base_rgb;\n"
    "    o.alpha = saturate(base_a);\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlsl3DInst =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    FLETCH_HLSL_CB_COMMON
    FLETCH_HLSL_EXT_ACTIVE
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn {\n"
    "    float3 pos : POSITION;\n"
    "    float3 nrm : NORMAL;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "    uint iid   : SV_InstanceID;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 srgb_to_lin3(float3 c) {\n"
    "    float3 cl = saturate(c);\n"
    "    return float3(cl.x <= 0.04045 ? cl.x / 12.92 : pow((cl.x + 0.055) / 1.055, 2.4), cl.y <= 0.04045 ? cl.y / 12.92 : pow((cl.y + 0.055) / 1.055, 2.4), cl.z <= 0.04045 ? cl.z / 12.92 : pow((cl.z + 0.055) / 1.055, 2.4));\n"
    "}\n"
    "float3 eval_light(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_factor, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "VSOut vs_main(VSIn v) {\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * v.pos.x + ins.my * v.pos.y + ins.mz * v.pos.z + ins.mw).xyz;\n"
    "    float3 _c0 = ins.mx.xyz; float3 _c1 = ins.my.xyz; float3 _c2 = ins.mz.xyz;\n"
    "    float3 _cof0 = cross(_c1, _c2); float3 _cof1 = cross(_c2, _c0); float3 _cof2 = cross(_c0, _c1);\n"
    "    float _det = dot(_c0, _cof0);\n"
    "    float3 wn = _cof0 * v.nrm.x + _cof1 * v.nrm.y + _cof2 * v.nrm.z;\n"
    "    if (_det < 0.0) wn = -wn;\n"
    "    VSOut o;\n"
    "    o.pos = mvp_x * wpos.x + mvp_y * wpos.y + mvp_z * wpos.z + mvp_w;\n"
    "    o.uv = v.uv;\n"
    "    o.wpos = wpos;\n"
    "    float4 vcol = v.col * ins.tint;\n"
    "    float3 base_rgb = vcol.rgb * mat_albedo.rgb;\n"
    "    float base_a = vcol.a * mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    float3 nn = (nl > 1e-8) ? (wn / nl) : float3(0.0, 0.0, 0.0);\n"
    "    o.wnrm = nn;\n"
    "    float3 vd = camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 0.0);\n"
    "    float metal = saturate(mat_pbr.x);\n"
    "    float sm = saturate(1.0 - mat_pbr.y);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diff_factor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || ext_is_active()) {\n"
    "        o.other = float3(0.0, 0.0, 0.0);\n"
    "        o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "    } else {\n"
    "        bool v_hdr = (l3_cp.w > 0.5);\n"
    "        float3 v_base = v_hdr ? srgb_to_lin3(base_rgb) : base_rgb;\n"
    "        float3 v_em = v_hdr ? srgb_to_lin3(mat_emissive.rgb) : mat_emissive.rgb;\n"
    "        float3 spec_tint = float3(1.0, 1.0, 1.0) + (v_base - float3(1.0, 1.0, 1.0)) * metal;\n"
    "        float3 other = v_base * (ambient.rgb * max(ambient.w, 0.0));\n"
    "        float3 dir0 = eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        other += v_em * max(mat_pbr.w, 0.0);\n"
    "        if (shadow_params.x < 0.5) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = v_hdr ? 65504.0 : 1.0;\n"
    "            o.other = (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "        } else {\n"
    "            o.other = other;\n"
    "            o.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    o.base_rgb = base_rgb;\n"
    "    o.alpha = saturate(base_a);\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlsl3DSkinInst =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    FLETCH_HLSL_CB_COMMON
    "cbuffer CBSkinBones : register(b4) {\n"
    "    float4 f3d_bone_cols[256];\n"
    "};\n"
    FLETCH_HLSL_EXT_ACTIVE
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn {\n"
    "    float3 pos : POSITION;\n"
    "    float3 nrm : NORMAL;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "    uint4  joints  : BLENDINDICES0;\n"
    "    float4 weights : BLENDWEIGHT0;\n"
    "    uint iid   : SV_InstanceID;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 srgb_to_lin3(float3 c) {\n"
    "    float3 cl = saturate(c);\n"
    "    return float3(cl.x <= 0.04045 ? cl.x / 12.92 : pow((cl.x + 0.055) / 1.055, 2.4), cl.y <= 0.04045 ? cl.y / 12.92 : pow((cl.y + 0.055) / 1.055, 2.4), cl.z <= 0.04045 ? cl.z / 12.92 : pow((cl.z + 0.055) / 1.055, 2.4));\n"
    "}\n"
    "float3 eval_light(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_factor, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "VSOut vs_main(VSIn v) {\n"
    "    float3 lp = v.pos; float3 ln = v.nrm;\n"
    "    float _wsum = v.weights.x + v.weights.y + v.weights.z + v.weights.w;\n"
    "    if (_wsum > 1e-6) {\n"
    "        uint _j0 = min(v.joints.x, 63u) * 4u; uint _j1 = min(v.joints.y, 63u) * 4u;\n"
    "        uint _j2 = min(v.joints.z, 63u) * 4u; uint _j3 = min(v.joints.w, 63u) * 4u;\n"
    "        float3 _c0 = f3d_bone_cols[_j0].xyz * v.weights.x + f3d_bone_cols[_j1].xyz * v.weights.y + f3d_bone_cols[_j2].xyz * v.weights.z + f3d_bone_cols[_j3].xyz * v.weights.w;\n"
    "        float3 _c1 = f3d_bone_cols[_j0+1u].xyz * v.weights.x + f3d_bone_cols[_j1+1u].xyz * v.weights.y + f3d_bone_cols[_j2+1u].xyz * v.weights.z + f3d_bone_cols[_j3+1u].xyz * v.weights.w;\n"
    "        float3 _c2 = f3d_bone_cols[_j0+2u].xyz * v.weights.x + f3d_bone_cols[_j1+2u].xyz * v.weights.y + f3d_bone_cols[_j2+2u].xyz * v.weights.z + f3d_bone_cols[_j3+2u].xyz * v.weights.w;\n"
    "        float3 _c3 = f3d_bone_cols[_j0+3u].xyz * v.weights.x + f3d_bone_cols[_j1+3u].xyz * v.weights.y + f3d_bone_cols[_j2+3u].xyz * v.weights.z + f3d_bone_cols[_j3+3u].xyz * v.weights.w;\n"
    "        lp = _c0 * lp.x + _c1 * lp.y + _c2 * lp.z + _c3;\n"
    "        float3 _cof0 = cross(_c1, _c2); float3 _cof1 = cross(_c2, _c0); float3 _cof2 = cross(_c0, _c1); float _det = dot(_c0, _cof0);\n"
    "        float3 _sn = _cof0 * ln.x + _cof1 * ln.y + _cof2 * ln.z; if (_det < 0.0) _sn = -_sn; float _snl = length(_sn); if (_snl > 1e-6) ln = _sn / _snl;\n"
    "    }\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * lp.x + ins.my * lp.y + ins.mz * lp.z + ins.mw).xyz;\n"
    "    float3 _mc0 = ins.mx.xyz; float3 _mc1 = ins.my.xyz; float3 _mc2 = ins.mz.xyz;\n"
    "    float3 _mcof0 = cross(_mc1, _mc2); float3 _mcof1 = cross(_mc2, _mc0); float3 _mcof2 = cross(_mc0, _mc1);\n"
    "    float _mdet = dot(_mc0, _mcof0);\n"
    "    float3 wn = _mcof0 * ln.x + _mcof1 * ln.y + _mcof2 * ln.z;\n"
    "    if (_mdet < 0.0) wn = -wn;\n"
    "    VSOut o;\n"
    "    o.pos = mvp_x * wpos.x + mvp_y * wpos.y + mvp_z * wpos.z + mvp_w;\n"
    "    o.uv = v.uv;\n"
    "    o.wpos = wpos;\n"
    "    float4 vcol = v.col * ins.tint;\n"
    "    float3 base_rgb = vcol.rgb * mat_albedo.rgb;\n"
    "    float base_a = vcol.a * mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    float3 nn = (nl > 1e-8) ? (wn / nl) : float3(0.0, 0.0, 0.0);\n"
    "    o.wnrm = nn;\n"
    "    float3 vd = camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 0.0);\n"
    "    float metal = saturate(mat_pbr.x);\n"
    "    float sm = saturate(1.0 - mat_pbr.y);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diff_factor = 1.0 - 0.5 * metal;\n"
    "    int vs_pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || ext_is_active()) {\n"
    "        o.other = float3(0.0, 0.0, 0.0);\n"
    "        o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "    } else {\n"
    "        bool v_hdr = (l3_cp.w > 0.5);\n"
    "        float3 v_base = v_hdr ? srgb_to_lin3(base_rgb) : base_rgb;\n"
    "        float3 v_em = v_hdr ? srgb_to_lin3(mat_emissive.rgb) : mat_emissive.rgb;\n"
    "        float3 spec_tint = float3(1.0, 1.0, 1.0) + (v_base - float3(1.0, 1.0, 1.0)) * metal;\n"
    "        float3 other = v_base * (ambient.rgb * max(ambient.w, 0.0));\n"
    "        float3 dir0 = eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "        other += eval_light(wpos, nn, vdir, v_base, diff_factor, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        other += v_em * max(mat_pbr.w, 0.0);\n"
    "        if (shadow_params.x < 0.5) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = v_hdr ? 65504.0 : 1.0;\n"
    "            o.other = (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "        } else {\n"
    "            o.other = other;\n"
    "            o.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    o.base_rgb = base_rgb;\n"
    "    o.alpha = saturate(base_a);\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlslPs3D =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    FLETCH_HLSL_CB_COMMON
    FLETCH_HLSL_EXT_ACTIVE
    "Texture2D u_tex : register(t0);\n"
    "Texture2D<float> g_shadow : register(t1);\n"
    "Texture2D g_normal : register(t3);\n"
    "Texture2D g_mr : register(t4);\n"
    "Texture2D g_emissive : register(t5);\n"
    "Texture2D g_env : register(t6);\n"
    "SamplerState u_smp : register(s0);\n"
    "SamplerState g_sh_smp : register(s1);\n"
    "SamplerState g_norm_smp : register(s2);\n"
    "SamplerState g_mr_smp : register(s3);\n"
    "SamplerState g_em_smp : register(s4);\n"
    "SamplerState g_env_smp : register(s5);\n"
    "struct PSIn {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 eval_light_ps(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_f, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_f * ndl + spec_tint * spec) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "float3 eval_sky(float3 dir, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8) ? (dir / dl) : float3(0.0, 0.0, 0.0);\n"
    "    float up = saturate(d.y);\n"
    "    float dn = saturate(-d.y);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    float3 col = sky_horizon.xyz * mid + sky_zenith.xyz * up + sky_ground.xyz * dn;\n"
    "    float sg = sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(sun_dir_ibl.xyz);\n"
    "        float3 sdv = (sl > 1e-8) ? (sun_dir_ibl.xyz / sl) : float3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sdv), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    return clamp(col, 0.0, max_rgb);\n"
    "}\n"
    "float3 sample_env_equirect(float3 dir, float rough, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8) ? (dir / dl) : float3(0.0, 1.0, 0.0);\n"
    "    float u = (abs(d.x) > 1e-6 || abs(d.z) > 1e-6) ? (atan2(d.z, d.x) * 0.15915494 + 0.5) : 0.5;\n"
    "    u = u - floor(u);\n"
    "    float v = acos(clamp(d.y, -1.0, 1.0)) * 0.31830989;\n"
    "    float ew = 1.0, eh = 1.0, mips = 1.0;\n"
    "    g_env.GetDimensions(0, ew, eh, mips);\n"
    "    float lod = saturate(rough) * max(mips - 1.0, 0.0);\n"
    "    return clamp(g_env.SampleLevel(g_env_smp, float2(u, v), lod).rgb, 0.0, max_rgb);\n"
    "}\n"
    "float ggx_ndf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0) + 1.0;\n"
    "    return a2 / max(3.14159265 * d * d, 1e-6);\n"
    "}\n"
    "float smith_ggx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0 - k) + k, 1e-6)) * (ndl / max(ndl * (1.0 - k) + k, 1e-6));\n"
    "}\n"
    "float3 eval_ggx_light_ps(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float metal, float rough, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float ndv = max(dot(nn, vdir), 0.001);\n"
    "    float r = clamp(rough, 0.04, 1.0);\n"
    "    float alpha = r * r;\n"
    "    float a2 = alpha * alpha;\n"
    "    float k = ((r + 1.0) * (r + 1.0)) * 0.125;\n"
    "    float spec_scale = clamp(ext_extra_meta.y, 0.0, 2.0);\n"
    "    float3 f0 = lerp(float3(0.04 * spec_scale, 0.04 * spec_scale, 0.04 * spec_scale), base_rgb, metal);\n"
    "    float3 diff = float3(0.0, 0.0, 0.0);\n"
    "    float3 spec = float3(0.0, 0.0, 0.0);\n"
    "    if (ndl > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        float vdh = max(dot(vdir, hn), 0.0);\n"
    "        float om = 1.0 - vdh;\n"
    "        float om2 = om * om;\n"
    "        float sch = om2 * om2 * om;\n"
    "        float3 f = f0 + (float3(1.0, 1.0, 1.0) - f0) * sch;\n"
    "        float3 kd = (float3(1.0, 1.0, 1.0) - f) * (1.0 - metal);\n"
    "        diff = kd * base_rgb * ndl;\n"
    "        float denom = max(4.0 * ndv * ndl, 1e-4);\n"
    "        float d = ggx_ndf(ndh, a2);\n"
    "        float g = smith_ggx(ndv, ndl, k);\n"
    "        spec = f * ((d * g) / denom) * ndl;\n"
    "        if (ext_pbr.y > 0.0) {\n"
    "            float cr = clamp(ext_pbr.z, 0.04, 1.0);\n"
    "            float ca2 = (cr * cr) * (cr * cr);\n"
    "            float ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;\n"
    "            float cf = (0.04 + 0.96 * sch) * clamp(ext_pbr.y, 0.0, 1.0);\n"
    "            float cd = ggx_ndf(ndh, ca2);\n"
    "            float cg = smith_ggx(ndv, ndl, ck);\n"
    "            float cs = ((cd * cg) / denom) * cf * ndl;\n"
    "            spec = spec * (1.0 - cf * 0.5) + float3(cs, cs, cs);\n"
    "        }\n"
    "        float3 sh_col = max(ext_sheen_color_rough.xyz, float3(0.0, 0.0, 0.0)) * (1.0 - metal);\n"
    "        if ((sh_col.x + sh_col.y + sh_col.z) > 0.0) {\n"
    "            float sr = clamp(ext_sheen_color_rough.w, 0.05, 1.0);\n"
    "            float sh_max = clamp(max(sh_col.x, max(sh_col.y, sh_col.z)), 0.0, 1.0);\n"
    "            float e_v = clamp(0.05 + 0.45 * (1.0 - ndv) * (1.0 - ndv) + 0.20 * sr, 0.0, 0.65);\n"
    "            float e_l = clamp(0.05 + 0.45 * (1.0 - ndl) * (1.0 - ndl) + 0.20 * sr, 0.0, 0.65);\n"
    "            diff *= (1.0 - sh_max * max(e_v, e_l));\n"
    "            float inv_r = 1.0 / (sr * sr);\n"
    "            float sin2h = max(1.0 - ndh * ndh, 0.0078125);\n"
    "            float d_ch = (2.0 + inv_r) * pow(sin2h, inv_r * 0.5) * 0.15915494;\n"
    "            float v_sh = 1.0 / max(4.0 * (ndl + ndv - ndl * ndv), 1e-4);\n"
    "            spec += sh_col * (d_ch * v_sh * ndl);\n"
    "        }\n"
    "    }\n"
    "    float3 sss = float3(0.0, 0.0, 0.0);\n"
    "    if (ext_pbr.w > 0.0) {\n"
    "        float wrap = saturate(ext_sss.w);\n"
    "        float wndl = saturate((dot(nn, lvec) + wrap) / (1.0 + wrap));\n"
    "        float back = max(dot(vdir, -lvec), 0.0);\n"
    "        float sa = (wndl * 0.5 + back * back * 0.5) * clamp(ext_pbr.w, 0.0, 2.0) * (1.0 - metal);\n"
    "        float3 sx = saturate(ext_sss.xyz);\n"
    "        float3 s_lin = float3(sx.x <= 0.04045 ? sx.x / 12.92 : pow((sx.x + 0.055) / 1.055, 2.4), sx.y <= 0.04045 ? sx.y / 12.92 : pow((sx.y + 0.055) / 1.055, 2.4), sx.z <= 0.04045 ? sx.z / 12.92 : pow((sx.z + 0.055) / 1.055, 2.4));\n"
    "        sss = s_lin * base_rgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * ci.xyz * (max(ci.w, 0.0) * atten);\n"
    "}\n"
    "float2 vogel(int i, int total, float rot) {\n"
    "    float r = sqrt(((float)i + 0.5) / (float)total);\n"
    "    float th = (float)i * 2.39996323 + rot;\n"
    "    return float2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "float3 apply_fog_ps(float3 col, float3 wpos, float3 cam_pos, float max_rgb, bool lin_col) {\n"
    "    float mode = ext_fog_color_mode.w;\n"
    "    if (mode < 0.5 || ext_fog_height.z <= 0.0) return col;\n"
    "    float dist = length(wpos - cam_pos);\n"
    "    float fd = 0.0;\n"
    "    if (mode < 1.5) {\n"
    "        fd = saturate((dist - ext_fog_params.x) / max(ext_fog_params.y - ext_fog_params.x, 0.0001));\n"
    "    } else if (mode < 2.5) {\n"
    "        fd = saturate(1.0 - exp(-ext_fog_params.z * dist));\n"
    "    } else {\n"
    "        float d = ext_fog_params.z * dist;\n"
    "        fd = saturate(1.0 - exp(-(d * d)));\n"
    "    }\n"
    "    float fh = 0.0;\n"
    "    if (ext_fog_height.y > 0.0 && ext_fog_params.w > 0.0) {\n"
    "        float dy = max(wpos.y - ext_fog_height.x, 0.0);\n"
    "        fh = saturate(exp(-dy * ext_fog_params.w) * ext_fog_height.y * (1.0 - exp(-dist * 0.08)));\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0, ext_fog_height.z);\n"
    "    float3 fcol = ext_fog_color_mode.xyz;\n"
    "    if (lin_col) {\n"
    "        float3 fc = saturate(fcol);\n"
    "        fcol = float3(fc.x <= 0.04045 ? fc.x / 12.92 : pow((fc.x + 0.055) / 1.055, 2.4), fc.y <= 0.04045 ? fc.y / 12.92 : pow((fc.y + 0.055) / 1.055, 2.4), fc.z <= 0.04045 ? fc.z / 12.92 : pow((fc.z + 0.055) / 1.055, 2.4));\n"
    "    }\n"
    "    // Skybox3D channels evaluate as direct [0, 1] radiance so fog.sky_blend == 1.0 matches draw_skybox_3d seamlessly.\n"
    "    if (ext_fog_height.w > 0.0) {\n"
    "        float3 sky_f = eval_sky(wpos - cam_pos, max_rgb);\n"
    "        fcol = lerp(fcol, sky_f, ext_fog_height.w);\n"
    "    }\n"
    "    return lerp(col, fcol, ff);\n"
    "}\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    float sh = 1.0;\n"
    "    if (shadow_params.x > 0.5) {\n"
    "        bool use_csm = ext_csm_params.x > 0.5;\n"
    "        float cam_dist = length(i.wpos - camera_pos.xyz);\n"
    "        bool use_c1 = use_csm && (cam_dist > ext_csm_params.y);\n"
    "        float4 lc = use_c1\n"
    "            ? (ext_lvp1_x * i.wpos.x + ext_lvp1_y * i.wpos.y + ext_lvp1_z * i.wpos.z + ext_lvp1_w)\n"
    "            : (lvp_x * i.wpos.x + lvp_y * i.wpos.y + lvp_z * i.wpos.z + lvp_w);\n"
    "        if (lc.w > 1e-6) {\n"
    "            float3 ndc = lc.xyz / lc.w;\n"
    "            float ux_loc = ndc.x * 0.5 + 0.5;\n"
    "            float uvy = 0.5 - ndc.y * 0.5;\n"
    "            if (ndc.z >= 0.0 && ndc.z <= 1.0 && ux_loc >= 0.0 && ux_loc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {\n"
    "                float u_off = use_csm ? (use_c1 ? 0.5 : 0.0) : 0.0;\n"
    "                float u_scale = use_csm ? 0.5 : 1.0;\n"
    "                float inv_sz = shadow_params.w;\n"
    "                float half_tx = use_csm ? (0.25 * inv_sz) : (0.5 * inv_sz);\n"
    "                float u_min = use_csm ? (use_c1 ? (0.5 + half_tx) : half_tx) : half_tx;\n"
    "                float u_max = use_csm ? (use_c1 ? (1.0 - half_tx) : (0.5 - half_tx)) : (1.0 - half_tx);\n"
    "                float bias = use_c1 ? ext_csm_params.w : shadow_params.y;\n"
    "                float sh_nl = length(i.wnrm);\n"
    "                float3 sh_n = (sh_nl > 1e-8) ? (i.wnrm / sh_nl) : float3(0.0, 1.0, 0.0);\n"
    "                float sh_ll = length(l0_dr.xyz);\n"
    "                float3 sh_l = (sh_ll > 1e-8) ? (l0_dr.xyz / sh_ll) : float3(0.0, 1.0, 0.0);\n"
    "                float sh_ndl = clamp(dot(sh_n, sh_l), 0.0, 1.0);\n"
    "                float sh_tan = min(sqrt(max(1.0 - sh_ndl * sh_ndl, 0.0)) / max(sh_ndl, 0.22), 3.0);\n"
    "                float slope_bias = bias * (1.0 + 2.2 * (1.0 - sh_ndl));\n"
    "                float pcss = ext_csm_params.z;\n"
    "                if (pcss > 0.0) {\n"
    "                    float rot = frac(sin(dot(i.wpos.xz, float2(12.9898, 78.233))) * 43758.5453) * 6.2831853;\n"
    "                    float sr = pcss * inv_sz;\n"
    "                    float blk_sum = 0.0;\n"
    "                    float blk_cnt = 0.0;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        float2 off = vogel(bi, 8, rot);\n"
    "                        float sb = slope_bias + length(off) * sr * sh_tan * 1.6;\n"
    "                        float su = clamp(ux_loc * u_scale + u_off + off.x * sr * u_scale, u_min, u_max);\n"
    "                        float sv = saturate(uvy + off.y * sr);\n"
    "                        float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                        if (ndc.z - sb > md) { blk_sum += md; blk_cnt += 1.0; }\n"
    "                    }\n"
    "                    if (blk_cnt > 0.0) {\n"
    "                        float avg = blk_sum / blk_cnt;\n"
    "                        float pen = clamp((ndc.z - avg) / max(avg, 0.02), 0.15, 1.5) * sr;\n"
    "                        float occ = 0.0;\n"
    "                        for (int pi = 0; pi < 16; pi++) {\n"
    "                            float2 off = vogel(pi, 16, rot);\n"
    "                            float sb = slope_bias + length(off) * pen * sh_tan * 1.6;\n"
    "                            float su = clamp(ux_loc * u_scale + u_off + off.x * pen * u_scale, u_min, u_max);\n"
    "                            float sv = saturate(uvy + off.y * pen);\n"
    "                            float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                            if (ndc.z - sb > md) occ += 1.0;\n"
    "                        }\n"
    "                        sh = 1.0 - (occ / 16.0) * shadow_params.z;\n"
    "                    }\n"
    "                } else {\n"
    "                    float occ = 0.0;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = clamp(ux_loc * u_scale + u_off + (float)dx * inv_sz * u_scale, u_min, u_max);\n"
    "                            float sv = saturate(uvy + (float)dy * inv_sz);\n"
    "                            float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                            if (ndc.z - slope_bias > md) occ += 1.0;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 9.0) * shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    bool hdr_on = (l3_cp.w > 0.5);\n"
    "    float max_rgb = hdr_on ? 65504.0 : 1.0;\n"
    "    int pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    bool ggx_on = (ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0 || (ext_sheen_color_rough.x + ext_sheen_color_rough.y + ext_sheen_color_rough.z) > 0.0);\n"
    "    bool lin_col = ggx_on || hdr_on;\n"
    "    if (pbr_flags != 0 || ext_is_active()) {\n"
    "        float4 alb = u_tex.Sample(u_smp, i.uv);\n"
    "        float3 bx = saturate(i.base_rgb);\n"
    "        float3 lin_base = lin_col ? float3(bx.x <= 0.04045 ? bx.x / 12.92 : pow((bx.x + 0.055) / 1.055, 2.4), bx.y <= 0.04045 ? bx.y / 12.92 : pow((bx.y + 0.055) / 1.055, 2.4), bx.z <= 0.04045 ? bx.z / 12.92 : pow((bx.z + 0.055) / 1.055, 2.4)) : i.base_rgb;\n"
    "        float3 base_rgb = lin_base * alb.xyz;\n"
    "        float nl = length(i.wnrm);\n"
    "        float3 nn = (nl > 1e-8) ? (i.wnrm / nl) : float3(0.0, 1.0, 0.0);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            float3 dp1 = ddx(i.wpos);\n"
    "            float3 dp2 = ddy(i.wpos);\n"
    "            float2 duv1 = ddx(i.uv);\n"
    "            float2 duv2 = ddy(i.uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            float3 t = float3(0.0, 0.0, 0.0);\n"
    "            float3 b = float3(0.0, 0.0, 0.0);\n"
    "            if (abs(det) > 1e-8) {\n"
    "                float inv_d = 1.0 / det;\n"
    "                float3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                float3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8) ? (t / tl) : float3(0.0, 0.0, 0.0);\n"
    "                b = (bl > 1e-8) ? (b / bl) : float3(0.0, 0.0, 0.0);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {\n"
    "                float3 up = (abs(nn.y) < 0.999) ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            float3 nm = g_normal.Sample(g_norm_smp, i.uv).xyz * 2.0 - 1.0;\n"
    "            nm.xy *= mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8) ? (nm / ml) : float3(0.0, 0.0, 1.0);\n"
    "            float3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = saturate(mat_pbr.x);\n"
    "        float eff_rough = clamp(mat_pbr.y, 0.04, 1.0);\n"
    "        float ao = 1.0;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            float3 mr = g_mr.Sample(g_mr_smp, i.uv).xyz;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0 + (mr.x - 1.0) * saturate(l3_cp.z);\n"
    "            }\n"
    "            eff_rough = clamp(mat_pbr.y * mr.y, 0.04, 1.0);\n"
    "            eff_metal = saturate(mat_pbr.x * mr.z);\n"
    "        }\n"
    "        float sm = saturate(1.0 - eff_rough);\n"
    "        float shininess = 4.0 + 124.0 * sm * sm;\n"
    "        float diff_f = 1.0 - 0.5 * eff_metal;\n"
    "        float3 spec_tint = float3(1.0, 1.0, 1.0) + (base_rgb - float3(1.0, 1.0, 1.0)) * eff_metal;\n"
    "        float3 vd = camera_pos.xyz - i.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 1.0);\n"
    "        float3 lit = base_rgb * (ambient.xyz * max(ambient.w, 0.0) * ao);\n"
    "        if (ggx_on) {\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l0_pk, l0_dr, l0_ci, l0_cp) * sh;\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        } else {\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp) * sh;\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        }\n"
    "        int extra_n = (int)(ext_extra_meta.x + 0.5);\n"
    "        for (int ei = 0; ei < 12; ei++) {\n"
    "            if (ei >= extra_n) break;\n"
    "            float4 epk = ext_extra_lights[ei * 4];\n"
    "            float4 edr = ext_extra_lights[ei * 4 + 1];\n"
    "            float4 eci = ext_extra_lights[ei * 4 + 2];\n"
    "            float4 ecp = ext_extra_lights[ei * 4 + 3];\n"
    "            if (ggx_on) {\n"
    "                lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, epk, edr, eci, ecp);\n"
    "            } else {\n"
    "                lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, epk, edr, eci, ecp);\n"
    "            }\n"
    "        }\n"
    "        if (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) {\n"
    "            bool use_env_tex = sky_zenith.w > 1.5;\n"
    "            float3 hemi = use_env_tex ? sample_env_equirect(nn, 1.0, max_rgb) : eval_sky(nn, max_rgb);\n"
    "            float3 refl = nn * (2.0 * dot(nn, vdir)) - vdir;\n"
    "            float3 env_s = use_env_tex ? sample_env_equirect(refl, eff_rough, max_rgb) : eval_sky(refl, max_rgb);\n"
    "            if (ggx_on) {\n"
    "                float ndv_i = max(dot(nn, vdir), 0.001);\n"
    "                float f0_di = 0.04 * clamp(ext_extra_meta.y, 0.0, 2.0);\n"
    "                float3 f0_i = lerp(float3(f0_di, f0_di, f0_di), base_rgb, eff_metal);\n"
    "                float om_v = 1.0 - ndv_i; float om_v2 = om_v * om_v; float sch_v = om_v2 * om_v2 * om_v;\n"
    "                float3 f_ibl = f0_i + (max(float3(sm, sm, sm), f0_i) - f0_i) * sch_v;\n"
    "                float3 kd_ibl = (float3(1.0, 1.0, 1.0) - f_ibl) * (1.0 - eff_metal);\n"
    "                float cc_ibl = (ext_pbr.y > 0.0) ? (clamp(ext_pbr.y, 0.0, 1.0) * (1.0 - clamp(ext_pbr.z, 0.04, 1.0)) * (0.04 + 0.96 * sch_v) * 0.5) : 0.0;\n"
    "                float3 sh_c = max(ext_sheen_color_rough.xyz, float3(0.0, 0.0, 0.0)) * (1.0 - eff_metal);\n"
    "                float sh_sr = clamp(ext_sheen_color_rough.w, 0.05, 1.0);\n"
    "                float sh_ibl_atten = ((sh_c.x + sh_c.y + sh_c.z) > 0.0) ? (1.0 - clamp(max(sh_c.x, max(sh_c.y, sh_c.z)), 0.0, 1.0) * clamp(0.05 + 0.45 * om_v * om_v + 0.20 * sh_sr, 0.0, 0.65)) : 1.0;\n"
    "                float3 sh_ibl = ((sh_c.x + sh_c.y + sh_c.z) > 0.0) ? (sh_c * ((0.15 + 0.85 * sch_v) * (0.35 + 0.65 * sh_sr) * 0.35)) : float3(0.0, 0.0, 0.0);\n"
    "                lit += ((base_rgb * kd_ibl * (0.5 * sh_ibl_atten) + sh_ibl) * hemi * ao + env_s * (f_ibl * (0.15 + 0.85 * sm * sm) + float3(cc_ibl, cc_ibl, cc_ibl)) * ao) * sky_horizon.w;\n"
    "            } else {\n"
    "                float cc_boost = (ext_pbr.y > 0.0) ? (clamp(ext_pbr.y, 0.0, 1.0) * (1.0 - clamp(ext_pbr.z, 0.04, 1.0)) * 0.5) : 0.0;\n"
    "                float sw = (0.25 + 0.75 * eff_metal) * sm + cc_boost;\n"
    "                lit += (base_rgb * hemi * 0.5 * ao + env_s * sw) * sky_horizon.w;\n"
    "            }\n"
    "        }\n"
    "        float3 ex = saturate(mat_emissive.xyz);\n"
    "        float3 lin_em = lin_col ? float3(ex.x <= 0.04045 ? ex.x / 12.92 : pow((ex.x + 0.055) / 1.055, 2.4), ex.y <= 0.04045 ? ex.y / 12.92 : pow((ex.y + 0.055) / 1.055, 2.4), ex.z <= 0.04045 ? ex.z / 12.92 : pow((ex.z + 0.055) / 1.055, 2.4)) : mat_emissive.xyz;\n"
    "        float3 em = lin_em * max(mat_pbr.w, 0.0);\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= g_emissive.Sample(g_em_smp, i.uv).xyz;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = apply_fog_ps(lit, i.wpos, camera_pos.xyz, max_rgb, lin_col);\n"
    "        float4 out_pbr = float4(clamp(lit, 0.0, max_rgb), saturate(i.alpha * alb.w));\n"
    "#ifndef FLETCH_OPAQUE_3D\n"
    "        if (out_pbr.a <= 0.0) discard;\n"
    "#endif\n"
    "        return out_pbr;\n"
    "    }\n"
    "    float3 lit = i.other + i.dir0 * sh;\n"
    "    if (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) {\n"
    "        bool use_env_tex = sky_zenith.w > 1.5;\n"
    "        float nl = length(i.wnrm);\n"
    "        float3 wn = (nl > 1e-8) ? (i.wnrm / nl) : float3(0.0, 1.0, 0.0);\n"
    "        float3 hemi = use_env_tex ? sample_env_equirect(wn, 1.0, max_rgb) : eval_sky(wn, max_rgb);\n"
    "        float3 vd = camera_pos.xyz - i.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 1.0);\n"
    "        float3 refl = wn * (2.0 * dot(wn, vdir)) - vdir;\n"
    "        float3 env_s = use_env_tex ? sample_env_equirect(refl, saturate(mat_pbr.y), max_rgb) : eval_sky(refl, max_rgb);\n"
    "        float metal = saturate(mat_pbr.x);\n"
    "        float sm = saturate(1.0 - mat_pbr.y);\n"
    "        float spec_w = (0.25 + 0.75 * metal) * sm;\n"
    "        float3 vx = saturate(i.base_rgb);\n"
    "        float3 v_base_ibl = hdr_on ? float3(vx.x <= 0.04045 ? vx.x / 12.92 : pow((vx.x + 0.055) / 1.055, 2.4), vx.y <= 0.04045 ? vx.y / 12.92 : pow((vx.y + 0.055) / 1.055, 2.4), vx.z <= 0.04045 ? vx.z / 12.92 : pow((vx.z + 0.055) / 1.055, 2.4)) : i.base_rgb;\n"
    "        lit += (v_base_ibl * hemi * 0.5 + env_s * spec_w) * sky_horizon.w;\n"
    "    }\n"
    "    float4 out_col = u_tex.Sample(u_smp, i.uv) * float4(clamp(lit, 0.0, max_rgb), i.alpha);\n"
    "    out_col.rgb = apply_fog_ps(out_col.rgb, i.wpos, camera_pos.xyz, max_rgb, hdr_on);\n"
    "#ifndef FLETCH_OPAQUE_3D\n"
    "    if (out_col.a <= 0.0) discard;\n"
    "#endif\n"
    "    return out_col;\n"
    "}\n";

static const char *const kFletchHlslShadow =
    FLETCH_HLSL_CB_ENV
    "struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float4 col : COLOR0; };\n"
    "float4 vs_main(VSIn v) : SV_POSITION {\n"
    "    return lvp_x * v.pos.x + lvp_y * v.pos.y + lvp_z * v.pos.z + lvp_w;\n"
    "}\n";

static const char *const kFletchHlslShadowInst =
    FLETCH_HLSL_CB_ENV
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float4 col : COLOR0; uint iid : SV_InstanceID; };\n"
    "float4 vs_main(VSIn v) : SV_POSITION {\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * v.pos.x + ins.my * v.pos.y + ins.mz * v.pos.z + ins.mw).xyz;\n"
    "    return lvp_x * wpos.x + lvp_y * wpos.y + lvp_z * wpos.z + lvp_w;\n"
    "}\n";

static const char *const kFletchHlslShadowSkinInst =
    FLETCH_HLSL_CB_ENV
    "cbuffer CBSkinBones : register(b4) {\n"
    "    float4 f3d_bone_cols[256];\n"
    "};\n"
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float4 col : COLOR0; uint4 joints : BLENDINDICES0; float4 weights : BLENDWEIGHT0; uint iid : SV_InstanceID; };\n"
    "float4 vs_main(VSIn v) : SV_POSITION {\n"
    "    float3 lp = v.pos;\n"
    "    float _wsum = v.weights.x + v.weights.y + v.weights.z + v.weights.w;\n"
    "    if (_wsum > 1e-6) {\n"
    "        uint _j0 = min(v.joints.x, 63u) * 4u; uint _j1 = min(v.joints.y, 63u) * 4u;\n"
    "        uint _j2 = min(v.joints.z, 63u) * 4u; uint _j3 = min(v.joints.w, 63u) * 4u;\n"
    "        float3 _c0 = f3d_bone_cols[_j0].xyz * v.weights.x + f3d_bone_cols[_j1].xyz * v.weights.y + f3d_bone_cols[_j2].xyz * v.weights.z + f3d_bone_cols[_j3].xyz * v.weights.w;\n"
    "        float3 _c1 = f3d_bone_cols[_j0+1u].xyz * v.weights.x + f3d_bone_cols[_j1+1u].xyz * v.weights.y + f3d_bone_cols[_j2+1u].xyz * v.weights.z + f3d_bone_cols[_j3+1u].xyz * v.weights.w;\n"
    "        float3 _c2 = f3d_bone_cols[_j0+2u].xyz * v.weights.x + f3d_bone_cols[_j1+2u].xyz * v.weights.y + f3d_bone_cols[_j2+2u].xyz * v.weights.z + f3d_bone_cols[_j3+2u].xyz * v.weights.w;\n"
    "        float3 _c3 = f3d_bone_cols[_j0+3u].xyz * v.weights.x + f3d_bone_cols[_j1+3u].xyz * v.weights.y + f3d_bone_cols[_j2+3u].xyz * v.weights.z + f3d_bone_cols[_j3+3u].xyz * v.weights.w;\n"
    "        lp = _c0 * lp.x + _c1 * lp.y + _c2 * lp.z + _c3;\n"
    "    }\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * lp.x + ins.my * lp.y + ins.mz * lp.z + ins.mw).xyz;\n"
    "    return lvp_x * wpos.x + lvp_y * wpos.y + lvp_z * wpos.z + lvp_w;\n"
    "}\n";

static const char *const kFletchHlslSkyboxVs =
    "struct VSOut { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "VSOut vs_main(uint vid : SV_VertexID) {\n"
    "    float x = (vid == 1u) ? 3.0 : -1.0;\n"
    "    float y = (vid == 2u) ? 3.0 : -1.0;\n"
    "    VSOut o; o.pos = float4(x, y, 1.0, 1.0); o.ndc = float2(x, y); return o;\n"
    "}\n";

static const char *const kFletchHlslSkyboxPs =
    FLETCH_HLSL_CB_ENV
    "cbuffer CBSky : register(b2) {\n"
    "    float4 ivp_x; float4 ivp_y; float4 ivp_z; float4 ivp_w; float4 cam_pos;\n"
    "    float4 fx_params; float4 aurora_a; float4 aurora_b;\n"
    "};\n"
    "struct PSIn { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    float4 fh = ivp_x * i.ndc.x + ivp_y * i.ndc.y + ivp_z + ivp_w;\n"
    "    float3 fp = (abs(fh.w) > 1e-6) ? (fh.xyz / fh.w) : float3(0.0, 1.0, 0.0);\n"
    "    float3 dir = fp - cam_pos.xyz;\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8) ? (dir / dl) : float3(0.0, 0.0, 0.0);\n"
    "    float eb = (isnan(fx_params.w) || isinf(fx_params.w)) ? 0.0 : clamp(fx_params.w, -0.5, 0.85);\n"
    "    float ey = clamp(d.y + eb, -1.0, 1.0);\n"
    "    float up = saturate(ey); float dn = saturate(-ey); float mid = 1.0 - up - dn;\n"
    "    float3 col = sky_horizon.xyz * mid + sky_zenith.xyz * up + sky_ground.xyz * dn;\n"
    "    float sg = sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(sun_dir_ibl.xyz);\n"
    "        float3 sdv = (sl > 1e-8) ? (sun_dir_ibl.xyz / sl) : float3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sdv), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    float sky_max = (cam_pos.w > 1.5) ? 65504.0 : 1.0;\n"
    "    col = clamp(col, 0.0, sky_max);\n"
    "    float star_density = fx_params.x;\n"
    "    float aurora_strength = fx_params.y;\n"
    "    float t_sky = (isnan(fx_params.z) || isinf(fx_params.z)) ? 0.0 : fx_params.z;\n"
    "    if (star_density > 0.0 && ey > -0.05) {\n"
    "        float sd = saturate(star_density);\n"
    "        float3 p = d * 190.0;\n"
    "        float3 cell = floor(p);\n"
    "        float3 f = p - cell - float3(0.5, 0.5, 0.5);\n"
    "        float r1 = sin(cell.x * 127.1 + cell.y * 311.7 + cell.z * 74.7) * 43758.5453;\n"
    "        float r2 = sin(cell.x * 269.5 + cell.y * 183.3 + cell.z * 246.1) * 43758.5453;\n"
    "        float r3 = sin(cell.x * 113.5 + cell.y * 271.9 + cell.z * 124.6) * 43758.5453;\n"
    "        float h1 = r1 - floor(r1);\n"
    "        float h2 = r2 - floor(r2);\n"
    "        float h3 = r3 - floor(r3);\n"
    "        float thr = 1.0 - sd * 0.08;\n"
    "        if (h1 > thr) {\n"
    "            float h4 = (h1 * 17.3) - floor(h1 * 17.3);\n"
    "            float3 ofs = (float3(h2, h3, h4) - float3(0.5, 0.5, 0.5)) * 0.56;\n"
    "            float dist = length(f - ofs);\n"
    "            float raw = saturate((0.24 - dist) / 0.20);\n"
    "            float pin = raw * raw * (3.0 - 2.0 * raw);\n"
    "            float core = pin * pin;\n"
    "            float tw = 0.70 + 0.30 * sin(t_sky * 2.5 + h1 * 120.0);\n"
    "            float hf = saturate((ey + 0.05) * 4.0);\n"
    "            float mag = (h1 - thr) / max(1.0 - thr, 0.0001);\n"
    "            float sb = (0.35 + 1.65 * mag * mag) * core * tw * hf;\n"
    "            float3 st = lerp(float3(1.0, 0.86, 0.68), float3(0.76, 0.90, 1.08), h2);\n"
    "            col += st * sb;\n"
    "        }\n"
    "    }\n"
    "    if (aurora_strength > 0.0 && ey > 0.02) {\n"
    "        float ast = max(aurora_strength, 0.0);\n"
    "        float inv_y = 1.0 / max(ey, 0.08);\n"
    "        float px = d.x * inv_y, pz = d.z * inv_y;\n"
    "        float w1 = sin(px * 1.4 + t_sky * 0.35 + sin(pz * 0.9 - t_sky * 0.2) * 1.2);\n"
    "        float w2 = sin(pz * 1.8 - t_sky * 0.28 + cos(px * 1.1 + t_sky * 0.22) * 1.1);\n"
    "        float bw = max(0.0, 0.5 + 0.5 * w1) * max(0.0, 0.5 + 0.5 * w2);\n"
    "        float band = bw * bw * sqrt(bw);\n"
    "        float env_a = saturate((ey - 0.02) * 4.0) * saturate((1.0 - ey) * 1.8);\n"
    "        float mk = saturate(0.5 + 0.5 * sin(px * 0.8 + pz * 0.6 + t_sky * 0.18));\n"
    "        col += lerp(aurora_a.xyz, aurora_b.xyz, mk) * (band * env_a * ast);\n"
    "    }\n"
    "    return float4(clamp(col, 0.0, sky_max), 1.0);\n"
    "}\n";

static const char *const kFletchHlslDepthResPs =
    "Texture2DMS<float> g_msaa_depth : register(t0);\n"
    "struct PSIn { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "float ps_main(PSIn i) : SV_Depth {\n"
    "    return g_msaa_depth.Load(int2(i.pos.xy), 0);\n"
    "}\n";

static const char *const kFletchHlslPs =
    "Texture2D u_tex : register(t0);\n"
    "SamplerState u_smp : register(s0);\n"
    "struct PSIn {\n"
    "    float4 pos : SV_POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    return u_tex.Sample(u_smp, i.uv) * i.col;\n"
    "}\n";

typedef struct FletchWinTexSlot {
    ID3D11Texture2D *tex;
    ID3D11ShaderResourceView *srv;
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
    uint8_t filter;
    uint8_t wrap;
    uint8_t aniso;
    uint8_t is_srgb;
    uint8_t rt_owned;
    uint8_t mip_levels;
    uint8_t is_depth;
    uint8_t is_compressed;
    uint8_t can_gen_mips;
} FletchWinTexSlot;

typedef struct FletchWinRtSlot {
    ID3D11RenderTargetView *rtv;
    ID3D11Texture2D *depth_tex;
    ID3D11DepthStencilView *dsv;
    ID3D11Texture2D *msaa_color_tex;
    ID3D11RenderTargetView *msaa_rtv;
    ID3D11Texture2D *msaa_depth_tex;
    ID3D11DepthStencilView *msaa_dsv;
    ID3D11ShaderResourceView *msaa_depth_srv;
    uint32_t msaa_samples;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t msaa_depth_dirty;
    uint8_t pad_rt[2];
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
} FletchWinRtSlot;

typedef struct FletchWinShaderSlot {
    ID3D11VertexShader *vs;
    ID3D11VertexShader *vs_quad;
    ID3D11PixelShader *ps;
    uint32_t gen;
    uint32_t alive;
    uint8_t uses_screen;
} FletchWinShaderSlot;

typedef struct FletchWinShader3DSlot {
    ID3D11VertexShader *vs;
    ID3D11VertexShader *vs_inst;
    ID3D11VertexShader *vs_skin_inst;
    ID3D11VertexShader *vs_shadow;
    ID3D11VertexShader *vs_shadow_inst;
    ID3D11VertexShader *vs_shadow_skin_inst;
    ID3D11PixelShader *ps;
    ID3D11InputLayout *il_tang;
    ID3D11InputLayout *il_skin_tang;
    uint32_t uses_tangent;
    uint32_t gen;
    uint32_t alive;
} FletchWinShader3DSlot;

typedef struct FletchWinSkinVert {
    uint8_t j0;
    uint8_t j1;
    uint8_t j2;
    uint8_t j3;
    float wx;
    float wy;
    float wz;
    float ww;
} FletchWinSkinVert;
_Static_assert(sizeof(FletchWinSkinVert) == 20u, "FletchWinSkinVert must be 20 bytes");

typedef struct FletchWinMeshSlot {
    ID3D11Buffer *vb;
    ID3D11Buffer *ib;
    ID3D11Buffer *tb;
    ID3D11Buffer *sb;
    size_t vb_cap;
    size_t ib_cap;
    size_t tb_cap;
    size_t sb_cap;
    uint32_t vert_count;
    uint32_t index_count;
    uint32_t tang_count;
    uint32_t skin_count;
    uint32_t gen;
    uint32_t alive;
} FletchWinMeshSlot;

typedef struct FletchWinStateShadow {
    uint8_t rt_valid;
    uint8_t rt_count;
    uint8_t vp_valid;
    uint8_t sc_valid;
    uint8_t rs_valid;
    uint8_t blend_valid;
    uint8_t dss_valid;
    uint8_t stref_valid;
    uint8_t topo_valid;
    uint8_t il_valid;
    uint8_t vs_valid;
    uint8_t ps_valid;
    uint8_t cb2d_valid;
    uint8_t c3d_params_valid;
    uint8_t vb_valid[3];
    uint8_t ib_valid;
    uint8_t vs_cb_valid[5];
    uint8_t ps_cb_valid[4];
    uint8_t ps_srv_valid[16];
    uint8_t ps_smp_valid[11];
    uint8_t vs_srv_valid[11];
    uint8_t vs_smp_valid[10];
    ID3D11RenderTargetView *rtv;
    ID3D11DepthStencilView *dsv;
    D3D11_VIEWPORT vp;
    D3D11_RECT sc;
    ID3D11RasterizerState *rs;
    ID3D11BlendState *blend;
    ID3D11DepthStencilState *dss;
    UINT stref;
    D3D11_PRIMITIVE_TOPOLOGY topo;
    ID3D11InputLayout *il;
    ID3D11VertexShader *vs;
    ID3D11PixelShader *ps;
    ID3D11Buffer *vb[3];
    UINT vb_stride[3];
    UINT vb_off[3];
    ID3D11Buffer *ib;
    UINT ib_off;
    ID3D11Buffer *vs_cbs[5];
    ID3D11Buffer *ps_cbs[4];
    ID3D11ShaderResourceView *ps_srvs[16];
    ID3D11SamplerState *ps_smps[11];
    ID3D11ShaderResourceView *vs_srvs[11];
    ID3D11SamplerState *vs_smps[10];
    float cb2d_w;
    float cb2d_h;
    uint8_t c3d_params_cache[1024];
} FletchWinStateShadow;

typedef struct FletchWinDxbcBuf {
    const uint8_t *ptr;
    size_t len;
    ID3DBlob *blob;
} FletchWinDxbcBuf;

typedef struct FletchWinCtx {
    HWND hwnd;
    int32_t offscreen;
    int32_t d3d_ready;
    int32_t occluded;
    int32_t is_warp;
    int32_t fullscreen;
    RECT saved_rect;
    DWORD saved_style;
    HCURSOR current_cursor;
    HCURSOR cursor_grab;
    HCURSOR cursor_grabbing;
    uint32_t cursor_id;
    int32_t cursor_hidden;
    int32_t cursor_user_hidden;
    int32_t cursor_locked;
    int32_t raw_input_registered;
    int32_t raw_abs_valid;
    double raw_mouse_x;
    double raw_mouse_y;
    double raw_abs_x;
    double raw_abs_y;
    float mouse_x;
    float mouse_y;
    uint32_t mouse_buttons_down;
    float backing_scale;
    uint32_t width;
    uint32_t height;
    uint32_t blend_mode;
    uint32_t stencil_mode;
    uint32_t stencil_ref;
    uint32_t depth_test_3d;
    uint32_t depth_write_3d;
    uint32_t cull_mode_3d;
    uint32_t blend_mode_3d;
    int32_t scissor_enabled;
    int32_t scissor_x;
    int32_t scissor_y;
    int32_t scissor_w;
    int32_t scissor_h;
    uint8_t clear_rgba[4];

    FletchWinEvent events[FLETCH_WIN_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    uint8_t keys_down[256];
    uint16_t pending_high_surrogate;
    char drop_paths[32][1024];
    uint32_t drop_head;
    uint32_t drop_tail;
    uint32_t drop_count;
    char ime_preedit[512];
    uint32_t ime_cursor;

    ID3D11Device *dev;
    ID3D11DeviceContext *ic;
    IDXGISwapChain *swap;
    ID3D11Texture2D *color_tex;
    ID3D11RenderTargetView *rtv;
    ID3D11Texture2D *depth_tex;
    ID3D11DepthStencilView *dsv;
    ID3D11Texture2D *staging_tex;
    uint32_t staging_w;
    uint32_t staging_h;

    ID3D11VertexShader *vs2d;
    ID3D11InputLayout *il2d;
    ID3D11VertexShader *vs3d;
    ID3D11VertexShader *vs3d_inst;
    ID3D11VertexShader *vs3d_skin_inst;
    ID3D11VertexShader *vs_shadow;
    ID3D11VertexShader *vs_shadow_inst;
    ID3D11VertexShader *vs_shadow_skin_inst;
    ID3D11VertexShader *vs_sky;
    ID3D11InputLayout *il3d;
    ID3D11InputLayout *il3d_skin;
    ID3D11PixelShader *ps;
    ID3D11PixelShader *ps3d;
    ID3D11PixelShader *ps3d_opaque;
    int ps3d_opaque_tried;
    ID3D11PixelShader *ps_sky;
    ID3D11PixelShader *ps_depth_res;
    ID3D11Buffer *cb2d;
    ID3D11Buffer *cb3d;
    ID3D11Buffer *cb_env;
    ID3D11Buffer *cb_ext3d;
    ID3D11Buffer *cb_bones;
    float pending_skin_bones[1024];
    uint32_t pending_skin_count;
    ID3D11Buffer *cb_c3d_scene;
    ID3D11Buffer *cb_c3d_params;
    ID3D11Buffer *cb_sky;
    ID3D11Buffer *cb_sh_frame;
    ID3D11Buffer *cb_sh_params;
    ID3D11InputLayout *il_sh_quad;
    ID3D11Buffer *vb_sh_quad;
    size_t vb_sh_quad_cap;
    size_t vb_sh_quad_off;
    int32_t vb_sh_quad_need_discard;
    ID3D11RasterizerState *rs;
    ID3D11RasterizerState *rs3d[3];
    ID3D11DepthStencilState *ds2d;
    ID3D11DepthStencilState *ds2d_stencil[5];
    ID3D11DepthStencilState *ds3d;
    ID3D11DepthStencilState *ds3d_states[3][2];
    ID3D11DepthStencilState *ds_sky;
    ID3D11DepthStencilState *ds_depth_res;
    ID3D11BlendState *blend[8];
    ID3D11SamplerState *samplers[30];
    ID3D11SamplerState *shadow_sampler;
    ID3D11SamplerState *env_sampler;
    ID3D11Texture2D *white_tex;
    ID3D11ShaderResourceView *white_srv;
    ID3D11Texture2D *screen_grab_tex;
    ID3D11ShaderResourceView *screen_grab_srv;
    uint32_t screen_grab_w;
    uint32_t screen_grab_h;
    DXGI_FORMAT screen_grab_fmt;
    ID3D11Texture2D *dummy_shadow_tex;
    ID3D11ShaderResourceView *dummy_shadow_srv;
    ID3D11Texture2D *shadow_tex;
    ID3D11DepthStencilView *shadow_dsv;
    ID3D11ShaderResourceView *shadow_srv;
    ID3D11Buffer *dyn_vb;
    size_t dyn_vb_cap;
    size_t dyn_vb_off;
    int32_t dyn_vb_need_discard;
    ID3D11Buffer *dyn_tb;
    size_t dyn_tb_cap;
    size_t dyn_tb_off;
    int32_t dyn_tb_need_discard;
    ID3D11Buffer *fb_tb;
    size_t fb_tb_cap;
    size_t fb_tb_count;
    float *pending_tangs;
    size_t pending_tang_count;
    size_t pending_tang_cap;
    ID3D11Buffer *dyn_ib;
    size_t dyn_ib_cap;
    size_t dyn_ib_off;
    int32_t dyn_ib_need_discard;
    uint32_t msaa_dirty_rt_count;
    FletchWinStateShadow sh;
    ID3D11Buffer *ring_vb2d;
    size_t ring_vb2d_cap;
    size_t ring_vb2d_off;
    ID3D11Buffer *ring_ib2d;
    size_t ring_ib2d_cap;
    size_t ring_ib2d_off;
    int32_t ring_2d_need_discard;
    FletchWinVertex2D *staged_2d_verts;
    size_t staged_2d_vlen;
    size_t staged_2d_vcap;
    uint32_t *staged_2d_indices;
    size_t staged_2d_ilen;
    size_t staged_2d_icap;
    FletchWinDrawCmd *staged_2d_cmds;
    size_t staged_2d_clen;
    size_t staged_2d_ccap;
    int32_t cam2d_active;
    float cam2d_tx;
    float cam2d_ty;
    float cam2d_ox;
    float cam2d_oy;
    float cam2d_zoom;
    float cam2d_sin;
    float cam2d_cos;
    ID3D11Buffer *dyn_inst;
    ID3D11ShaderResourceView *dyn_inst_srv;
    size_t dyn_inst_cap;
    uint32_t shadow_size;
    uint32_t shadow_w;
    uint32_t shadow_h;
    int32_t shadow_csm;
    uint32_t shadow_cascade;
    int32_t shadow_active;
    uint64_t rumble_end_ms[4];
    uint8_t rumble_active[4];
    FletchWinEnvShadowUniforms shadow_vp1;
    FletchWinExt3DUniforms ext3d;
    int32_t ext_dirty;
    float ext_cb_w;
    float ext_cb_h;
    int32_t msaa4_supported;
    UINT msaa4_quality;
    int32_t msaa4_hdr_supported;
    FletchWinEnvShadowUniforms env3d;
    int32_t env_dirty;
    int32_t env_cb_mode;
    uint32_t pbr_normal_slot;
    uint32_t pbr_normal_gen;
    uint32_t pbr_mr_slot;
    uint32_t pbr_mr_gen;
    uint32_t pbr_em_slot;
    uint32_t pbr_em_gen;
    uint32_t env_map_slot;
    uint32_t env_map_gen;

    FletchWinTexSlot *tex;
    size_t tex_len;
    size_t tex_cap;
    FletchWinMeshSlot *meshes;
    size_t mesh_len;
    size_t mesh_cap;
    uint32_t *mesh_free;
    size_t mesh_free_len;
    size_t mesh_free_cap;
    FletchWinShaderSlot *shaders;
    size_t sh_len;
    size_t sh_cap;
    uint32_t *sh_free;
    size_t sh_free_len;
    size_t sh_free_cap;
    FletchWinShader3DSlot *shaders_3d;
    size_t sh3d_len;
    size_t sh3d_cap;
    uint32_t *sh3d_free;
    size_t sh3d_free_len;
    size_t sh3d_free_cap;
    int32_t c3d_active;
    uint32_t c3d_slot;
    uint32_t c3d_gen;
    uint32_t c3d_aux_slot[8];
    uint32_t c3d_aux_gen[8];
    uint32_t c2d_aux_slot[4];
    uint32_t c2d_aux_gen[4];
    uint32_t c3d_depth_slot;
    uint32_t c3d_depth_gen;
    FletchWinShader3DScene c3d_scene;
    uint8_t c3d_params[1024];
    uint32_t *tex_free;
    size_t tex_free_len;
    size_t tex_free_cap;

    FletchWinRtSlot *rt;
    size_t rt_len;
    size_t rt_cap;
    uint32_t *rt_free;
    size_t rt_free_len;
    size_t rt_free_cap;
    int32_t rt_stack[4];
    int32_t rt_depth;
} FletchWinCtx;

typedef struct FletchWinAudio {
    FletchSpscRing spsc;
    FLETCH_SPSC_ALIGN128 volatile LONG hw_pad_frames;
    FLETCH_SPSC_ALIGN128 volatile LONG stop_req;
    volatile LONG audio_live;
    volatile LONG device_changed;
    volatile LONG had_live;
    volatile LONG pull_started;
    volatile LONG ref_count;
    uint32_t sample_rate;
    uint32_t target_fill;
    int32_t headless;
    uint64_t pull_ctx;
    HANDLE worker;
    HANDLE pull_worker;
    HANDLE init_ev;
    HANDLE stop_ev;
    HANDLE reopen_ev;
} FletchWinAudio;

static void win_push_event(FletchWinCtx *c, uint32_t kind, uint32_t code, float a, float b) {
    if (c == NULL || c->ev_count >= FLETCH_WIN_EV_CAP) return;
    FletchWinEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    c->events[c->ev_tail] = ev;
    c->ev_tail = (c->ev_tail + 1u) % FLETCH_WIN_EV_CAP;
    c->ev_count += 1u;
}

#ifndef DXGI_STATUS_OCCLUDED
#define DXGI_STATUS_OCCLUDED ((HRESULT)0x087A0001L)
#endif
#ifndef DXGI_PRESENT_TEST
#define DXGI_PRESENT_TEST 0x00000001UL
#endif
#ifndef DXGI_ERROR_DEVICE_REMOVED
#define DXGI_ERROR_DEVICE_REMOVED ((HRESULT)0x887A0005L)
#endif
#ifndef DXGI_ERROR_DEVICE_HUNG
#define DXGI_ERROR_DEVICE_HUNG ((HRESULT)0x887A0006L)
#endif
#ifndef DXGI_ERROR_DEVICE_RESET
#define DXGI_ERROR_DEVICE_RESET ((HRESULT)0x887A0007L)
#endif
#ifndef DXGI_ERROR_DRIVER_INTERNAL_ERROR
#define DXGI_ERROR_DRIVER_INTERNAL_ERROR ((HRESULT)0x887A0020L)
#endif

static int win_hr_device_lost(HRESULT hr) {
    return hr == DXGI_ERROR_DEVICE_REMOVED ||
           hr == DXGI_ERROR_DEVICE_RESET ||
           hr == DXGI_ERROR_DEVICE_HUNG ||
           hr == DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

static int win_check_hr(FletchWinCtx *c, HRESULT hr) {
    if (win_hr_device_lost(hr)) {
        c->d3d_ready = 0;
    }
    return SUCCEEDED(hr);
}

static inline void win_reset_state_shadow(FletchWinCtx *c);

static void win_release_targets(FletchWinCtx *c) {
    if (c->dsv != NULL) { ID3D11DepthStencilView_Release(c->dsv); c->dsv = NULL; }
    if (c->depth_tex != NULL) { ID3D11Texture2D_Release(c->depth_tex); c->depth_tex = NULL; }
    if (c->rtv != NULL) { ID3D11RenderTargetView_Release(c->rtv); c->rtv = NULL; }
    if (c->color_tex != NULL) { ID3D11Texture2D_Release(c->color_tex); c->color_tex = NULL; }
}

static int win_create_depth_pair(FletchWinCtx *c, uint32_t w, uint32_t h, ID3D11Texture2D **out_tex, ID3D11DepthStencilView **out_dsv) {
    D3D11_TEXTURE2D_DESC dd;
    memset(&dd, 0, sizeof(dd));
    dd.Width = w;
    dd.Height = h;
    dd.MipLevels = 1u;
    dd.ArraySize = 1u;
    dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dd.SampleDesc.Count = 1u;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &dd, NULL, out_tex))) return 0;
    if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)(*out_tex), NULL, out_dsv))) {
        ID3D11Texture2D_Release(*out_tex);
        *out_tex = NULL;
        return 0;
    }
    return 1;
}

static int win_create_main_targets(FletchWinCtx *c, uint32_t w, uint32_t h) {
    win_release_targets(c);
    if (c->swap != NULL) {
        if (!win_check_hr(c, IDXGISwapChain_GetBuffer(c->swap, 0u, &kFletchIidID3D11Texture2D, (void **)&c->color_tex))) {
            return 0;
        }
    } else {
        D3D11_TEXTURE2D_DESC cd;
        memset(&cd, 0, sizeof(cd));
        cd.Width = w;
        cd.Height = h;
        cd.MipLevels = 1u;
        cd.ArraySize = 1u;
        cd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        cd.SampleDesc.Count = 1u;
        cd.Usage = D3D11_USAGE_DEFAULT;
        cd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &cd, NULL, &c->color_tex))) return 0;
    }
    if (!win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)c->color_tex, NULL, &c->rtv))) {
        win_release_targets(c);
        return 0;
    }
    if (!win_create_depth_pair(c, w, h, &c->depth_tex, &c->dsv)) {
        win_release_targets(c);
        return 0;
    }
    return 1;
}

#ifndef MAPVK_VSC_TO_VK_EX
#define MAPVK_VSC_TO_VK_EX 3u
#endif
#ifndef RPC_E_CHANGED_MODE
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106L)
#endif
#ifndef WM_UNICHAR
#define WM_UNICHAR 0x0109u
#endif
#ifndef UNICODE_NOCHAR
#define UNICODE_NOCHAR 0xFFFFu
#endif
#ifndef WM_XBUTTONDOWN
#define WM_XBUTTONDOWN 0x020Bu
#define WM_XBUTTONUP 0x020Cu
#endif
#ifndef GET_XBUTTON_WPARAM
#define GET_XBUTTON_WPARAM(wp) (HIWORD(wp))
#endif

static HWND volatile g_win_main_hwnd = NULL;
static volatile LONG g_win_dpi_inited = 0;
static HWND g_win_raw_mouse_owners[64];
static int32_t g_win_raw_mouse_count = 0;
static SRWLOCK g_win_raw_mouse_lock = SRWLOCK_INIT;
static SRWLOCK g_win_xinput_lock = SRWLOCK_INIT;

static void win_raw_mouse_unregister_locked(HWND hwnd) {
    int32_t write_i = 0;
    for (int32_t i = 0; i < g_win_raw_mouse_count; i++) {
        if (g_win_raw_mouse_owners[i] != hwnd) {
            g_win_raw_mouse_owners[write_i++] = g_win_raw_mouse_owners[i];
        }
    }
    g_win_raw_mouse_count = write_i;
    RAWINPUTDEVICE rid;
    rid.usUsagePage = 0x01u;
    rid.usUsage = 0x02u;
    if (g_win_raw_mouse_count > 0) {
        rid.dwFlags = 0u;
        rid.hwndTarget = g_win_raw_mouse_owners[g_win_raw_mouse_count - 1];
    } else {
        rid.dwFlags = RIDEV_REMOVE;
        rid.hwndTarget = NULL;
    }
    (void)RegisterRawInputDevices(&rid, 1u, sizeof(rid));
}

static void fletch_win_init_dpi_awareness(void) {
    if (InterlockedCompareExchange(&g_win_dpi_inited, 1, 0) != 0) return;
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 != NULL) {
        typedef BOOL (WINAPI *SetProcessDpiAwarenessContextFn)(void *);
        union { FARPROC fp; SetProcessDpiAwarenessContextFn fn; } u;
        u.fp = GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (u.fn != NULL) {
            if (u.fn((void *)(intptr_t)-4)) return; /* PER_MONITOR_AWARE_V2 */
            if (u.fn((void *)(intptr_t)-3)) return; /* PER_MONITOR_AWARE */
        }
    }
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore != NULL) {
        typedef HRESULT (WINAPI *SetProcessDpiAwarenessFn)(int);
        union { FARPROC fp; SetProcessDpiAwarenessFn fn; } u;
        u.fp = GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (u.fn != NULL) {
            HRESULT hr = u.fn(2); /* PROCESS_PER_MONITOR_DPI_AWARE */
            if (SUCCEEDED(hr) || hr == E_ACCESSDENIED) { FreeLibrary(shcore); return; }
        }
        FreeLibrary(shcore);
    }
    if (u32 != NULL) {
        typedef BOOL (WINAPI *SetProcessDPIAwareFn)(void);
        union { FARPROC fp; SetProcessDPIAwareFn fn; } u;
        u.fp = GetProcAddress(u32, "SetProcessDPIAware");
        if (u.fn != NULL) (void)u.fn();
    }
}

static void fletch_win_adjust_rect_dpi(RECT *r, DWORD style, UINT dpi) {
    typedef BOOL (WINAPI *AdjustWindowRectExForDpiFn)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static AdjustWindowRectExForDpiFn pAdj = NULL;
    static int probed = 0;
    if (!probed) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32 != NULL) {
            union { FARPROC fp; AdjustWindowRectExForDpiFn fn; } u;
            u.fp = GetProcAddress(u32, "AdjustWindowRectExForDpi");
            pAdj = u.fn;
        }
        probed = 1;
    }
    if (pAdj != NULL && dpi >= 24u && dpi <= 768u) {
        (void)pAdj(r, style, FALSE, 0u, dpi);
    } else {
        AdjustWindowRect(r, style, FALSE);
    }
}

static int win_utf8_to_wide(const char *src, wchar_t *dst, int dst_cap) {
    if (dst == NULL || dst_cap <= 0) return 0;
    dst[0] = L'\0';
    if (src == NULL || src[0] == '\0') return 0;
    int n = MultiByteToWideChar(CP_UTF8, 0u, src, -1, dst, dst_cap);
    if (n <= 0) { dst[0] = L'\0'; return 0; }
    return n - 1;
}

static uint32_t win_resolve_vk(WPARAM wp, LPARAM lp) {
    uint32_t vk = (uint32_t)wp;
    uint32_t scancode = (uint32_t)((lp >> 16) & 0xFFu);
    int extended = ((lp >> 24) & 1) != 0;
    switch (vk) {
        case VK_SHIFT: {
            uint32_t mapped = (uint32_t)MapVirtualKeyW(scancode, MAPVK_VSC_TO_VK_EX);
            return (mapped == VK_LSHIFT || mapped == VK_RSHIFT) ? mapped : VK_LSHIFT;
        }
        case VK_CONTROL:
            return extended ? VK_RCONTROL : VK_LCONTROL;
        case VK_MENU:
            return extended ? VK_RMENU : VK_LMENU;
        default:
            return vk;
    }
}

static void win_mouse_btn_down(FletchWinCtx *c, HWND hwnd, uint32_t btn) {
    if (c->mouse_buttons_down == 0u) SetCapture(hwnd);
    c->mouse_buttons_down |= (1u << btn);
    win_push_event(c, FLETCH_WIN_EV_MOUSE_DOWN, btn, 0.0f, 0.0f);
}

static void win_mouse_btn_up(FletchWinCtx *c, HWND hwnd, uint32_t btn) {
    c->mouse_buttons_down &= ~(1u << btn);
    if (c->mouse_buttons_down == 0u && GetCapture() == hwnd) ReleaseCapture();
    win_push_event(c, FLETCH_WIN_EV_MOUSE_UP, btn, 0.0f, 0.0f);
}

static void win_release_all_mouse_btns(FletchWinCtx *c) {
    uint32_t mask = c->mouse_buttons_down;
    c->mouse_buttons_down = 0u;
    for (uint32_t btn = 0u; btn < 5u; btn++) {
        if ((mask & (1u << btn)) != 0u) {
            win_push_event(c, FLETCH_WIN_EV_MOUSE_UP, btn, 0.0f, 0.0f);
        }
    }
}

static void win_clip_cursor_to_client(FletchWinCtx *c) {
    if (c == NULL || !c->cursor_locked || c->hwnd == NULL || c->offscreen) return;
    if (GetForegroundWindow() != c->hwnd) return;
    RECT cr;
    if (GetClientRect(c->hwnd, &cr)) {
        POINT p0 = { cr.left, cr.top };
        POINT p1 = { cr.right, cr.bottom };
        ClientToScreen(c->hwnd, &p0);
        ClientToScreen(c->hwnd, &p1);
        RECT sr = { p0.x, p0.y, p1.x, p1.y };
        ClipCursor(&sr);
    }
}

static void win_log_d3d_err(const char *tag, ID3DBlob *err) {
    if (err == NULL) return;
    SIZE_T sz = ID3D10Blob_GetBufferSize(err);
    const char *msg = (const char *)ID3D10Blob_GetBufferPointer(err);
    if (msg != NULL && sz > 0u) {
        char buf[512];
        size_t n = sz < sizeof(buf) - 1u ? (size_t)sz : sizeof(buf) - 1u;
        memcpy(buf, msg, n);
        buf[n] = '\0';
        if (tag != NULL) OutputDebugStringA(tag);
        OutputDebugStringA(buf);
    }
}

static LRESULT CALLBACK fletch_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        if (cs != NULL && cs->lpCreateParams != NULL) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_SETCURSOR:
            if (c != NULL && LOWORD(lp) == HTCLIENT) {
                if (c->cursor_hidden) { SetCursor(NULL); return TRUE; }
                if (c->current_cursor != NULL) { SetCursor(c->current_cursor); return TRUE; }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case 0x02E0u: /* WM_DPICHANGED */
            if (c != NULL) {
                uint32_t dpi = (uint32_t)LOWORD(wp);
                if (dpi >= 24u && dpi <= 768u) c->backing_scale = (float)dpi / 96.0f;
                uint32_t old_w = c->width;
                uint32_t old_h = c->height;
                const RECT *suggested = (const RECT *)lp;
                if (suggested != NULL && !c->fullscreen) {
                    SetWindowPos(
                        hwnd, NULL,
                        suggested->left, suggested->top,
                        suggested->right - suggested->left,
                        suggested->bottom - suggested->top,
                        SWP_NOZORDER | SWP_NOACTIVATE
                    );
                }
                if (c->width == old_w && c->height == old_h) {
                    win_push_event(c, FLETCH_WIN_EV_RESIZE, 0u, (float)c->width, (float)c->height);
                }
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0u) == SC_KEYMENU) return 0;
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_CLOSE:
            if (c != NULL) win_push_event(c, FLETCH_WIN_EV_CLOSE, 0u, 0.0f, 0.0f);
            return 0;
        case WM_DESTROY:
            return 0;
        case WM_KEYDOWN:
            if (c != NULL) {
                uint32_t vk = win_resolve_vk(wp, lp);
                uint32_t rep = ((lp >> 30) & 1) != 0 ? 1u : 0u;
                if (vk < 256u) c->keys_down[vk] = 1u;
                win_push_event(c, rep ? FLETCH_WIN_EV_KEY_REPEAT : FLETCH_WIN_EV_KEY_DOWN, vk, 0.0f, 0.0f);
            }
            return 0;
        case WM_SYSKEYDOWN:
            if (c != NULL) {
                uint32_t vk = win_resolve_vk(wp, lp);
                uint32_t rep = ((lp >> 30) & 1) != 0 ? 1u : 0u;
                if (vk < 256u) c->keys_down[vk] = 1u;
                win_push_event(c, rep ? FLETCH_WIN_EV_KEY_REPEAT : FLETCH_WIN_EV_KEY_DOWN, vk, 0.0f, 0.0f);
            }
            if (wp == VK_F4 && (((lp >> 29) & 1) != 0)) {
                return DefWindowProcW(hwnd, msg, wp, lp);
            }
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (c != NULL) {
                uint32_t vk = win_resolve_vk(wp, lp);
                if (vk < 256u) c->keys_down[vk] = 0u;
                win_push_event(c, FLETCH_WIN_EV_KEY_UP, vk, 0.0f, 0.0f);
            }
            return 0;
        case WM_CHAR:
            if (c != NULL) {
                uint32_t ch = (uint32_t)wp;
                if (ch >= 0xD800u && ch <= 0xDBFFu) {
                    c->pending_high_surrogate = (uint16_t)ch;
                } else if (ch >= 0xDC00u && ch <= 0xDFFFu && c->pending_high_surrogate != 0u) {
                    uint32_t cp = 0x10000u + (((uint32_t)(c->pending_high_surrogate - 0xD800u) << 10) | (ch - 0xDC00u));
                    c->pending_high_surrogate = 0u;
                    win_push_event(c, FLETCH_WIN_EV_CHAR, cp, 0.0f, 0.0f);
                } else {
                    c->pending_high_surrogate = 0u;
                    if (ch >= 32u && ch != 127u && (ch < 0xD800u || ch > 0xDFFFu)) {
                        win_push_event(c, FLETCH_WIN_EV_CHAR, ch, 0.0f, 0.0f);
                    }
                }
            }
            return 0;
        case WM_UNICHAR:
            if (wp == UNICODE_NOCHAR) return TRUE;
            if (c != NULL) {
                c->pending_high_surrogate = 0u;
                uint32_t ch = (uint32_t)wp;
                if (ch >= 32u && ch != 127u && ch <= 0x10FFFFu && (ch < 0xD800u || ch > 0xDFFFu)) {
                    win_push_event(c, FLETCH_WIN_EV_CHAR, ch, 0.0f, 0.0f);
                }
            }
            return 0;
        case WM_KILLFOCUS:
            if (c != NULL) {
                c->pending_high_surrogate = 0u;
                c->ime_preedit[0] = '\0';
                c->ime_cursor = 0u;
                win_release_all_mouse_btns(c);
                for (uint32_t vk = 0u; vk < 256u; vk++) {
                    if (c->keys_down[vk] != 0u) {
                        c->keys_down[vk] = 0u;
                        win_push_event(c, FLETCH_WIN_EV_KEY_UP, vk, 0.0f, 0.0f);
                    }
                }
                if (c->cursor_locked) ClipCursor(NULL);
                for (DWORD ri = 0u; ri < 4u; ri++) {
                    if (c->rumble_active[ri]) {
                        XINPUT_VIBRATION zv = { 0u, 0u };
                        (void)XInputSetState(ri, &zv);
                        c->rumble_active[ri] = 0u;
                        c->rumble_end_ms[ri] = 0u;
                    }
                }
            }
            return 0;
        case WM_SETFOCUS:
            if (c != NULL) win_clip_cursor_to_client(c);
            return 0;
        case WM_MOVE:
            if (c != NULL) win_clip_cursor_to_client(c);
            return 0;
        case WM_INPUT:
            if (c != NULL && c->cursor_locked) {
                RAWINPUT ri;
                UINT sz = sizeof(ri);
                if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
                    ri.header.dwType == RIM_TYPEMOUSE) {
                    if ((ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0u) {
                        c->raw_mouse_x += (double)ri.data.mouse.lLastX;
                        c->raw_mouse_y += (double)ri.data.mouse.lLastY;
                        c->mouse_x = (float)c->raw_mouse_x;
                        c->mouse_y = (float)c->raw_mouse_y;
                        win_push_event(c, FLETCH_WIN_EV_MOUSE_MOVE, 0u, c->mouse_x, c->mouse_y);
                    } else {
                        int is_virt = (ri.data.mouse.usFlags & MOUSE_VIRTUAL_DESKTOP) != 0u;
                        double span_x = (double)GetSystemMetrics(is_virt ? SM_CXVIRTUALSCREEN : SM_CXSCREEN);
                        double span_y = (double)GetSystemMetrics(is_virt ? SM_CYVIRTUALSCREEN : SM_CYSCREEN);
                        if (span_x > 0.0 && span_y > 0.0) {
                            double ax = ((double)ri.data.mouse.lLastX / 65535.0) * span_x;
                            double ay = ((double)ri.data.mouse.lLastY / 65535.0) * span_y;
                            if (c->raw_abs_valid) {
                                c->raw_mouse_x += ax - c->raw_abs_x;
                                c->raw_mouse_y += ay - c->raw_abs_y;
                                c->mouse_x = (float)c->raw_mouse_x;
                                c->mouse_y = (float)c->raw_mouse_y;
                                win_push_event(c, FLETCH_WIN_EV_MOUSE_MOVE, 0u, c->mouse_x, c->mouse_y);
                            }
                            c->raw_abs_x = ax;
                            c->raw_abs_y = ay;
                            c->raw_abs_valid = 1;
                        }
                    }
                }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_CAPTURECHANGED:
            if (c != NULL && (HWND)lp != hwnd) {
                win_release_all_mouse_btns(c);
            }
            return 0;
        case WM_DROPFILES:
            if (c != NULL) {
                HDROP hd = (HDROP)wp;
                UINT cnt = DragQueryFileW(hd, 0xFFFFFFFFu, NULL, 0u);
                for (UINT i = 0u; i < cnt && c->drop_count < 32u; i++) {
                    wchar_t wbuf[1024];
                    UINT wlen = DragQueryFileW(hd, i, wbuf, 1024u);
                    if (wlen > 0u) {
                        int ulen = WideCharToMultiByte(CP_UTF8, 0u, wbuf, (int)wlen, c->drop_paths[c->drop_tail], 1023, NULL, NULL);
                        if (ulen > 0) {
                            c->drop_paths[c->drop_tail][ulen] = '\0';
                            c->drop_tail = (c->drop_tail + 1u) % 32u;
                            c->drop_count += 1u;
                        }
                    }
                }
                DragFinish(hd);
            }
            return 0;
        case WM_IME_COMPOSITION:
            if (c != NULL) {
                HIMC himc = ImmGetContext(hwnd);
                if (himc != NULL) {
                    if ((lp & GCS_COMPSTR) != 0) {
                        LONG bytes = ImmGetCompositionStringW(himc, GCS_COMPSTR, NULL, 0u);
                        if (bytes > 0) {
                            wchar_t wbuf[256];
                            memset(wbuf, 0, sizeof(wbuf));
                            LONG got = ImmGetCompositionStringW(himc, GCS_COMPSTR, wbuf, (DWORD)sizeof(wbuf));
                            if (got <= 0) {
                                c->ime_preedit[0] = '\0';
                                c->ime_cursor = 0u;
                            } else {
                                size_t got_bytes = (size_t)got;
                                if (got_bytes > sizeof(wbuf)) got_bytes = sizeof(wbuf);
                                size_t wlen = got_bytes / sizeof(wchar_t);
                                int ulen = WideCharToMultiByte(CP_UTF8, 0u, wbuf, (int)wlen, c->ime_preedit, 511, NULL, NULL);
                                c->ime_preedit[ulen > 0 ? ulen : 0] = '\0';
                                LONG cur_w = ImmGetCompositionStringW(himc, GCS_CURSORPOS, NULL, 0);
                                if (cur_w > 0 && ulen > 0) {
                                    int cw_clamped = ((size_t)cur_w < wlen) ? (int)cur_w : (int)wlen;
                                    int ucur = WideCharToMultiByte(CP_UTF8, 0u, wbuf, cw_clamped, NULL, 0, NULL, NULL);
                                    c->ime_cursor = (ucur > 0 && ucur <= ulen) ? (uint32_t)ucur : (uint32_t)ulen;
                                } else {
                                    c->ime_cursor = (cur_w == 0) ? 0u : ((ulen > 0) ? (uint32_t)ulen : 0u);
                                }
                            }
                        } else {
                            c->ime_preedit[0] = '\0';
                            c->ime_cursor = 0u;
                        }
                    }
                    ImmReleaseContext(hwnd, himc);
                }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_IME_ENDCOMPOSITION:
            if (c != NULL) {
                c->ime_preedit[0] = '\0';
                c->ime_cursor = 0u;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_LBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 0u);
            return 0;
        case WM_LBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 0u);
            return 0;
        case WM_RBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 1u);
            return 0;
        case WM_RBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 1u);
            return 0;
        case WM_MBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 2u);
            return 0;
        case WM_MBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 2u);
            return 0;
        case WM_XBUTTONDOWN:
            if (c != NULL) {
                uint32_t xb = (GET_XBUTTON_WPARAM(wp) == 1u) ? 3u : 4u;
                win_mouse_btn_down(c, hwnd, xb);
            }
            return TRUE;
        case WM_XBUTTONUP:
            if (c != NULL) {
                uint32_t xb = (GET_XBUTTON_WPARAM(wp) == 1u) ? 3u : 4u;
                win_mouse_btn_up(c, hwnd, xb);
            }
            return TRUE;
        case WM_MOUSEMOVE:
            if (c != NULL) {
                if (c->cursor_locked && c->raw_input_registered) return 0;
                float mx = (float)(short)(lp & 0xFFFF);
                float my = (float)(short)((lp >> 16) & 0xFFFF);
                if (c->cursor_locked && !c->raw_input_registered && c->hwnd != NULL) {
                    RECT cr;
                    if (GetClientRect(c->hwnd, &cr)) {
                        int cx = (cr.left + cr.right) / 2;
                        int cy = (cr.top + cr.bottom) / 2;
                        float dx = mx - (float)cx;
                        float dy = my - (float)cy;
                        if (dx != 0.0f || dy != 0.0f) {
                            c->raw_mouse_x += (double)dx;
                            c->raw_mouse_y += (double)dy;
                            c->mouse_x = (float)c->raw_mouse_x;
                            c->mouse_y = (float)c->raw_mouse_y;
                            POINT sp = { cx, cy };
                            ClientToScreen(c->hwnd, &sp);
                            SetCursorPos(sp.x, sp.y);
                            win_push_event(c, FLETCH_WIN_EV_MOUSE_MOVE, 0u, c->mouse_x, c->mouse_y);
                        }
                        return 0;
                    }
                }
                c->raw_mouse_x = (double)mx;
                c->raw_mouse_y = (double)my;
                c->mouse_x = mx;
                c->mouse_y = my;
                win_push_event(c, FLETCH_WIN_EV_MOUSE_MOVE, 0u, mx, my);
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (c != NULL) {
                float dy = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
                win_push_event(c, FLETCH_WIN_EV_MOUSE_WHEEL, 0u, 0.0f, dy);
            }
            return 0;
        case 0x020Eu: /* WM_MOUSEHWHEEL */
            if (c != NULL) {
                float dx = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
                win_push_event(c, FLETCH_WIN_EV_MOUSE_WHEEL, 0u, dx, 0.0f);
            }
            return 0;
        case WM_SIZE:
            if (c != NULL) {
                uint32_t nw = (uint32_t)(lp & 0xFFFF);
                uint32_t nh = (uint32_t)((lp >> 16) & 0xFFFF);
                if (nw > 0u && nh > 0u && (nw != c->width || nh != c->height || c->rtv == NULL)) {
                    c->width = nw;
                    c->height = nh;
                    if (c->swap != NULL && c->d3d_ready) {
                        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
                        win_reset_state_shadow(c);
                        win_release_targets(c);
                        HRESULT hr = IDXGISwapChain_ResizeBuffers(c->swap, 0u, nw, nh, DXGI_FORMAT_UNKNOWN, 0u);
                        if (SUCCEEDED(hr)) {
                            (void)win_create_main_targets(c, nw, nh);
                        } else if (win_hr_device_lost(hr)) {
                            c->d3d_ready = 0;
                        }
                    }
                    win_push_event(c, FLETCH_WIN_EV_RESIZE, 0u, (float)nw, (float)nh);
                }
                win_clip_cursor_to_client(c);
            }
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

typedef struct FletchWinDxbcCacheEntry {
    uint64_t hash;
    size_t src_len;
    char *src;
    char entry[32];
    char profile[16];
    uint8_t opaque_macro;
    uint8_t *dxbc;
    size_t dxbc_len;
} FletchWinDxbcCacheEntry;

#define FLETCH_WIN_DXBC_CACHE_CAP 64u
static SRWLOCK g_win_dxbc_lock = SRWLOCK_INIT;
static FletchWinDxbcCacheEntry g_win_dxbc_cache[FLETCH_WIN_DXBC_CACHE_CAP];
static size_t g_win_dxbc_cache_len = 0u;
static int g_win_dxbc_atexit_reg = 0;

static void win_dxbc_cache_cleanup(void) {
    AcquireSRWLockExclusive(&g_win_dxbc_lock);
    for (size_t i = 0u; i < g_win_dxbc_cache_len; i++) {
        free(g_win_dxbc_cache[i].src);
        free(g_win_dxbc_cache[i].dxbc);
        g_win_dxbc_cache[i].src = NULL;
        g_win_dxbc_cache[i].dxbc = NULL;
    }
    g_win_dxbc_cache_len = 0u;
    ReleaseSRWLockExclusive(&g_win_dxbc_lock);
}

static uint64_t win_hash_bytes64(const char *data, size_t len, uint64_t seed) {
    uint64_t h = seed;
    for (size_t i = 0u; i < len; i++) {
        h ^= (uint64_t)(uint8_t)data[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

static inline void win_dxbc_release(FletchWinDxbcBuf *b) {
    if (b != NULL && b->blob != NULL) {
        ID3D10Blob_Release(b->blob);
        b->blob = NULL;
    }
    if (b != NULL) { b->ptr = NULL; b->len = 0u; }
}

static int win_compile_hlsl_cached(
    const char *src,
    size_t src_len,
    const D3D_SHADER_MACRO *macros,
    const char *entry,
    const char *profile,
    const char *label,
    int log_err,
    FletchWinDxbcBuf *out_buf
) {
    memset(out_buf, 0, sizeof(*out_buf));
    int cacheable = 0;
    uint8_t opaque_macro = 0u;
    size_t elen = strlen(entry);
    size_t plen = strlen(profile);
    if (elen < 32u && plen < 16u && src_len > 0u && src_len <= 262144u) {
        if (macros == NULL) {
            cacheable = 1;
            opaque_macro = 0u;
        } else if (macros[0].Name != NULL && strcmp(macros[0].Name, "FLETCH_OPAQUE_3D") == 0 &&
                   macros[0].Definition != NULL && strcmp(macros[0].Definition, "1") == 0 &&
                   macros[1].Name == NULL) {
            cacheable = 1;
            opaque_macro = 1u;
        }
    }
    uint64_t h = 0u;
    if (cacheable) {
        h = win_hash_bytes64(src, src_len, 0xcbf29ce484222325ULL);
        h = win_hash_bytes64(entry, elen, h);
        h = win_hash_bytes64(profile, plen, h ^ (uint64_t)opaque_macro);
        AcquireSRWLockExclusive(&g_win_dxbc_lock);
        for (size_t i = 0u; i < g_win_dxbc_cache_len; i++) {
            const FletchWinDxbcCacheEntry *e = &g_win_dxbc_cache[i];
            if (e->hash == h && e->src_len == src_len && e->opaque_macro == opaque_macro &&
                strcmp(e->entry, entry) == 0 && strcmp(e->profile, profile) == 0 &&
                memcmp(e->src, src, src_len) == 0) {
                out_buf->ptr = e->dxbc;
                out_buf->len = e->dxbc_len;
                out_buf->blob = NULL;
                ReleaseSRWLockExclusive(&g_win_dxbc_lock);
                return 1;
            }
        }
        ReleaseSRWLockExclusive(&g_win_dxbc_lock);
    }
    ID3DBlob *blob = NULL;
    ID3DBlob *err = NULL;
    HRESULT hr = D3DCompile(src, src_len, label, macros, NULL, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0u, &blob, &err);
    if (FAILED(hr) && err != NULL && log_err) {
        win_log_d3d_err("fletch_win: HLSL compile failed: ", err);
    }
    if (err != NULL) ID3D10Blob_Release(err);
    if (FAILED(hr) || blob == NULL) {
        if (blob != NULL) ID3D10Blob_Release(blob);
        return 0;
    }
    const uint8_t *bp = (const uint8_t *)ID3D10Blob_GetBufferPointer(blob);
    size_t bl = ID3D10Blob_GetBufferSize(blob);
    if (cacheable && bp != NULL && bl > 0u) {
        AcquireSRWLockExclusive(&g_win_dxbc_lock);
        if (!g_win_dxbc_atexit_reg) {
            g_win_dxbc_atexit_reg = 1;
            (void)atexit(win_dxbc_cache_cleanup);
        }
        if (g_win_dxbc_cache_len < FLETCH_WIN_DXBC_CACHE_CAP) {
            int dup = 0;
            for (size_t i = 0u; i < g_win_dxbc_cache_len; i++) {
                const FletchWinDxbcCacheEntry *e = &g_win_dxbc_cache[i];
                if (e->hash == h && e->src_len == src_len && e->opaque_macro == opaque_macro &&
                    strcmp(e->entry, entry) == 0 && strcmp(e->profile, profile) == 0 &&
                    memcmp(e->src, src, src_len) == 0) {
                    out_buf->ptr = e->dxbc;
                    out_buf->len = e->dxbc_len;
                    out_buf->blob = NULL;
                    dup = 1;
                    break;
                }
            }
            if (!dup) {
                char *sc = (char *)malloc(src_len);
                uint8_t *bc = (uint8_t *)malloc(bl);
                if (sc != NULL && bc != NULL) {
                    memcpy(sc, src, src_len);
                    memcpy(bc, bp, bl);
                    FletchWinDxbcCacheEntry *dst = &g_win_dxbc_cache[g_win_dxbc_cache_len++];
                    dst->hash = h;
                    dst->src_len = src_len;
                    dst->src = sc;
                    memcpy(dst->entry, entry, elen + 1u);
                    memcpy(dst->profile, profile, plen + 1u);
                    dst->opaque_macro = opaque_macro;
                    dst->dxbc = bc;
                    dst->dxbc_len = bl;
                    out_buf->ptr = dst->dxbc;
                    out_buf->len = dst->dxbc_len;
                    out_buf->blob = NULL;
                    ReleaseSRWLockExclusive(&g_win_dxbc_lock);
                    ID3D10Blob_Release(blob);
                    return 1;
                }
                free(sc);
                free(bc);
            } else {
                ReleaseSRWLockExclusive(&g_win_dxbc_lock);
                ID3D10Blob_Release(blob);
                return 1;
            }
        }
        ReleaseSRWLockExclusive(&g_win_dxbc_lock);
    }
    out_buf->ptr = bp;
    out_buf->len = bl;
    out_buf->blob = blob;
    return 1;
}

static int win_compile_hlsl_macros(const char *src, size_t src_len, const D3D_SHADER_MACRO *macros, const char *entry, const char *profile, FletchWinDxbcBuf *out_buf) {
    return win_compile_hlsl_cached(src, src_len, macros, entry, profile, "fletch.hlsl", 1, out_buf);
}

static int win_compile_hlsl_len(const char *src, size_t src_len, const char *entry, const char *profile, FletchWinDxbcBuf *out_buf) {
    return win_compile_hlsl_macros(src, src_len, NULL, entry, profile, out_buf);
}

static int win_compile_hlsl(const char *src, const char *entry, const char *profile, FletchWinDxbcBuf *out_buf) {
    return win_compile_hlsl_len(src, strlen(src), entry, profile, out_buf);
}

static int win_init_d3d(FletchWinCtx *c, HWND hwnd, uint32_t w, uint32_t h) {
    D3D_DRIVER_TYPE drivers[2] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };
    HRESULT hr = E_FAIL;
    for (int i = 0; i < 2; i++) {
        if (hwnd != NULL) {
            DXGI_SWAP_CHAIN_DESC sd;
            memset(&sd, 0, sizeof(sd));
            sd.BufferCount = 2u;
            sd.BufferDesc.Width = w;
            sd.BufferDesc.Height = h;
            sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            sd.OutputWindow = hwnd;
            sd.SampleDesc.Count = 1u;
            sd.Windowed = TRUE;
            sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            hr = D3D11CreateDeviceAndSwapChain(
                NULL, drivers[i], NULL, 0u, NULL, 0u, D3D11_SDK_VERSION,
                &sd, &c->swap, &c->dev, NULL, &c->ic
            );
            if (FAILED(hr)) {
                if (c->swap != NULL) { IDXGISwapChain_Release(c->swap); c->swap = NULL; }
                if (c->ic != NULL) { ID3D11DeviceContext_Release(c->ic); c->ic = NULL; }
                if (c->dev != NULL) { ID3D11Device_Release(c->dev); c->dev = NULL; }
                sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
                hr = D3D11CreateDeviceAndSwapChain(
                    NULL, drivers[i], NULL, 0u, NULL, 0u, D3D11_SDK_VERSION,
                    &sd, &c->swap, &c->dev, NULL, &c->ic
                );
            }
        } else {
            hr = D3D11CreateDevice(
                NULL, drivers[i], NULL, 0u, NULL, 0u, D3D11_SDK_VERSION,
                &c->dev, NULL, &c->ic
            );
        }
        if (SUCCEEDED(hr) && c->dev != NULL && c->ic != NULL) {
            c->is_warp = (drivers[i] == D3D_DRIVER_TYPE_WARP) ? 1 : 0;
            break;
        }
        if (c->swap != NULL) { IDXGISwapChain_Release(c->swap); c->swap = NULL; }
        if (c->ic != NULL) { ID3D11DeviceContext_Release(c->ic); c->ic = NULL; }
        if (c->dev != NULL) { ID3D11Device_Release(c->dev); c->dev = NULL; }
    }
    if (c->dev == NULL || c->ic == NULL) return 0;

    if (!win_create_main_targets(c, w, h)) return 0;

    FletchWinDxbcBuf vs2b = {0}, vs3b = {0}, vs3ib = {0}, vsshb = {0}, vsshib = {0}, vsskyb = {0};
    FletchWinDxbcBuf psb = {0}, ps3b = {0}, psskyb = {0};
    if (!win_compile_hlsl(kFletchHlsl2D, "vs_main", "vs_5_0", &vs2b)) return 0;
    FletchWinDxbcBuf vs3sib = {0}, vsshsib = {0};
    if (!win_compile_hlsl(kFletchHlsl3D, "vs_main", "vs_5_0", &vs3b) ||
        !win_compile_hlsl(kFletchHlsl3DInst, "vs_main", "vs_5_0", &vs3ib) ||
        !win_compile_hlsl(kFletchHlsl3DSkinInst, "vs_main", "vs_5_0", &vs3sib) ||
        !win_compile_hlsl(kFletchHlslShadow, "vs_main", "vs_5_0", &vsshb) ||
        !win_compile_hlsl(kFletchHlslShadowInst, "vs_main", "vs_5_0", &vsshib) ||
        !win_compile_hlsl(kFletchHlslShadowSkinInst, "vs_main", "vs_5_0", &vsshsib) ||
        !win_compile_hlsl(kFletchHlslSkyboxVs, "vs_main", "vs_5_0", &vsskyb) ||
        !win_compile_hlsl(kFletchHlslPs, "ps_main", "ps_5_0", &psb) ||
        !win_compile_hlsl(kFletchHlslPs3D, "ps_main", "ps_5_0", &ps3b) ||
        !win_compile_hlsl(kFletchHlslSkyboxPs, "ps_main", "ps_5_0", &psskyb)) {
        win_dxbc_release(&vs2b);
        win_dxbc_release(&vs3b);
        win_dxbc_release(&vs3ib);
        win_dxbc_release(&vs3sib);
        win_dxbc_release(&vsshb);
        win_dxbc_release(&vsshib);
        win_dxbc_release(&vsshsib);
        win_dxbc_release(&vsskyb);
        win_dxbc_release(&psb);
        win_dxbc_release(&ps3b);
        win_dxbc_release(&psskyb);
        return 0;
    }

    int ok = 1;
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vs2b.ptr, vs2b.len, NULL, &c->vs2d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vs3b.ptr, vs3b.len, NULL, &c->vs3d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vs3ib.ptr, vs3ib.len, NULL, &c->vs3d_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vs3sib.ptr, vs3sib.len, NULL, &c->vs3d_skin_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vsshb.ptr, vsshb.len, NULL, &c->vs_shadow));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vsshib.ptr, vsshib.len, NULL, &c->vs_shadow_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vsshsib.ptr, vsshsib.len, NULL, &c->vs_shadow_skin_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, vsskyb.ptr, vsskyb.len, NULL, &c->vs_sky));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, psb.ptr, psb.len, NULL, &c->ps));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, ps3b.ptr, ps3b.len, NULL, &c->ps3d));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, psskyb.ptr, psskyb.len, NULL, &c->ps_sky));
    {
        FletchWinDxbcBuf psdrb = {0};
        if (win_compile_hlsl(kFletchHlslDepthResPs, "ps_main", "ps_5_0", &psdrb)) {
            ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, psdrb.ptr, psdrb.len, NULL, &c->ps_depth_res));
            win_dxbc_release(&psdrb);
        } else {
            ok = 0;
        }
    }
    c->ps3d_opaque_tried = 1;
    {
        static const D3D_SHADER_MACRO kOpaque3dMacros[] = { { "FLETCH_OPAQUE_3D", "1" }, { NULL, NULL } };
        FletchWinDxbcBuf ps3ob = {0};
        if (win_compile_hlsl_macros(kFletchHlslPs3D, strlen(kFletchHlslPs3D), kOpaque3dMacros, "ps_main", "ps_5_0", &ps3ob)) {
            (void)win_check_hr(c, ID3D11Device_CreatePixelShader(c->dev, ps3ob.ptr, ps3ob.len, NULL, &c->ps3d_opaque));
            win_dxbc_release(&ps3ob);
        }
    }

    D3D11_INPUT_ELEMENT_DESC ie2[3] = {
        { "POSITION", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 8u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "COLOR",    0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 16u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
    };
    D3D11_INPUT_ELEMENT_DESC ie3[4] = {
        { "POSITION", 0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "NORMAL",   0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 24u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "COLOR",    0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 32u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
    };
    D3D11_INPUT_ELEMENT_DESC ie3s[6] = {
        { "POSITION",     0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "NORMAL",       0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "TEXCOORD",     0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 24u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "COLOR",        0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 32u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "BLENDINDICES", 0u, DXGI_FORMAT_R8G8B8A8_UINT, 2u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "BLENDWEIGHT",  0u, DXGI_FORMAT_R32G32B32A32_FLOAT, 2u, 4u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
    };
    ok = ok && SUCCEEDED(ID3D11Device_CreateInputLayout(c->dev, ie2, 3u, vs2b.ptr, vs2b.len, &c->il2d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateInputLayout(c->dev, ie3, 4u, vs3b.ptr, vs3b.len, &c->il3d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateInputLayout(c->dev, ie3s, 6u, vs3sib.ptr, vs3sib.len, &c->il3d_skin));
    win_dxbc_release(&vs2b); win_dxbc_release(&vs3b); win_dxbc_release(&vs3ib); win_dxbc_release(&vs3sib);
    win_dxbc_release(&vsshb); win_dxbc_release(&vsshib); win_dxbc_release(&vsshsib); win_dxbc_release(&vsskyb);
    win_dxbc_release(&psb); win_dxbc_release(&ps3b); win_dxbc_release(&psskyb);
    if (!ok) return 0;

    D3D11_BUFFER_DESC cbd;
    memset(&cbd, 0, sizeof(cbd));
    cbd.ByteWidth = (UINT)sizeof(FletchWinUniforms2D);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb2d))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinUniforms3D);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb3d))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinEnvShadowUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_env))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinExt3DUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_ext3d))) return 0;
    cbd.ByteWidth = 4096u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_bones))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinShader3DScene);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_c3d_scene))) return 0;
    cbd.ByteWidth = 1024u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_c3d_params))) return 0;
    memset(&c->ext3d, 0, sizeof(c->ext3d));
    c->ext3d.pbr_ext[2] = 0.2f;
    c->ext3d.extra_meta[1] = 1.0f;
    c->ext3d.fog_height[2] = 1.0f;
    c->ext3d.sheen_color_rough[3] = 0.5f;
    c->ext_dirty = 1;
    c->ext_cb_w = -1.0f;
    c->ext_cb_h = -1.0f;
    c->env_dirty = 1;
    c->env_cb_mode = -1;
    cbd.ByteWidth = (UINT)sizeof(FletchWinSkyboxUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sky))) return 0;
    cbd.ByteWidth = 32u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sh_frame))) return 0;
    cbd.ByteWidth = 4096u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sh_params))) return 0;

    D3D11_RASTERIZER_DESC rd;
    memset(&rd, 0, sizeof(rd));
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.FrontCounterClockwise = TRUE;
    rd.ScissorEnable = TRUE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D11Device_CreateRasterizerState(c->dev, &rd, &c->rs))) return 0;
    const D3D11_CULL_MODE cull_modes[3] = { D3D11_CULL_NONE, D3D11_CULL_BACK, D3D11_CULL_FRONT };
    for (uint32_t cm = 0u; cm < 3u; cm++) {
        rd.CullMode = cull_modes[cm];
        if (FAILED(ID3D11Device_CreateRasterizerState(c->dev, &rd, &c->rs3d[cm]))) return 0;
    }

    D3D11_DEPTH_STENCIL_DESC dsd;
    memset(&dsd, 0, sizeof(dsd));
    dsd.DepthEnable = FALSE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds2d))) return 0;
    c->ds2d_stencil[0] = c->ds2d;
    ID3D11DepthStencilState_AddRef(c->ds2d_stencil[0]);
    const D3D11_COMPARISON_FUNC st_cmps[4] = {
        D3D11_COMPARISON_ALWAYS,    // 1: MaskWrite
        D3D11_COMPARISON_EQUAL,     // 2: TestEq
        D3D11_COMPARISON_NOT_EQUAL, // 3: TestNeq
        D3D11_COMPARISON_NOT_EQUAL, // 4: TestNeqWrite
    };
    const D3D11_STENCIL_OP st_pass[4] = {
        D3D11_STENCIL_OP_REPLACE,
        D3D11_STENCIL_OP_KEEP,
        D3D11_STENCIL_OP_KEEP,
        D3D11_STENCIL_OP_REPLACE,
    };
    const UINT8 st_wmasks[4] = { 0xFFu, 0x00u, 0x00u, 0xFFu };
    for (uint32_t sm = 0u; sm < 4u; sm++) {
        D3D11_DEPTH_STENCIL_DESC sd;
        memset(&sd, 0, sizeof(sd));
        sd.DepthEnable = FALSE;
        sd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        sd.DepthFunc = D3D11_COMPARISON_ALWAYS;
        sd.StencilEnable = TRUE;
        sd.StencilReadMask = 0xFFu;
        sd.StencilWriteMask = st_wmasks[sm];
        sd.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
        sd.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;
        sd.FrontFace.StencilPassOp = st_pass[sm];
        sd.FrontFace.StencilFunc = st_cmps[sm];
        sd.BackFace = sd.FrontFace;
        if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &sd, &c->ds2d_stencil[sm + 1u]))) return 0;
    }
    c->stencil_mode = 0u;
    c->stencil_ref = 0u;
    const D3D11_COMPARISON_FUNC cmp_fns[3] = { D3D11_COMPARISON_LESS, D3D11_COMPARISON_LESS_EQUAL, D3D11_COMPARISON_ALWAYS };
    for (uint32_t dt = 0u; dt < 3u; dt++) {
        for (uint32_t dw = 0u; dw < 2u; dw++) {
            dsd.DepthEnable = TRUE;
            dsd.DepthWriteMask = dw ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
            dsd.DepthFunc = cmp_fns[dt];
            if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds3d_states[dt][dw]))) return 0;
        }
    }
    c->ds3d = c->ds3d_states[0][1];
    ID3D11DepthStencilState_AddRef(c->ds3d);
    c->depth_test_3d = 0u;
    c->depth_write_3d = 1u;
    c->cull_mode_3d = 0u;
    c->blend_mode_3d = 0u;
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds_sky))) return 0;
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds_depth_res))) return 0;

    for (uint32_t m = 0u; m < 8u; m++) {
        D3D11_BLEND_DESC bd;
        memset(&bd, 0, sizeof(bd));
        D3D11_RENDER_TARGET_BLEND_DESC *rt = &bd.RenderTarget[0];
        if (m == 4u) {
            rt->BlendEnable = FALSE;
            rt->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
            if (FAILED(ID3D11Device_CreateBlendState(c->dev, &bd, &c->blend[m]))) return 0;
            continue;
        }
        if (m == 7u) {
            rt->BlendEnable = FALSE;
            rt->RenderTargetWriteMask = 0u;
            if (FAILED(ID3D11Device_CreateBlendState(c->dev, &bd, &c->blend[m]))) return 0;
            continue;
        }
        rt->BlendEnable = TRUE;
        rt->BlendOp = D3D11_BLEND_OP_ADD;
        rt->BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (m == 1u) {
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = D3D11_BLEND_ONE;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else if (m == 2u) {
            rt->SrcBlend = D3D11_BLEND_DEST_COLOR;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else if (m == 3u) {
            rt->SrcBlend = D3D11_BLEND_ONE;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ONE;
            rt->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        } else if (m == 5u) {
            rt->SrcBlend = D3D11_BLEND_INV_DEST_COLOR;
            rt->DestBlend = D3D11_BLEND_ONE;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else if (m == 6u) {
            rt->BlendOp = D3D11_BLEND_OP_REV_SUBTRACT;
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = D3D11_BLEND_ONE;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else {
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ONE;
            rt->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        }
        if (FAILED(ID3D11Device_CreateBlendState(c->dev, &bd, &c->blend[m]))) return 0;
    }

    const UINT aniso_vals[5] = { 1u, 2u, 4u, 8u, 16u };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ai = 0u; ai < 5u; ai++) {
                D3D11_SAMPLER_DESC sd;
                memset(&sd, 0, sizeof(sd));
                if (fi > 0u && ai > 0u) {
                    sd.Filter = D3D11_FILTER_ANISOTROPIC;
                    sd.MaxAnisotropy = aniso_vals[ai];
                    sd.MaxLOD = D3D11_FLOAT32_MAX;
                } else {
                    sd.Filter = (fi == 2u) ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : ((fi == 1u) ? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT);
                    sd.MaxAnisotropy = 1u;
                    sd.MaxLOD = (fi == 2u) ? D3D11_FLOAT32_MAX : 0.0f;
                }
                D3D11_TEXTURE_ADDRESS_MODE am = (wi != 0u) ? D3D11_TEXTURE_ADDRESS_WRAP : D3D11_TEXTURE_ADDRESS_CLAMP;
                sd.AddressU = am;
                sd.AddressV = am;
                sd.AddressW = am;
                sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
                if (FAILED(ID3D11Device_CreateSamplerState(c->dev, &sd, &c->samplers[fi * 10u + wi * 5u + ai]))) return 0;
            }
        }
    }
    {
        D3D11_SAMPLER_DESC sd;
        memset(&sd, 0, sizeof(sd));
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sd.MaxLOD = 0.0f;
        if (FAILED(ID3D11Device_CreateSamplerState(c->dev, &sd, &c->shadow_sampler))) return 0;
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(ID3D11Device_CreateSamplerState(c->dev, &sd, &c->env_sampler))) return 0;
    }

    c->msaa4_supported = 0;
    c->msaa4_hdr_supported = 0;
    c->msaa4_quality = 0u;
    UINT msaa_q_c = 0u;
    UINT msaa_q_d = 0u;
    UINT msaa_q_h = 0u;
    if (SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_R8G8B8A8_UNORM, 4u, &msaa_q_c)) &&
        msaa_q_c > 0u &&
        SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_D24_UNORM_S8_UINT, 4u, &msaa_q_d)) &&
        msaa_q_d > 0u) {
        c->msaa4_supported = 1;
        c->msaa4_quality = 0u;
    }
    if (c->msaa4_supported &&
        SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_R16G16B16A16_FLOAT, 4u, &msaa_q_h)) &&
        msaa_q_h > 0u) {
        c->msaa4_hdr_supported = 1;
    }

    float one_f = 1.0f;
    D3D11_TEXTURE2D_DESC dsh;
    memset(&dsh, 0, sizeof(dsh));
    dsh.Width = 1u; dsh.Height = 1u; dsh.MipLevels = 1u; dsh.ArraySize = 1u;
    dsh.Format = DXGI_FORMAT_R32_FLOAT; dsh.SampleDesc.Count = 1u;
    dsh.Usage = D3D11_USAGE_IMMUTABLE; dsh.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA dsd_init;
    dsd_init.pSysMem = &one_f; dsd_init.SysMemPitch = 4u; dsd_init.SysMemSlicePitch = 4u;
    if (FAILED(ID3D11Device_CreateTexture2D(c->dev, &dsh, &dsd_init, &c->dummy_shadow_tex))) return 0;
    if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->dummy_shadow_tex, NULL, &c->dummy_shadow_srv))) return 0;

    uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
    D3D11_TEXTURE2D_DESC wtd;
    memset(&wtd, 0, sizeof(wtd));
    wtd.Width = 1u;
    wtd.Height = 1u;
    wtd.MipLevels = 1u;
    wtd.ArraySize = 1u;
    wtd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    wtd.SampleDesc.Count = 1u;
    wtd.Usage = D3D11_USAGE_IMMUTABLE;
    wtd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init_d;
    init_d.pSysMem = white_px;
    init_d.SysMemPitch = 4u;
    init_d.SysMemSlicePitch = 4u;
    if (FAILED(ID3D11Device_CreateTexture2D(c->dev, &wtd, &init_d, &c->white_tex))) return 0;
    if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->white_tex, NULL, &c->white_srv))) return 0;

    c->d3d_ready = 1;
    return 1;
}

static void win_active_target(
    FletchWinCtx *c,
    ID3D11RenderTargetView **out_rtv,
    ID3D11DepthStencilView **out_dsv,
    uint32_t *out_w,
    uint32_t *out_h
) {
    if (c->rt_depth > 0) {
        FletchWinRtSlot *rt = &c->rt[c->rt_stack[c->rt_depth - 1]];
        *out_rtv = (rt->msaa_samples > 1u && rt->msaa_rtv != NULL) ? rt->msaa_rtv : rt->rtv;
        *out_dsv = (rt->msaa_samples > 1u && rt->msaa_dsv != NULL) ? rt->msaa_dsv : rt->dsv;
        *out_w = rt->width;
        *out_h = rt->height;
    } else {
        *out_rtv = c->rtv;
        *out_dsv = c->dsv;
        *out_w = c->width;
        *out_h = c->height;
    }
}

static int32_t validate_cmds(size_t index_count, const FletchWinDrawCmd *cmds, size_t cmd_count) {
    for (size_t i = 0u; i < cmd_count; i++) {
        size_t first = (size_t)cmds[i].first_index;
        size_t count = (size_t)cmds[i].index_count;
        if (first > index_count || count > index_count - first) return 0;
    }
    return 1;
}

static uint32_t win_alloc_tex_slot(FletchWinCtx *c) {
    if (c->tex_free_len > 0u) {
        return c->tex_free[--c->tex_free_len];
    }
    if (c->tex_len == c->tex_cap) {
        size_t nc = c->tex_cap == 0u ? 16u : c->tex_cap * 2u;
        FletchWinTexSlot *nt = (FletchWinTexSlot *)realloc(c->tex, nc * sizeof(FletchWinTexSlot));
        if (nt == NULL) return UINT32_MAX;
        memset(nt + c->tex_cap, 0, (nc - c->tex_cap) * sizeof(FletchWinTexSlot));
        c->tex = nt;
        c->tex_cap = nc;
    }
    uint32_t slot = (uint32_t)c->tex_len++;
    c->tex[slot].gen = 1u;
    return slot;
}

static int win_active_is_hdr(const FletchWinCtx *c) {
    if (c->rt_depth > 0) {
        int32_t rt_i = c->rt_stack[c->rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < c->rt_len && c->rt[rt_i].alive) {
            return c->rt[rt_i].hdr != 0u;
        }
    }
    return 0;
}

static int win_is_active_rt_tex(const FletchWinCtx *c, uint32_t slot, uint32_t gen) {
    if (c->rt_depth <= 0 || gen == 0u) return 0;
    int32_t rt_i = c->rt_stack[c->rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= c->rt_len || !c->rt[rt_i].alive) return 0;
    if (c->rt[rt_i].tex_slot == slot && c->rt[rt_i].tex_gen == gen) return 1;
    if (c->rt[rt_i].depth_tex_gen != 0u && c->rt[rt_i].depth_tex_slot == slot && c->rt[rt_i].depth_tex_gen == gen) return 1;
    return 0;
}

static inline void win_reset_state_shadow(FletchWinCtx *c) {
    uint8_t cb2d_v = c->sh.cb2d_valid;
    float cb2d_w = c->sh.cb2d_w;
    float cb2d_h = c->sh.cb2d_h;
    uint8_t c3d_pv = c->sh.c3d_params_valid;
    if (c3d_pv) {
        uint8_t tmp_p[1024];
        memcpy(tmp_p, c->sh.c3d_params_cache, 1024u);
        memset(&c->sh, 0, sizeof(c->sh));
        memcpy(c->sh.c3d_params_cache, tmp_p, 1024u);
        c->sh.c3d_params_valid = 1u;
    } else {
        memset(&c->sh, 0, sizeof(c->sh));
    }
    c->sh.cb2d_valid = cb2d_v;
    c->sh.cb2d_w = cb2d_w;
    c->sh.cb2d_h = cb2d_h;
}

static inline void win_reset_cb_caches(FletchWinCtx *c) {
    c->sh.cb2d_valid = 0u;
    c->sh.c3d_params_valid = 0u;
}

static int win_update_cb(FletchWinCtx *c, ID3D11Buffer *cb, const void *src, size_t full_bytes) {
    if (cb == NULL || src == NULL || full_bytes == 0u) return 0;
    D3D11_MAPPED_SUBRESOURCE mr;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)cb, 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mr)) || mr.pData == NULL) {
        return 0;
    }
    memcpy(mr.pData, src, full_bytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)cb, 0u);
    return 1;
}

static inline void win_sh_set_rt(FletchWinCtx *c, UINT count, ID3D11RenderTargetView *rtv, ID3D11DepthStencilView *dsv) {
    if (!c->sh.rt_valid || c->sh.rt_count != (uint8_t)count || c->sh.rtv != rtv || c->sh.dsv != dsv) {
        if (count == 0u) {
            ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, dsv);
        } else {
            ID3D11DeviceContext_OMSetRenderTargets(c->ic, 1u, &rtv, dsv);
        }
        c->sh.rt_valid = 1u;
        c->sh.rt_count = (uint8_t)count;
        c->sh.rtv = rtv;
        c->sh.dsv = dsv;
    }
}

static inline void win_sh_set_vp(FletchWinCtx *c, D3D11_VIEWPORT vp) {
    if (!c->sh.vp_valid || c->sh.vp.TopLeftX != vp.TopLeftX || c->sh.vp.TopLeftY != vp.TopLeftY ||
        c->sh.vp.Width != vp.Width || c->sh.vp.Height != vp.Height ||
        c->sh.vp.MinDepth != vp.MinDepth || c->sh.vp.MaxDepth != vp.MaxDepth) {
        ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
        c->sh.vp = vp;
        c->sh.vp_valid = 1u;
    }
}

static inline void win_sh_set_sc(FletchWinCtx *c, D3D11_RECT sc) {
    if (!c->sh.sc_valid || c->sh.sc.left != sc.left || c->sh.sc.top != sc.top ||
        c->sh.sc.right != sc.right || c->sh.sc.bottom != sc.bottom) {
        ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
        c->sh.sc = sc;
        c->sh.sc_valid = 1u;
    }
}

static inline void win_sh_set_rs(FletchWinCtx *c, ID3D11RasterizerState *rs) {
    if (!c->sh.rs_valid || c->sh.rs != rs) {
        ID3D11DeviceContext_RSSetState(c->ic, rs);
        c->sh.rs = rs;
        c->sh.rs_valid = 1u;
    }
}

static inline void win_sh_set_blend(FletchWinCtx *c, ID3D11BlendState *bs) {
    if (!c->sh.blend_valid || c->sh.blend != bs) {
        float bf[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        ID3D11DeviceContext_OMSetBlendState(c->ic, bs, bf, 0xFFFFFFFFu);
        c->sh.blend = bs;
        c->sh.blend_valid = 1u;
    }
}

static inline void win_sh_set_dss(FletchWinCtx *c, ID3D11DepthStencilState *dss, UINT stref) {
    if (!c->sh.dss_valid || c->sh.dss != dss || !c->sh.stref_valid || c->sh.stref != stref) {
        ID3D11DeviceContext_OMSetDepthStencilState(c->ic, dss, stref);
        c->sh.dss = dss;
        c->sh.dss_valid = 1u;
        c->sh.stref = stref;
        c->sh.stref_valid = 1u;
    }
}

static inline void win_sh_set_topo(FletchWinCtx *c, D3D11_PRIMITIVE_TOPOLOGY topo) {
    if (!c->sh.topo_valid || c->sh.topo != topo) {
        ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, topo);
        c->sh.topo = topo;
        c->sh.topo_valid = 1u;
    }
}

static inline void win_sh_set_il(FletchWinCtx *c, ID3D11InputLayout *il) {
    if (!c->sh.il_valid || c->sh.il != il) {
        ID3D11DeviceContext_IASetInputLayout(c->ic, il);
        c->sh.il = il;
        c->sh.il_valid = 1u;
    }
}

static inline void win_sh_set_vs(FletchWinCtx *c, ID3D11VertexShader *vs) {
    if (!c->sh.vs_valid || c->sh.vs != vs) {
        ID3D11DeviceContext_VSSetShader(c->ic, vs, NULL, 0u);
        c->sh.vs = vs;
        c->sh.vs_valid = 1u;
    }
}

static inline void win_sh_set_ps(FletchWinCtx *c, ID3D11PixelShader *ps) {
    if (!c->sh.ps_valid || c->sh.ps != ps) {
        ID3D11DeviceContext_PSSetShader(c->ic, ps, NULL, 0u);
        c->sh.ps = ps;
        c->sh.ps_valid = 1u;
    }
}

static inline void win_sh_set_vb(FletchWinCtx *c, UINT start, UINT count, ID3D11Buffer *const *vbs, const UINT *strides, const UINT *offs) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 3u || !c->sh.vb_valid[slot] || c->sh.vb[slot] != vbs[i] ||
            c->sh.vb_stride[slot] != strides[i] || c->sh.vb_off[slot] != offs[i]) {
            dirty = 1;
            break;
        }
    }
    if (dirty) {
        ID3D11DeviceContext_IASetVertexBuffers(c->ic, start, count, vbs, strides, offs);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 3u) {
                c->sh.vb_valid[slot] = 1u;
                c->sh.vb[slot] = vbs[i];
                c->sh.vb_stride[slot] = strides[i];
                c->sh.vb_off[slot] = offs[i];
            }
        }
    }
}

static inline void win_sh_set_ib(FletchWinCtx *c, ID3D11Buffer *ib, UINT off) {
    if (!c->sh.ib_valid || c->sh.ib != ib || c->sh.ib_off != off) {
        ID3D11DeviceContext_IASetIndexBuffer(c->ic, ib, DXGI_FORMAT_R32_UINT, off);
        c->sh.ib_valid = 1u;
        c->sh.ib = ib;
        c->sh.ib_off = off;
    }
}

static inline void win_sh_set_vs_cbs(FletchWinCtx *c, UINT start, UINT count, ID3D11Buffer *const *cbs) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 5u || !c->sh.vs_cb_valid[slot] || c->sh.vs_cbs[slot] != cbs[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_VSSetConstantBuffers(c->ic, start, count, cbs);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 5u) { c->sh.vs_cb_valid[slot] = 1u; c->sh.vs_cbs[slot] = cbs[i]; }
        }
    }
}

static inline void win_sh_set_ps_cbs(FletchWinCtx *c, UINT start, UINT count, ID3D11Buffer *const *cbs) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 4u || !c->sh.ps_cb_valid[slot] || c->sh.ps_cbs[slot] != cbs[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_PSSetConstantBuffers(c->ic, start, count, cbs);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 4u) { c->sh.ps_cb_valid[slot] = 1u; c->sh.ps_cbs[slot] = cbs[i]; }
        }
    }
}

static inline void win_sh_set_ps_srvs(FletchWinCtx *c, UINT start, UINT count, ID3D11ShaderResourceView *const *srvs) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 16u || !c->sh.ps_srv_valid[slot] || c->sh.ps_srvs[slot] != srvs[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_PSSetShaderResources(c->ic, start, count, srvs);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 16u) { c->sh.ps_srv_valid[slot] = 1u; c->sh.ps_srvs[slot] = srvs[i]; }
        }
    }
}

static inline void win_sh_set_ps_smps(FletchWinCtx *c, UINT start, UINT count, ID3D11SamplerState *const *smps) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 11u || !c->sh.ps_smp_valid[slot] || c->sh.ps_smps[slot] != smps[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_PSSetSamplers(c->ic, start, count, smps);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 11u) { c->sh.ps_smp_valid[slot] = 1u; c->sh.ps_smps[slot] = smps[i]; }
        }
    }
}

static inline void win_sh_set_vs_srvs(FletchWinCtx *c, UINT start, UINT count, ID3D11ShaderResourceView *const *srvs) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 11u || !c->sh.vs_srv_valid[slot] || c->sh.vs_srvs[slot] != srvs[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_VSSetShaderResources(c->ic, start, count, srvs);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 11u) { c->sh.vs_srv_valid[slot] = 1u; c->sh.vs_srvs[slot] = srvs[i]; }
        }
    }
}

static inline void win_sh_set_vs_smps(FletchWinCtx *c, UINT start, UINT count, ID3D11SamplerState *const *smps) {
    int dirty = 0;
    for (UINT i = 0u; i < count; i++) {
        UINT slot = start + i;
        if (slot >= 10u || !c->sh.vs_smp_valid[slot] || c->sh.vs_smps[slot] != smps[i]) { dirty = 1; break; }
    }
    if (dirty) {
        ID3D11DeviceContext_VSSetSamplers(c->ic, start, count, smps);
        for (UINT i = 0u; i < count; i++) {
            UINT slot = start + i;
            if (slot < 10u) { c->sh.vs_smp_valid[slot] = 1u; c->sh.vs_smps[slot] = smps[i]; }
        }
    }
}

static void win_unbind_ps_srvs(FletchWinCtx *c) {
    ID3D11ShaderResourceView *nulls[16] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 16u, nulls);
    for (UINT i = 0u; i < 16u; i++) { c->sh.ps_srv_valid[i] = 1u; c->sh.ps_srvs[i] = NULL; }
}

static void win_unbind_vs_srvs(FletchWinCtx *c) {
    ID3D11ShaderResourceView *nulls[9] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 9u, nulls);
    for (UINT i = 2u; i < 11u; i++) { c->sh.vs_srv_valid[i] = 1u; c->sh.vs_srvs[i] = NULL; }
}

static void win_reclaim_tex_slot(FletchWinCtx *c, uint32_t slot) {
    if (slot >= c->tex_len) return;
    c->tex[slot].alive = 0u;
    c->tex[slot].rt_owned = 0u;
    c->tex[slot].is_depth = 0u;
    c->tex[slot].is_compressed = 0u;
    c->tex[slot].can_gen_mips = 0u;
    c->tex[slot].mip_levels = 0u;
    if (c->tex_free_len == c->tex_free_cap) {
        size_t nc = c->tex_free_cap == 0u ? 16u : c->tex_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->tex_free = nf; c->tex_free_cap = nc; }
    }
    if (c->tex_free_len < c->tex_free_cap) c->tex_free[c->tex_free_len++] = slot;
}

static void win_reclaim_rt_slot(FletchWinCtx *c, uint32_t slot) {
    if (slot >= c->rt_len) return;
    if (c->rt[slot].msaa_depth_dirty) {
        c->rt[slot].msaa_depth_dirty = 0u;
        if (c->msaa_dirty_rt_count > 0u) c->msaa_dirty_rt_count--;
    }
    c->rt[slot].alive = 0u;
    if (c->rt_free_len == c->rt_free_cap) {
        size_t nc = c->rt_free_cap == 0u ? 8u : c->rt_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->rt_free = nf; c->rt_free_cap = nc; }
    }
    if (c->rt_free_len < c->rt_free_cap) c->rt_free[c->rt_free_len++] = slot;
}

uint64_t fletch_win_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)calloc(1u, sizeof(FletchWinCtx));
    if (c == NULL) return 0u;
    c->offscreen = 1;
    c->width = w;
    c->height = h;
    c->clear_rgba[3] = 255u;
    if (!win_init_d3d(c, NULL, w, h)) {
        fletch_win_destroy((uint64_t)(uintptr_t)c);
        return 0u;
    }
    return (uint64_t)(uintptr_t)c;
}

static float fletch_win_query_dpi_scale(HWND hwnd);

uint64_t fletch_win_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    fletch_win_init_dpi_awareness();
    FletchWinCtx *c = (FletchWinCtx *)calloc(1u, sizeof(FletchWinCtx));
    if (c == NULL) return 0u;
    c->width = w;
    c->height = h;
    c->current_cursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    c->clear_rgba[3] = 255u;

    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = fletch_wndproc;
    wc.hInstance = inst;
    wc.lpszClassName = L"FletchWinClass";
    wc.hCursor = c->current_cursor;
    (void)RegisterClassW(&wc);

    wchar_t wtitle[512];
    if (win_utf8_to_wide(title, wtitle, 512) <= 0) {
        static const wchar_t kDefaultTitle[] = L"fletch";
        memcpy(wtitle, kDefaultTitle, sizeof(kDefaultTitle));
    }

    UINT init_dpi = (UINT)(fletch_win_query_dpi_scale(NULL) * 96.0f + 0.5f);
    RECT r = { 0, 0, (LONG)w, (LONG)h };
    fletch_win_adjust_rect_dpi(&r, WS_OVERLAPPEDWINDOW, init_dpi);
    HWND hwnd = CreateWindowExW(
        0u, L"FletchWinClass", wtitle,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        NULL, NULL, inst, c
    );
    if (hwnd == NULL) { free(c); return 0u; }

    c->hwnd = hwnd;
    c->backing_scale = fletch_win_query_dpi_scale(hwnd);
    RECT cr;
    if (GetClientRect(hwnd, &cr) && cr.right > cr.left && cr.bottom > cr.top) {
        c->width = (uint32_t)(cr.right - cr.left);
        c->height = (uint32_t)(cr.bottom - cr.top);
    }
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)(uintptr_t)c);
    (void)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, (PVOID)hwnd, NULL);
    DragAcceptFiles(hwnd, TRUE);
    if (!win_init_d3d(c, hwnd, c->width, c->height)) {
        fletch_win_destroy((uint64_t)(uintptr_t)c);
        return 0u;
    }
    return (uint64_t)(uintptr_t)c;
}

static void win_release_d3d_all(FletchWinCtx *c, int keep_slot_arrays) {
    if (c == NULL) return;
    if (c->ic != NULL) ID3D11DeviceContext_ClearState(c->ic);
    if (c->rt != NULL) {
        for (size_t i = 0u; i < c->rt_len; i++) {
            if (c->rt[i].msaa_depth_srv != NULL) { ID3D11ShaderResourceView_Release(c->rt[i].msaa_depth_srv); c->rt[i].msaa_depth_srv = NULL; }
            if (c->rt[i].msaa_dsv != NULL) { ID3D11DepthStencilView_Release(c->rt[i].msaa_dsv); c->rt[i].msaa_dsv = NULL; }
            if (c->rt[i].msaa_depth_tex != NULL) { ID3D11Texture2D_Release(c->rt[i].msaa_depth_tex); c->rt[i].msaa_depth_tex = NULL; }
            if (c->rt[i].msaa_rtv != NULL) { ID3D11RenderTargetView_Release(c->rt[i].msaa_rtv); c->rt[i].msaa_rtv = NULL; }
            if (c->rt[i].msaa_color_tex != NULL) { ID3D11Texture2D_Release(c->rt[i].msaa_color_tex); c->rt[i].msaa_color_tex = NULL; }
            if (c->rt[i].dsv != NULL) { ID3D11DepthStencilView_Release(c->rt[i].dsv); c->rt[i].dsv = NULL; }
            if (c->rt[i].depth_tex_gen == 0u && c->rt[i].depth_tex != NULL) { ID3D11Texture2D_Release(c->rt[i].depth_tex); }
            c->rt[i].depth_tex = NULL;
            if (c->rt[i].rtv != NULL) { ID3D11RenderTargetView_Release(c->rt[i].rtv); c->rt[i].rtv = NULL; }
            if (keep_slot_arrays) {
                c->rt[i].alive = 0u;
                c->rt[i].msaa_depth_dirty = 0u;
                c->rt[i].gen = (c->rt[i].gen == 0xFFFFFFFFu) ? 1u : c->rt[i].gen + 1u;
            }
        }
        c->msaa_dirty_rt_count = 0u;
        if (keep_slot_arrays) {
            if (c->rt_len > c->rt_free_cap) {
                uint32_t *nf = (uint32_t *)realloc(c->rt_free, c->rt_len * sizeof(uint32_t));
                if (nf != NULL) { c->rt_free = nf; c->rt_free_cap = c->rt_len; }
            }
            c->rt_free_len = 0u;
            for (size_t i = 0u; i < c->rt_len && i < c->rt_free_cap; i++) c->rt_free[c->rt_free_len++] = (uint32_t)i;
        } else {
            free(c->rt); c->rt = NULL; c->rt_len = 0u; c->rt_cap = 0u;
        }
    }
    if (!keep_slot_arrays) { free(c->rt_free); c->rt_free = NULL; c->rt_free_len = 0u; c->rt_free_cap = 0u; }
    if (c->tex != NULL) {
        for (size_t i = 0u; i < c->tex_len; i++) {
            if (c->tex[i].srv != NULL) { ID3D11ShaderResourceView_Release(c->tex[i].srv); c->tex[i].srv = NULL; }
            if (c->tex[i].tex != NULL) { ID3D11Texture2D_Release(c->tex[i].tex); c->tex[i].tex = NULL; }
            if (keep_slot_arrays) {
                c->tex[i].alive = 0u; c->tex[i].rt_owned = 0u; c->tex[i].is_depth = 0u; c->tex[i].mip_levels = 0u;
                c->tex[i].is_compressed = 0u; c->tex[i].can_gen_mips = 0u;
                c->tex[i].gen = (c->tex[i].gen == 0xFFFFFFFFu) ? 1u : c->tex[i].gen + 1u;
            }
        }
        if (keep_slot_arrays) {
            if (c->tex_len > c->tex_free_cap) {
                uint32_t *nf = (uint32_t *)realloc(c->tex_free, c->tex_len * sizeof(uint32_t));
                if (nf != NULL) { c->tex_free = nf; c->tex_free_cap = c->tex_len; }
            }
            c->tex_free_len = 0u;
            for (size_t i = 0u; i < c->tex_len && i < c->tex_free_cap; i++) c->tex_free[c->tex_free_len++] = (uint32_t)i;
        } else {
            free(c->tex); c->tex = NULL; c->tex_len = 0u; c->tex_cap = 0u;
        }
    }
    if (!keep_slot_arrays) { free(c->tex_free); c->tex_free = NULL; c->tex_free_len = 0u; c->tex_free_cap = 0u; }
    if (c->meshes != NULL) {
        for (size_t i = 0u; i < c->mesh_len; i++) {
            if (c->meshes[i].sb != NULL) { ID3D11Buffer_Release(c->meshes[i].sb); c->meshes[i].sb = NULL; }
            if (c->meshes[i].tb != NULL) { ID3D11Buffer_Release(c->meshes[i].tb); c->meshes[i].tb = NULL; }
            if (c->meshes[i].ib != NULL) { ID3D11Buffer_Release(c->meshes[i].ib); c->meshes[i].ib = NULL; }
            if (c->meshes[i].vb != NULL) { ID3D11Buffer_Release(c->meshes[i].vb); c->meshes[i].vb = NULL; }
            if (keep_slot_arrays) {
                c->meshes[i].alive = 0u;
                c->meshes[i].gen = (c->meshes[i].gen == 0xFFFFFFFFu) ? 1u : c->meshes[i].gen + 1u;
            }
        }
        if (keep_slot_arrays) {
            if (c->mesh_len > c->mesh_free_cap) {
                uint32_t *nf = (uint32_t *)realloc(c->mesh_free, c->mesh_len * sizeof(uint32_t));
                if (nf != NULL) { c->mesh_free = nf; c->mesh_free_cap = c->mesh_len; }
            }
            c->mesh_free_len = 0u;
            for (size_t i = 0u; i < c->mesh_len && i < c->mesh_free_cap; i++) c->mesh_free[c->mesh_free_len++] = (uint32_t)i;
        } else {
            free(c->meshes); c->meshes = NULL; c->mesh_len = 0u; c->mesh_cap = 0u;
        }
    }
    if (!keep_slot_arrays) { free(c->mesh_free); c->mesh_free = NULL; c->mesh_free_len = 0u; c->mesh_free_cap = 0u; }
    if (c->shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->shadow_srv); c->shadow_srv = NULL; }
    if (c->shadow_dsv != NULL) { ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL; }
    if (c->shadow_tex != NULL) { ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL; }
    if (c->dummy_shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->dummy_shadow_srv); c->dummy_shadow_srv = NULL; }
    if (c->dummy_shadow_tex != NULL) { ID3D11Texture2D_Release(c->dummy_shadow_tex); c->dummy_shadow_tex = NULL; }
    if (c->white_srv != NULL) { ID3D11ShaderResourceView_Release(c->white_srv); c->white_srv = NULL; }
    if (c->white_tex != NULL) { ID3D11Texture2D_Release(c->white_tex); c->white_tex = NULL; }
    if (c->screen_grab_srv != NULL) { ID3D11ShaderResourceView_Release(c->screen_grab_srv); c->screen_grab_srv = NULL; }
    if (c->screen_grab_tex != NULL) { ID3D11Texture2D_Release(c->screen_grab_tex); c->screen_grab_tex = NULL; }
    if (c->shadow_sampler != NULL) { ID3D11SamplerState_Release(c->shadow_sampler); c->shadow_sampler = NULL; }
    if (c->env_sampler != NULL) { ID3D11SamplerState_Release(c->env_sampler); c->env_sampler = NULL; }
    for (int i = 0; i < 30; i++) {
        if (c->samplers[i] != NULL) { ID3D11SamplerState_Release(c->samplers[i]); c->samplers[i] = NULL; }
    }
    for (int i = 0; i < 8; i++) {
        if (c->blend[i] != NULL) { ID3D11BlendState_Release(c->blend[i]); c->blend[i] = NULL; }
    }
    if (c->ds_depth_res != NULL) { ID3D11DepthStencilState_Release(c->ds_depth_res); c->ds_depth_res = NULL; }
    if (c->ds_sky != NULL) { ID3D11DepthStencilState_Release(c->ds_sky); c->ds_sky = NULL; }
    if (c->ds3d != NULL) { ID3D11DepthStencilState_Release(c->ds3d); c->ds3d = NULL; }
    for (int dt = 0; dt < 3; dt++) {
        for (int dw = 0; dw < 2; dw++) {
            if (c->ds3d_states[dt][dw] != NULL) { ID3D11DepthStencilState_Release(c->ds3d_states[dt][dw]); c->ds3d_states[dt][dw] = NULL; }
        }
    }
    for (int sm = 0; sm < 5; sm++) {
        if (c->ds2d_stencil[sm] != NULL) { ID3D11DepthStencilState_Release(c->ds2d_stencil[sm]); c->ds2d_stencil[sm] = NULL; }
    }
    if (c->ds2d != NULL) { ID3D11DepthStencilState_Release(c->ds2d); c->ds2d = NULL; }
    for (int cm = 0; cm < 3; cm++) {
        if (c->rs3d[cm] != NULL) { ID3D11RasterizerState_Release(c->rs3d[cm]); c->rs3d[cm] = NULL; }
    }
    if (c->rs != NULL) { ID3D11RasterizerState_Release(c->rs); c->rs = NULL; }
    if (c->shaders != NULL) {
        for (size_t i = 0u; i < c->sh_len; i++) {
            if (c->shaders[i].ps != NULL) { ID3D11PixelShader_Release(c->shaders[i].ps); c->shaders[i].ps = NULL; }
            if (c->shaders[i].vs_quad != NULL) { ID3D11VertexShader_Release(c->shaders[i].vs_quad); c->shaders[i].vs_quad = NULL; }
            if (c->shaders[i].vs != NULL) { ID3D11VertexShader_Release(c->shaders[i].vs); c->shaders[i].vs = NULL; }
            if (keep_slot_arrays) {
                c->shaders[i].alive = 0u;
                c->shaders[i].gen = (c->shaders[i].gen == 0xFFFFFFFFu) ? 1u : c->shaders[i].gen + 1u;
            }
        }
        if (keep_slot_arrays) {
            if (c->sh_len > c->sh_free_cap) {
                uint32_t *nf = (uint32_t *)realloc(c->sh_free, c->sh_len * sizeof(uint32_t));
                if (nf != NULL) { c->sh_free = nf; c->sh_free_cap = c->sh_len; }
            }
            c->sh_free_len = 0u;
            for (size_t i = 0u; i < c->sh_len && i < c->sh_free_cap; i++) c->sh_free[c->sh_free_len++] = (uint32_t)i;
        } else {
            free(c->shaders); c->shaders = NULL; c->sh_len = 0u; c->sh_cap = 0u;
        }
    }
    if (!keep_slot_arrays) { free(c->sh_free); c->sh_free = NULL; c->sh_free_len = 0u; c->sh_free_cap = 0u; }
    if (c->vb_sh_quad != NULL) { ID3D11Buffer_Release(c->vb_sh_quad); c->vb_sh_quad = NULL; }
    if (c->il_sh_quad != NULL) { ID3D11InputLayout_Release(c->il_sh_quad); c->il_sh_quad = NULL; }
    if (c->cb_sh_params != NULL) { ID3D11Buffer_Release(c->cb_sh_params); c->cb_sh_params = NULL; }
    if (c->cb_sh_frame != NULL) { ID3D11Buffer_Release(c->cb_sh_frame); c->cb_sh_frame = NULL; }
    if (c->cb_sky != NULL) { ID3D11Buffer_Release(c->cb_sky); c->cb_sky = NULL; }
    if (c->shaders_3d != NULL) {
        for (size_t i = 0u; i < c->sh3d_len; i++) {
            if (c->shaders_3d[i].il_skin_tang != NULL) { ID3D11InputLayout_Release(c->shaders_3d[i].il_skin_tang); c->shaders_3d[i].il_skin_tang = NULL; }
            if (c->shaders_3d[i].il_tang != NULL) { ID3D11InputLayout_Release(c->shaders_3d[i].il_tang); c->shaders_3d[i].il_tang = NULL; }
            if (c->shaders_3d[i].ps != NULL) { ID3D11PixelShader_Release(c->shaders_3d[i].ps); c->shaders_3d[i].ps = NULL; }
            if (c->shaders_3d[i].vs_shadow_skin_inst != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs_shadow_skin_inst); c->shaders_3d[i].vs_shadow_skin_inst = NULL; }
            if (c->shaders_3d[i].vs_shadow_inst != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs_shadow_inst); c->shaders_3d[i].vs_shadow_inst = NULL; }
            if (c->shaders_3d[i].vs_shadow != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs_shadow); c->shaders_3d[i].vs_shadow = NULL; }
            if (c->shaders_3d[i].vs_skin_inst != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs_skin_inst); c->shaders_3d[i].vs_skin_inst = NULL; }
            if (c->shaders_3d[i].vs_inst != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs_inst); c->shaders_3d[i].vs_inst = NULL; }
            if (c->shaders_3d[i].vs != NULL) { ID3D11VertexShader_Release(c->shaders_3d[i].vs); c->shaders_3d[i].vs = NULL; }
            if (keep_slot_arrays) {
                c->shaders_3d[i].alive = 0u;
                c->shaders_3d[i].gen = (c->shaders_3d[i].gen == 0xFFFFFFFFu) ? 1u : c->shaders_3d[i].gen + 1u;
            }
        }
        if (keep_slot_arrays) {
            if (c->sh3d_len > c->sh3d_free_cap) {
                uint32_t *nf = (uint32_t *)realloc(c->sh3d_free, c->sh3d_len * sizeof(uint32_t));
                if (nf != NULL) { c->sh3d_free = nf; c->sh3d_free_cap = c->sh3d_len; }
            }
            c->sh3d_free_len = 0u;
            for (size_t i = 0u; i < c->sh3d_len && i < c->sh3d_free_cap; i++) c->sh3d_free[c->sh3d_free_len++] = (uint32_t)i;
        } else {
            free(c->shaders_3d); c->shaders_3d = NULL; c->sh3d_len = 0u; c->sh3d_cap = 0u;
        }
    }
    if (!keep_slot_arrays) { free(c->sh3d_free); c->sh3d_free = NULL; c->sh3d_free_len = 0u; c->sh3d_free_cap = 0u; }
    if (c->cb_c3d_params != NULL) { ID3D11Buffer_Release(c->cb_c3d_params); c->cb_c3d_params = NULL; }
    if (c->cb_c3d_scene != NULL) { ID3D11Buffer_Release(c->cb_c3d_scene); c->cb_c3d_scene = NULL; }
    if (c->cb_bones != NULL) { ID3D11Buffer_Release(c->cb_bones); c->cb_bones = NULL; }
    if (c->cb_ext3d != NULL) { ID3D11Buffer_Release(c->cb_ext3d); c->cb_ext3d = NULL; }
    if (c->cb_env != NULL) { ID3D11Buffer_Release(c->cb_env); c->cb_env = NULL; }
    if (c->cb3d != NULL) { ID3D11Buffer_Release(c->cb3d); c->cb3d = NULL; }
    if (c->cb2d != NULL) { ID3D11Buffer_Release(c->cb2d); c->cb2d = NULL; }
    if (c->ps_depth_res != NULL) { ID3D11PixelShader_Release(c->ps_depth_res); c->ps_depth_res = NULL; }
    if (c->ps_sky != NULL) { ID3D11PixelShader_Release(c->ps_sky); c->ps_sky = NULL; }
    if (c->ps3d_opaque != NULL) { ID3D11PixelShader_Release(c->ps3d_opaque); c->ps3d_opaque = NULL; }
    c->ps3d_opaque_tried = 0;
    win_reset_state_shadow(c);
    win_reset_cb_caches(c);
    if (c->ps3d != NULL) { ID3D11PixelShader_Release(c->ps3d); c->ps3d = NULL; }
    if (c->ps != NULL) { ID3D11PixelShader_Release(c->ps); c->ps = NULL; }
    if (c->il3d_skin != NULL) { ID3D11InputLayout_Release(c->il3d_skin); c->il3d_skin = NULL; }
    if (c->il3d != NULL) { ID3D11InputLayout_Release(c->il3d); c->il3d = NULL; }
    if (c->vs_sky != NULL) { ID3D11VertexShader_Release(c->vs_sky); c->vs_sky = NULL; }
    if (c->vs_shadow_skin_inst != NULL) { ID3D11VertexShader_Release(c->vs_shadow_skin_inst); c->vs_shadow_skin_inst = NULL; }
    if (c->vs_shadow_inst != NULL) { ID3D11VertexShader_Release(c->vs_shadow_inst); c->vs_shadow_inst = NULL; }
    if (c->vs_shadow != NULL) { ID3D11VertexShader_Release(c->vs_shadow); c->vs_shadow = NULL; }
    if (c->vs3d_skin_inst != NULL) { ID3D11VertexShader_Release(c->vs3d_skin_inst); c->vs3d_skin_inst = NULL; }
    if (c->vs3d_inst != NULL) { ID3D11VertexShader_Release(c->vs3d_inst); c->vs3d_inst = NULL; }
    if (c->vs3d != NULL) { ID3D11VertexShader_Release(c->vs3d); c->vs3d = NULL; }
    if (c->il2d != NULL) { ID3D11InputLayout_Release(c->il2d); c->il2d = NULL; }
    if (c->vs2d != NULL) { ID3D11VertexShader_Release(c->vs2d); c->vs2d = NULL; }
    if (c->dyn_inst_srv != NULL) { ID3D11ShaderResourceView_Release(c->dyn_inst_srv); c->dyn_inst_srv = NULL; }
    if (c->dyn_inst != NULL) { ID3D11Buffer_Release(c->dyn_inst); c->dyn_inst = NULL; }
    if (c->dyn_ib != NULL) { ID3D11Buffer_Release(c->dyn_ib); c->dyn_ib = NULL; }
    if (c->dyn_vb != NULL) { ID3D11Buffer_Release(c->dyn_vb); c->dyn_vb = NULL; }
    if (c->ring_vb2d != NULL) { ID3D11Buffer_Release(c->ring_vb2d); c->ring_vb2d = NULL; }
    if (c->ring_ib2d != NULL) { ID3D11Buffer_Release(c->ring_ib2d); c->ring_ib2d = NULL; }
    if (c->dyn_tb != NULL) { ID3D11Buffer_Release(c->dyn_tb); c->dyn_tb = NULL; }
    if (c->fb_tb != NULL) { ID3D11Buffer_Release(c->fb_tb); c->fb_tb = NULL; }
    if (c->staging_tex != NULL) { ID3D11Texture2D_Release(c->staging_tex); c->staging_tex = NULL; }
    win_release_targets(c);
    if (c->swap != NULL) { IDXGISwapChain_Release(c->swap); c->swap = NULL; }
    if (c->ic != NULL) { ID3D11DeviceContext_Release(c->ic); c->ic = NULL; }
    if (c->dev != NULL) { ID3D11Device_Release(c->dev); c->dev = NULL; }
    c->msaa_dirty_rt_count = 0u;
    c->rt_depth = 0;
    c->blend_mode = 0u;
    c->stencil_mode = 0u;
    c->stencil_ref = 0u;
    c->depth_test_3d = 0u;
    c->depth_write_3d = 1u;
    c->cull_mode_3d = 0u;
    c->blend_mode_3d = 0u;
    c->scissor_enabled = 0;
    c->cam2d_active = 0;
    c->pending_skin_count = 0u;
    c->pending_tang_count = 0u;
    c->msaa4_supported = 0;
    c->msaa4_hdr_supported = 0;
    c->msaa4_quality = 0u;
    c->env_map_slot = 0u;
    c->env_map_gen = 0u;
    c->pbr_normal_slot = 0u;
    c->pbr_normal_gen = 0u;
    c->pbr_mr_slot = 0u;
    c->pbr_mr_gen = 0u;
    c->pbr_em_slot = 0u;
    c->pbr_em_gen = 0u;
    c->c3d_active = 0;
    c->c3d_slot = 0u;
    c->c3d_gen = 0u;
    c->c3d_depth_slot = 0u;
    c->c3d_depth_gen = 0u;
    memset(c->c3d_aux_slot, 0, sizeof(c->c3d_aux_slot));
    memset(c->c3d_aux_gen, 0, sizeof(c->c3d_aux_gen));
    memset(c->c2d_aux_slot, 0, sizeof(c->c2d_aux_slot));
    memset(c->c2d_aux_gen, 0, sizeof(c->c2d_aux_gen));
    c->shadow_active = 0;
    c->shadow_csm = 0;
    c->shadow_cascade = 0u;
    c->shadow_size = 0u;
    c->env3d.shadow_params[0] = 0.0f;
    c->ext3d.csm_params[0] = 0.0f;
    c->env_dirty = 1;
    c->ext_dirty = 1;
    c->occluded = 0;
    c->staged_2d_vlen = 0u;
    c->staged_2d_ilen = 0u;
    c->staged_2d_clen = 0u;
    c->d3d_ready = 0;
    c->is_warp = 0;
}

int32_t fletch_win_try_recover_device(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->width == 0u || c->height == 0u) return 0;
    win_release_d3d_all(c, 1);
    if (!win_init_d3d(c, c->hwnd, c->width, c->height)) {
        win_release_d3d_all(c, 1);
        return 0;
    }
    return c->d3d_ready ? 1 : 0;
}

void fletch_win_destroy(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    win_release_d3d_all(c, 0);
    if (c->hwnd != NULL) {
        if (c->cursor_locked) { ClipCursor(NULL); }
        c->cursor_locked = 0;
        c->cursor_user_hidden = 0;
        if (c->cursor_hidden) { ShowCursor(TRUE); c->cursor_hidden = 0; }
        (void)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, (PVOID)c->hwnd);
        (void)SetWindowLongPtrW(c->hwnd, GWLP_USERDATA, 0);
        if (c->raw_input_registered) {
            c->raw_input_registered = 0;
            c->raw_abs_valid = 0;
            AcquireSRWLockExclusive(&g_win_raw_mouse_lock);
            win_raw_mouse_unregister_locked(c->hwnd);
            ReleaseSRWLockExclusive(&g_win_raw_mouse_lock);
        }
        DestroyWindow(c->hwnd);
        c->hwnd = NULL;
    }
    free(c->staged_2d_verts); c->staged_2d_verts = NULL; c->staged_2d_vlen = 0u; c->staged_2d_vcap = 0u;
    free(c->staged_2d_indices); c->staged_2d_indices = NULL; c->staged_2d_ilen = 0u; c->staged_2d_icap = 0u;
    free(c->staged_2d_cmds); c->staged_2d_cmds = NULL; c->staged_2d_clen = 0u; c->staged_2d_ccap = 0u;
    free(c->pending_tangs);
    c->pending_tangs = NULL;
    c->pending_tang_count = 0u;
    c->pending_tang_cap = 0u;
    for (DWORD ri = 0u; ri < 4u; ri++) {
        if (c->rumble_active[ri]) {
            XINPUT_VIBRATION zv = { 0u, 0u };
            (void)XInputSetState(ri, &zv);
            c->rumble_active[ri] = 0u;
            c->rumble_end_ms[ri] = 0u;
        }
    }
    if (c->cursor_grab != NULL) { DestroyCursor(c->cursor_grab); c->cursor_grab = NULL; }
    if (c->cursor_grabbing != NULL) { DestroyCursor(c->cursor_grabbing); c->cursor_grabbing = NULL; }
    free(c);
}

uint32_t fletch_win_width(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->width : 0u; }
uint32_t fletch_win_height(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->height : 0u; }
int32_t fletch_win_d3d_is_active(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->d3d_ready : 0; }
int32_t fletch_win_d3d_is_warp(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->is_warp : 0; }

uint64_t fletch_win_now_ns(void) {
    LARGE_INTEGER freq, ctr;
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) return 0u;
    if (!QueryPerformanceCounter(&ctr)) return 0u;
    uint64_t q = (uint64_t)ctr.QuadPart;
    uint64_t f = (uint64_t)freq.QuadPart;
    uint64_t sec = q / f;
    uint64_t rem = q % f;
    return sec * 1000000000ull + (rem * 1000000000ull) / f;
}

uint32_t fletch_win_poll_events(uint64_t handle, FletchWinEvent *out_events, size_t cap) {
    if (handle == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL) {
        MSG msg;
        while (PeekMessageW(&msg, c->hwnd, 0u, 0u, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        while (PeekMessageW(&msg, (HWND)-1, WM_QUIT, WM_QUIT, PM_REMOVE)) {
            win_push_event(c, FLETCH_WIN_EV_CLOSE, 0u, 0.0f, 0.0f);
        }
    }
    uint64_t now_ms = GetTickCount64();
    for (DWORD ri = 0u; ri < 4u; ri++) {
        if (c->rumble_active[ri] && now_ms >= c->rumble_end_ms[ri]) {
            XINPUT_VIBRATION zv = { 0u, 0u };
            (void)XInputSetState(ri, &zv);
            c->rumble_active[ri] = 0u;
            c->rumble_end_ms[ri] = 0u;
        }
    }
    if (out_events == NULL || cap == 0u) return 0u;
    uint32_t n = 0u;
    while (c->ev_count > 0u && (size_t)n < cap) {
        out_events[n] = c->events[c->ev_head];
        c->ev_head = (c->ev_head + 1u) % FLETCH_WIN_EV_CAP;
        c->ev_count -= 1u;
        n += 1u;
    }
    return n;
}

int32_t fletch_win_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    if (handle == 0u || pad >= 4u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
    float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
    float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
    XINPUT_VIBRATION vib;
    if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
        vib.wLeftMotorSpeed = 0u;
        vib.wRightMotorSpeed = 0u;
        DWORD rc = XInputSetState((DWORD)pad, &vib);
        c->rumble_active[pad] = 0u;
        c->rumble_end_ms[pad] = 0u;
        return rc == ERROR_SUCCESS ? 1 : 0;
    }
    vib.wLeftMotorSpeed = (WORD)(lm * 65535.0f + 0.5f);
    vib.wRightMotorSpeed = (WORD)(rm * 65535.0f + 0.5f);
    if (XInputSetState((DWORD)pad, &vib) != ERROR_SUCCESS) {
        return 0;
    }
    c->rumble_active[pad] = 1u;
    c->rumble_end_ms[pad] = GetTickCount64() + (uint64_t)((double)dur * 1000.0);
    return 1;
}

static float win_clamp_axis(float v) {
    if (v < -1.0f) return -1.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

uint32_t fletch_win_poll_gamepads(FletchWinGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) return 0u;
    size_t max_p = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_p * sizeof(FletchWinGamepad));
    static uint64_t s_xinput_next_probe_ms[4] = { 0u, 0u, 0u, 0u };
    uint64_t now_ms = GetTickCount64();
    uint32_t count = 0u;
    for (DWORD i = 0u; i < (DWORD)max_p; i++) {
        AcquireSRWLockExclusive(&g_win_xinput_lock);
        uint64_t next_probe = s_xinput_next_probe_ms[i];
        ReleaseSRWLockExclusive(&g_win_xinput_lock);
        if (next_probe != 0u && now_ms < next_probe) continue;
        XINPUT_STATE st;
        memset(&st, 0, sizeof(st));
        if (XInputGetState(i, &st) == ERROR_SUCCESS) {
            AcquireSRWLockExclusive(&g_win_xinput_lock);
            s_xinput_next_probe_ms[i] = 0u;
            ReleaseSRWLockExclusive(&g_win_xinput_lock);
            FletchWinGamepad *dst = &out_pads[i];
            dst->connected = 1u;
            memcpy(dst->name, "XInput", 6u);
            WORD b = st.Gamepad.wButtons;
            dst->buttons[0] = (b & XINPUT_GAMEPAD_A) ? 1u : 0u;
            dst->buttons[1] = (b & XINPUT_GAMEPAD_B) ? 1u : 0u;
            dst->buttons[2] = (b & XINPUT_GAMEPAD_X) ? 1u : 0u;
            dst->buttons[3] = (b & XINPUT_GAMEPAD_Y) ? 1u : 0u;
            dst->buttons[4] = (b & XINPUT_GAMEPAD_LEFT_SHOULDER) ? 1u : 0u;
            dst->buttons[5] = (b & XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 1u : 0u;
            dst->buttons[6] = (b & XINPUT_GAMEPAD_BACK) ? 1u : 0u;
            dst->buttons[7] = (b & XINPUT_GAMEPAD_START) ? 1u : 0u;
            dst->buttons[8] = 0u;
            dst->buttons[9] = (b & XINPUT_GAMEPAD_LEFT_THUMB) ? 1u : 0u;
            dst->buttons[10] = (b & XINPUT_GAMEPAD_RIGHT_THUMB) ? 1u : 0u;
            dst->buttons[11] = (b & XINPUT_GAMEPAD_DPAD_UP) ? 1u : 0u;
            dst->buttons[12] = (b & XINPUT_GAMEPAD_DPAD_RIGHT) ? 1u : 0u;
            dst->buttons[13] = (b & XINPUT_GAMEPAD_DPAD_DOWN) ? 1u : 0u;
            dst->buttons[14] = (b & XINPUT_GAMEPAD_DPAD_LEFT) ? 1u : 0u;
            dst->axes[0] = win_clamp_axis((float)st.Gamepad.sThumbLX / 32767.0f);
            dst->axes[1] = win_clamp_axis(-(float)st.Gamepad.sThumbLY / 32767.0f);
            dst->axes[2] = win_clamp_axis((float)st.Gamepad.sThumbRX / 32767.0f);
            dst->axes[3] = win_clamp_axis(-(float)st.Gamepad.sThumbRY / 32767.0f);
            dst->axes[4] = (float)st.Gamepad.bLeftTrigger / 255.0f;
            dst->axes[5] = (float)st.Gamepad.bRightTrigger / 255.0f;
            count += 1u;
        } else {
            AcquireSRWLockExclusive(&g_win_xinput_lock);
            s_xinput_next_probe_ms[i] = now_ms + 500u;
            ReleaseSRWLockExclusive(&g_win_xinput_lock);
        }
    }
    return count;
}

static uint8_t win_aniso_bucket(uint32_t max_aniso) {
    if (max_aniso >= 16u) return 4u;
    if (max_aniso >= 8u) return 3u;
    if (max_aniso >= 4u) return 2u;
    if (max_aniso >= 2u) return 1u;
    return 0u;
}

static ID3D11SamplerState *win_tex_sampler(FletchWinCtx *c, const FletchWinTexSlot *ts) {
    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
    return c->samplers[fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai];
}

static uint64_t win_tex_create_impl(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len, int32_t is_srgb) {
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w) return 0u;
    size_t need = (size_t)w * (size_t)h * 4u;
    if ((uint64_t)w > UINT32_MAX / 4u || (uint64_t)need > UINT32_MAX) return 0u;
    if (!c->d3d_ready || len < need) return 0u;
    uint32_t slot = win_alloc_tex_slot(c);
    if (slot == UINT32_MAX) return 0u;
    FletchWinTexSlot *s = &c->tex[slot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1u;
    td.ArraySize = 1u;
    td.Format = is_srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init_d;
    init_d.pSysMem = rgba;
    init_d.SysMemPitch = w * 4u;
    init_d.SysMemSlicePitch = (UINT)need;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, &init_d, &s->tex))) {
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)s->tex, NULL, &s->srv))) {
        ID3D11Texture2D_Release(s->tex); s->tex = NULL;
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    s->width = w; s->height = h; s->filter = 0u; s->wrap = 0u; s->aniso = 0u; s->is_srgb = is_srgb ? 1u : 0u; s->mip_levels = 1u; s->is_compressed = 0u; s->can_gen_mips = 0u; s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
}

uint64_t fletch_win_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return win_tex_create_impl(handle, w, h, rgba, len, 0);
}

uint64_t fletch_win_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return win_tex_create_impl(handle, w, h, rgba, len, 1);
}

static DXGI_FORMAT win_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case 1u: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        case 2u: return DXGI_FORMAT_BC3_UNORM;
        case 3u: return DXGI_FORMAT_BC3_UNORM_SRGB;
        case 4u: return DXGI_FORMAT_BC7_UNORM;
        case 5u: return DXGI_FORMAT_BC7_UNORM_SRGB;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}

int32_t fletch_win_supports_compressed_texture(uint64_t handle, uint32_t fmt) {
    if (handle == 0u || fmt > 5u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->dev == NULL) return 0;
    DXGI_FORMAT df = win_compressed_fmt(fmt);
    if (df == DXGI_FORMAT_UNKNOWN) return 0;
    UINT sup = 0u;
    if (FAILED(ID3D11Device_CheckFormatSupport(c->dev, df, &sup))) return 0;
    return ((sup & D3D11_FORMAT_SUPPORT_TEXTURE2D) && (sup & D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) ? 1 : 0;
}

uint64_t fletch_win_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len) {
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 5u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    if (!fletch_win_supports_compressed_texture(handle, fmt)) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    uint32_t is_blk = (fmt >= 2u && fmt <= 5u) ? 1u : 0u;
    if (is_blk && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    DXGI_FORMAT df = win_compressed_fmt(fmt);
    if (df == DXGI_FORMAT_UNKNOWN) return 0u;
    D3D11_SUBRESOURCE_DATA init_d[16];
    memset(init_d, 0, sizeof(init_d));
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t bx = (size_t)((mw + 3u) / 4u);
        size_t by = (size_t)((mh + 3u) / 4u);
        size_t pitch = is_blk ? bx * 16u : (size_t)mw * 4u;
        size_t need = is_blk ? bx * by * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
        if ((uint64_t)pitch > UINT32_MAX || (uint64_t)need > UINT32_MAX) return 0u;
        init_d[lv].pSysMem = mip_bytes + (size_t)off;
        init_d[lv].SysMemPitch = (UINT)pitch;
        init_d[lv].SysMemSlicePitch = (UINT)need;
    }
    uint32_t slot = win_alloc_tex_slot(c);
    if (slot == UINT32_MAX) return 0u;
    FletchWinTexSlot *s = &c->tex[slot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w;
    td.Height = h;
    td.MipLevels = mip_count;
    td.ArraySize = 1u;
    td.Format = df;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, init_d, &s->tex))) {
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)s->tex, NULL, &s->srv))) {
        ID3D11Texture2D_Release(s->tex); s->tex = NULL;
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    s->width = w; s->height = h; s->filter = 0u; s->wrap = 0u; s->aniso = 0u; s->is_srgb = (fmt == 1u || fmt == 3u || fmt == 5u) ? 1u : 0u;
    s->mip_levels = (uint8_t)mip_count; s->is_compressed = (uint8_t)is_blk; s->can_gen_mips = 0u; s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
}

int32_t fletch_win_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len) {
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed || s->tex == NULL || len < (size_t)s->width * (size_t)s->height * 4u) return 0;
    (void)fletch_win_flush_2d(handle);
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)s->tex, 0u, NULL, rgba, s->width * 4u, 0u);
    if (s->can_gen_mips && s->mip_levels > 1u && s->srv != NULL) ID3D11DeviceContext_GenerateMips(c->ic, s->srv);
    return 1;
}

int32_t fletch_win_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed || s->tex == NULL || x > s->width || w > s->width - x || y > s->height || h > s->height - y) return 0;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w || len < (size_t)w * (size_t)h * 4u) return 0;
    (void)fletch_win_flush_2d(handle);
    D3D11_BOX box;
    box.left = x; box.top = y; box.front = 0u;
    box.right = x + w; box.bottom = y + h; box.back = 1u;
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)s->tex, 0u, &box, rgba, w * 4u, 0u);
    if (s->can_gen_mips && s->mip_levels > 1u && s->srv != NULL) ID3D11DeviceContext_GenerateMips(c->ic, s->srv);
    return 1;
}

void fletch_win_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen && !s->is_depth) {
        (void)fletch_win_flush_2d(handle);
        s->filter = (uint8_t)(filter <= 2u ? filter : 1u);
    }
}

int32_t fletch_win_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->tex == NULL || s->rt_owned || s->is_depth) return 0;
    if (s->is_compressed) return (s->mip_levels > 1u) ? 1 : 0;
    if (s->width <= 1u && s->height <= 1u) return 1;
    (void)fletch_win_flush_2d(handle);
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = s->width;
    td.Height = s->height;
    td.MipLevels = 0u;
    td.ArraySize = 1u;
    td.Format = s->is_srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ID3D11Texture2D *new_tex = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &new_tex))) return 0;
    ID3D11DeviceContext_CopySubresourceRegion(c->ic, (ID3D11Resource *)new_tex, 0u, 0u, 0u, 0u, (ID3D11Resource *)s->tex, 0u, NULL);
    ID3D11ShaderResourceView *new_srv = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)new_tex, NULL, &new_srv))) {
        ID3D11Texture2D_Release(new_tex);
        return 0;
    }
    ID3D11DeviceContext_GenerateMips(c->ic, new_srv);
    win_unbind_ps_srvs(c);
    win_unbind_vs_srvs(c);
    win_reset_state_shadow(c);
    if (s->srv != NULL) ID3D11ShaderResourceView_Release(s->srv);
    ID3D11Texture2D_Release(s->tex);
    s->tex = new_tex;
    s->srv = new_srv;
    s->can_gen_mips = 1u;
    {
        uint32_t max_dim = s->width > s->height ? s->width : s->height;
        uint8_t mips = 1u;
        while (max_dim > 1u && mips < 255u) { max_dim >>= 1u; mips += 1u; }
        s->mip_levels = mips;
    }
    return 1;
}

void fletch_win_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen) {
        (void)fletch_win_flush_2d(handle);
        s->wrap = (uint8_t)(wrap ? 1u : 0u);
    }
}

void fletch_win_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen && !s->is_depth) {
        (void)fletch_win_flush_2d(handle);
        s->aniso = win_aniso_bucket(max_anisotropy);
    }
}

static int32_t win_tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) return 0;
    if (c->d3d_ready && c->ic != NULL) {
        (void)fletch_win_flush_2d(handle);
        win_unbind_ps_srvs(c);
        win_unbind_vs_srvs(c);
        win_reset_state_shadow(c);
    }
    if (c->env_map_slot == slot && c->env_map_gen == gen) {
        c->env_map_slot = 0u;
        c->env_map_gen = 0u;
    }
    if (c->pbr_normal_slot == slot && c->pbr_normal_gen == gen) {
        c->pbr_normal_slot = 0u;
        c->pbr_normal_gen = 0u;
    }
    if (c->pbr_mr_slot == slot && c->pbr_mr_gen == gen) {
        c->pbr_mr_slot = 0u;
        c->pbr_mr_gen = 0u;
    }
    if (c->pbr_em_slot == slot && c->pbr_em_gen == gen) {
        c->pbr_em_slot = 0u;
        c->pbr_em_gen = 0u;
    }
    for (int ai = 0; ai < 8; ai++) {
        if (c->c3d_aux_slot[ai] == slot && c->c3d_aux_gen[ai] == gen) {
            c->c3d_aux_slot[ai] = 0u;
            c->c3d_aux_gen[ai] = 0u;
        }
    }
    for (int ai = 0; ai < 4; ai++) {
        if (c->c2d_aux_slot[ai] == slot && c->c2d_aux_gen[ai] == gen) {
            c->c2d_aux_slot[ai] = 0u;
            c->c2d_aux_gen[ai] = 0u;
        }
    }
    if (c->c3d_depth_slot == slot && c->c3d_depth_gen == gen) {
        c->c3d_depth_slot = 0u;
        c->c3d_depth_gen = 0u;
    }
    if (s->srv != NULL) { ID3D11ShaderResourceView_Release(s->srv); s->srv = NULL; }
    if (s->tex != NULL) { ID3D11Texture2D_Release(s->tex); s->tex = NULL; }
    s->mip_levels = 0u;
    s->alive = 0u;
    s->rt_owned = 0u;
    s->is_depth = 0u;
    s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : s->gen + 1u;
    if (c->tex_free_len == c->tex_free_cap) {
        size_t nc = c->tex_free_cap == 0u ? 16u : c->tex_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->tex_free = nf; c->tex_free_cap = nc; }
    }
    if (c->tex_free_len < c->tex_free_cap) c->tex_free[c->tex_free_len++] = slot;
    return 1;
}

int32_t fletch_win_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    return win_tex_destroy_internal(handle, slot, gen, 0);
}

int32_t fletch_win_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    return (c->tex[slot].alive && c->tex[slot].gen == gen) ? 1 : 0;
}

uint64_t fletch_win_rt_create(uint64_t handle, uint32_t w, uint32_t h) {
    return fletch_win_rt_create_ex(handle, w, h, 1u, 0);
}

uint64_t fletch_win_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return fletch_win_rt_create_ex(handle, w, h, samples, 0);
}

uint64_t fletch_win_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    int use_hdr = (hdr != 0);
    DXGI_FORMAT color_fmt = use_hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
    uint32_t msaa = (samples >= 2u && (use_hdr ? c->msaa4_hdr_supported : c->msaa4_supported)) ? 4u : 1u;
    uint32_t tslot = win_alloc_tex_slot(c);
    if (tslot == UINT32_MAX) return 0u;
    FletchWinTexSlot *ts = &c->tex[tslot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w; td.Height = h; td.MipLevels = 1u; td.ArraySize = 1u;
    td.Format = color_fmt; td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &ts->tex))) {
        win_reclaim_tex_slot(c, tslot);
        return 0u;
    }
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)ts->tex, NULL, &ts->srv))) {
        ID3D11Texture2D_Release(ts->tex); ts->tex = NULL;
        win_reclaim_tex_slot(c, tslot);
        return 0u;
    }
    /* Cross-backend convention: LDR RTs default to POINT for crisp 2D pixel art; HDR RTs default to Bilinear; FXAA forces bilinear via has_dst & 2. */
    ts->width = w; ts->height = h; ts->filter = use_hdr ? 1u : 0u; ts->wrap = 0u; ts->aniso = 0u; ts->is_srgb = 0u; ts->mip_levels = 1u; ts->rt_owned = 1u; ts->is_depth = 0u; ts->alive = 1u;

    uint32_t dslot = win_alloc_tex_slot(c);
    if (dslot == UINT32_MAX) {
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    FletchWinTexSlot *ds = &c->tex[dslot];
    D3D11_TEXTURE2D_DESC dd;
    memset(&dd, 0, sizeof(dd));
    dd.Width = w; dd.Height = h; dd.MipLevels = 1u; dd.ArraySize = 1u;
    dd.Format = DXGI_FORMAT_R24G8_TYPELESS; dd.SampleDesc.Count = 1u;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &dd, NULL, &ds->tex))) {
        win_reclaim_tex_slot(c, dslot);
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC dsrvd;
    memset(&dsrvd, 0, sizeof(dsrvd));
    dsrvd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    dsrvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    dsrvd.Texture2D.MipLevels = 1u;
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)ds->tex, &dsrvd, &ds->srv))) {
        ID3D11Texture2D_Release(ds->tex); ds->tex = NULL;
        win_reclaim_tex_slot(c, dslot);
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    ds->width = w; ds->height = h; ds->filter = 0u; ds->wrap = 0u; ds->aniso = 0u; ds->is_srgb = 0u; ds->mip_levels = 1u; ds->rt_owned = 1u; ds->is_depth = 1u; ds->alive = 1u;

    uint32_t rslot = 0u;
    if (c->rt_free_len > 0u) {
        rslot = c->rt_free[--c->rt_free_len];
    } else {
        if (c->rt_len == c->rt_cap) {
            size_t nc = c->rt_cap == 0u ? 8u : c->rt_cap * 2u;
            FletchWinRtSlot *nr = (FletchWinRtSlot *)realloc(c->rt, nc * sizeof(FletchWinRtSlot));
            if (nr == NULL) {
                (void)win_tex_destroy_internal(handle, dslot, c->tex[dslot].gen, 1);
                (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
                return 0u;
            }
            memset(nr + c->rt_cap, 0, (nc - c->rt_cap) * sizeof(FletchWinRtSlot));
            c->rt = nr; c->rt_cap = nc;
        }
        rslot = (uint32_t)c->rt_len++;
        c->rt[rslot].gen = 1u;
    }
    ts = &c->tex[tslot];
    ds = &c->tex[dslot];
    FletchWinRtSlot *rt = &c->rt[rslot];
    rt->tex_slot = tslot; rt->tex_gen = ts->gen;
    rt->depth_tex_slot = dslot; rt->depth_tex_gen = ds->gen;
    rt->hdr = use_hdr ? 1u : 0u;
    rt->msaa_depth_dirty = 0u;
    rt->width = w; rt->height = h;
    rt->msaa_samples = 1u;
    rt->depth_tex = ds->tex;
    rt->msaa_depth_srv = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)ts->tex, NULL, &rt->rtv))) {
        rt->depth_tex = NULL; rt->depth_tex_gen = 0u;
        (void)win_tex_destroy_internal(handle, dslot, ds->gen, 1);
        (void)win_tex_destroy_internal(handle, tslot, ts->gen, 1);
        win_reclaim_rt_slot(c, rslot);
        return 0u;
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
    memset(&dsvd, 0, sizeof(dsvd));
    dsvd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)ds->tex, &dsvd, &rt->dsv))) {
        ID3D11RenderTargetView_Release(rt->rtv); rt->rtv = NULL;
        rt->depth_tex = NULL; rt->depth_tex_gen = 0u;
        (void)win_tex_destroy_internal(handle, dslot, ds->gen, 1);
        (void)win_tex_destroy_internal(handle, tslot, ts->gen, 1);
        win_reclaim_rt_slot(c, rslot);
        return 0u;
    }
    if (msaa > 1u) {
        D3D11_TEXTURE2D_DESC md;
        memset(&md, 0, sizeof(md));
        md.Width = w; md.Height = h; md.MipLevels = 1u; md.ArraySize = 1u;
        md.Format = color_fmt; md.SampleDesc.Count = 4u; md.SampleDesc.Quality = c->msaa4_quality;
        md.Usage = D3D11_USAGE_DEFAULT; md.BindFlags = D3D11_BIND_RENDER_TARGET;
        D3D11_TEXTURE2D_DESC mdd = md;
        mdd.Format = DXGI_FORMAT_R24G8_TYPELESS; mdd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        D3D11_DEPTH_STENCIL_VIEW_DESC mdsvd;
        memset(&mdsvd, 0, sizeof(mdsvd));
        mdsvd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        mdsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS;
        D3D11_SHADER_RESOURCE_VIEW_DESC mdsrvd;
        memset(&mdsrvd, 0, sizeof(mdsrvd));
        mdsrvd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        mdsrvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMS;
        if (win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &md, NULL, &rt->msaa_color_tex)) &&
            win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)rt->msaa_color_tex, NULL, &rt->msaa_rtv)) &&
            win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &mdd, NULL, &rt->msaa_depth_tex)) &&
            win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)rt->msaa_depth_tex, &mdsvd, &rt->msaa_dsv)) &&
            win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)rt->msaa_depth_tex, &mdsrvd, &rt->msaa_depth_srv))) {
            rt->msaa_samples = 4u;
        } else {
            if (rt->msaa_depth_srv != NULL) { ID3D11ShaderResourceView_Release(rt->msaa_depth_srv); rt->msaa_depth_srv = NULL; }
            if (rt->msaa_dsv != NULL) { ID3D11DepthStencilView_Release(rt->msaa_dsv); rt->msaa_dsv = NULL; }
            if (rt->msaa_depth_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_depth_tex); rt->msaa_depth_tex = NULL; }
            if (rt->msaa_rtv != NULL) { ID3D11RenderTargetView_Release(rt->msaa_rtv); rt->msaa_rtv = NULL; }
            if (rt->msaa_color_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_color_tex); rt->msaa_color_tex = NULL; }
            rt->msaa_samples = 1u;
            if (!c->d3d_ready) {
                ID3D11DepthStencilView_Release(rt->dsv); rt->dsv = NULL;
                ID3D11RenderTargetView_Release(rt->rtv); rt->rtv = NULL;
                rt->depth_tex = NULL; rt->depth_tex_gen = 0u;
                (void)win_tex_destroy_internal(handle, dslot, ds->gen, 1);
                (void)win_tex_destroy_internal(handle, tslot, ts->gen, 1);
                win_reclaim_rt_slot(c, rslot);
                return 0u;
            }
        }
    }
    rt->alive = 1u;
    return (uint64_t)rslot | ((uint64_t)rt->gen << 32u);
}

uint64_t fletch_win_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0u;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen || rt->depth_tex_gen == 0u) return 0u;
    return (uint64_t)rt->depth_tex_slot | ((uint64_t)rt->depth_tex_gen << 32u);
}

uint64_t fletch_win_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0u;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return (uint64_t)rt->tex_slot | ((uint64_t)rt->tex_gen << 32u);
}

int32_t fletch_win_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (rt_slot >= c->rt_len) return 0;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    if (c->d3d_ready && c->ic != NULL) {
        (void)fletch_win_flush_2d(handle);
        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
        win_unbind_ps_srvs(c);
        win_unbind_vs_srvs(c);
        win_reset_state_shadow(c);
    }
    if (rt->msaa_depth_dirty) {
        rt->msaa_depth_dirty = 0u;
        if (c->msaa_dirty_rt_count > 0u) c->msaa_dirty_rt_count--;
    }
    if (rt->msaa_depth_srv != NULL) { ID3D11ShaderResourceView_Release(rt->msaa_depth_srv); rt->msaa_depth_srv = NULL; }
    if (rt->msaa_dsv != NULL) { ID3D11DepthStencilView_Release(rt->msaa_dsv); rt->msaa_dsv = NULL; }
    if (rt->msaa_depth_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_depth_tex); rt->msaa_depth_tex = NULL; }
    if (rt->msaa_rtv != NULL) { ID3D11RenderTargetView_Release(rt->msaa_rtv); rt->msaa_rtv = NULL; }
    if (rt->msaa_color_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_color_tex); rt->msaa_color_tex = NULL; }
    rt->msaa_samples = 1u;
    if (rt->dsv != NULL) { ID3D11DepthStencilView_Release(rt->dsv); rt->dsv = NULL; }
    if (rt->depth_tex_gen != 0u) {
        rt->depth_tex = NULL;
        (void)win_tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
    } else if (rt->depth_tex != NULL) {
        ID3D11Texture2D_Release(rt->depth_tex);
        rt->depth_tex = NULL;
    }
    rt->depth_tex_slot = 0u;
    rt->depth_tex_gen = 0u;
    rt->hdr = 0u;
    if (rt->rtv != NULL) { ID3D11RenderTargetView_Release(rt->rtv); rt->rtv = NULL; }
    (void)win_tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
    rt->alive = 0u;
    rt->gen = (rt->gen == 0xFFFFFFFFu) ? 1u : rt->gen + 1u;
    if (c->rt_free_len == c->rt_free_cap) {
        size_t nc = c->rt_free_cap == 0u ? 8u : c->rt_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->rt_free = nf; c->rt_free_cap = nc; }
    }
    if (c->rt_free_len < c->rt_free_cap) c->rt_free[c->rt_free_len++] = rt_slot;
    return 1;
}

int32_t fletch_win_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0;
    return (c->rt[rt_slot].alive && c->rt[rt_slot].gen == rt_gen) ? 1 : 0;
}

static void win_resolve_rt_depth_now(FletchWinCtx *c, FletchWinRtSlot *rt) {
    if (c == NULL || rt == NULL || !rt->alive || rt->msaa_samples <= 1u || !rt->msaa_depth_dirty) return;
    rt->msaa_depth_dirty = 0u;
    if (c->msaa_dirty_rt_count > 0u) c->msaa_dirty_rt_count--;
    if (rt->msaa_depth_srv == NULL || rt->dsv == NULL || c->ps_depth_res == NULL || c->ds_depth_res == NULL || c->vs_sky == NULL) return;
    win_unbind_ps_srvs(c);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)rt->width; vp.Height = (float)rt->height;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)rt->width; sc.bottom = (LONG)rt->height;
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, rt->dsv);
    ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
    ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
    ID3D11DeviceContext_RSSetState(c->ic, c->rs);
    ID3D11DeviceContext_OMSetDepthStencilState(c->ic, c->ds_depth_res, 0u);
    ID3D11DeviceContext_IASetInputLayout(c->ic, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c->ic, c->vs_sky, NULL, 0u);
    ID3D11DeviceContext_PSSetShader(c->ic, c->ps_depth_res, NULL, 0u);
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &rt->msaa_depth_srv);
    ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
    ID3D11ShaderResourceView *null_srv = NULL;
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &null_srv);
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_reset_state_shadow(c);
}

static void win_ensure_rt_depth_resolved(FletchWinCtx *c, uint32_t depth_slot, uint32_t depth_gen) {
    if (c == NULL || c->msaa_dirty_rt_count == 0u || depth_gen == 0u) return;
    for (size_t i = 0u; i < c->rt_len; i++) {
        FletchWinRtSlot *rt = &c->rt[i];
        if (rt->alive && rt->msaa_depth_dirty && rt->depth_tex_slot == depth_slot && rt->depth_tex_gen == depth_gen) {
            win_resolve_rt_depth_now(c, rt);
            return;
        }
    }
}

int32_t fletch_win_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || src_slot >= c->rt_len || dst_slot >= c->rt_len) return 0;
    FletchWinRtSlot *src = &c->rt[src_slot];
    FletchWinRtSlot *dst = &c->rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)src_slot || c->rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (src->depth_tex == NULL || dst->depth_tex == NULL) return 0;
    if (dst->msaa_samples > 1u) return 0;
    if (!fletch_win_flush_2d(handle)) { fletch_win_clear_2d(handle); return 0; }
    win_resolve_rt_depth_now(c, src);
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)dst->depth_tex, (ID3D11Resource *)src->depth_tex);
    return 1;
}

int32_t fletch_win_rt_copy_color(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || src_slot >= c->rt_len || dst_slot >= c->rt_len) return 0;
    FletchWinRtSlot *src = &c->rt[src_slot];
    FletchWinRtSlot *dst = &c->rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->hdr != dst->hdr) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)src_slot || c->rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (dst->msaa_samples > 1u) return 0;
    if (src->tex_slot >= c->tex_len || dst->tex_slot >= c->tex_len) return 0;
    FletchWinTexSlot *stx = &c->tex[src->tex_slot];
    FletchWinTexSlot *dtx = &c->tex[dst->tex_slot];
    if (!stx->alive || stx->gen != src->tex_gen || stx->tex == NULL) return 0;
    if (!dtx->alive || dtx->gen != dst->tex_gen || dtx->tex == NULL) return 0;
    if (!fletch_win_flush_2d(handle)) { fletch_win_clear_2d(handle); return 0; }
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)dtx->tex, (ID3D11Resource *)stx->tex);
    return 1;
}

static ID3D11ShaderResourceView *win_capture_screen_grab(FletchWinCtx *c) {
    ID3D11Texture2D *src_tex = NULL;
    uint32_t w = 0u, h = 0u;
    DXGI_FORMAT fmt = DXGI_FORMAT_R8G8B8A8_UNORM;
    int is_msaa = 0;
    if (c->rt_depth > 0) {
        FletchWinRtSlot *rt = &c->rt[c->rt_stack[c->rt_depth - 1]];
        w = rt->width;
        h = rt->height;
        fmt = rt->hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
        if (rt->msaa_samples > 1u && rt->msaa_color_tex != NULL) {
            src_tex = rt->msaa_color_tex;
            is_msaa = 1;
        } else if (rt->tex_slot < c->tex_len && c->tex[rt->tex_slot].alive && c->tex[rt->tex_slot].gen == rt->tex_gen) {
            src_tex = c->tex[rt->tex_slot].tex;
        }
    } else {
        src_tex = c->color_tex;
        w = c->width;
        h = c->height;
        fmt = DXGI_FORMAT_R8G8B8A8_UNORM;
    }
    if (src_tex == NULL || w == 0u || h == 0u) return NULL;
    if (c->screen_grab_srv == NULL || c->screen_grab_w != w || c->screen_grab_h != h || c->screen_grab_fmt != fmt) {
        if (c->screen_grab_srv != NULL) { ID3D11ShaderResourceView_Release(c->screen_grab_srv); c->screen_grab_srv = NULL; }
        if (c->screen_grab_tex != NULL) { ID3D11Texture2D_Release(c->screen_grab_tex); c->screen_grab_tex = NULL; }
        D3D11_TEXTURE2D_DESC gd;
        memset(&gd, 0, sizeof(gd));
        gd.Width = w; gd.Height = h; gd.MipLevels = 1u; gd.ArraySize = 1u;
        gd.Format = fmt; gd.SampleDesc.Count = 1u;
        gd.Usage = D3D11_USAGE_DEFAULT;
        gd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &gd, NULL, &c->screen_grab_tex)) ||
            !win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->screen_grab_tex, NULL, &c->screen_grab_srv))) {
            if (c->screen_grab_srv != NULL) { ID3D11ShaderResourceView_Release(c->screen_grab_srv); c->screen_grab_srv = NULL; }
            if (c->screen_grab_tex != NULL) { ID3D11Texture2D_Release(c->screen_grab_tex); c->screen_grab_tex = NULL; }
            c->screen_grab_w = 0u; c->screen_grab_h = 0u; c->screen_grab_fmt = DXGI_FORMAT_UNKNOWN;
            return NULL;
        }
        c->screen_grab_w = w; c->screen_grab_h = h; c->screen_grab_fmt = fmt;
    }
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    if (is_msaa) {
        ID3D11DeviceContext_ResolveSubresource(c->ic, (ID3D11Resource *)c->screen_grab_tex, 0u, (ID3D11Resource *)src_tex, 0u, fmt);
    } else {
        ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)c->screen_grab_tex, (ID3D11Resource *)src_tex);
    }
    return c->screen_grab_srv;
}

int32_t fletch_win_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->rt_depth >= 4 || rt_slot >= c->rt_len) return 0;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    (void)fletch_win_flush_2d(handle);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    if (rt->msaa_depth_dirty) {
        rt->msaa_depth_dirty = 0u;
        if (c->msaa_dirty_rt_count > 0u) c->msaa_dirty_rt_count--;
    }
    c->rt_stack[c->rt_depth++] = (int32_t)rt_slot;
    return 1;
}

int32_t fletch_win_rt_end(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->rt_depth <= 0) return 0;
    if (!c->d3d_ready) {
        fletch_win_clear_2d(handle);
        c->rt_depth--;
        return 0;
    }
    int flush_ok = fletch_win_flush_2d(handle);
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    int32_t rt_i = c->rt_stack[--c->rt_depth];
    FletchWinRtSlot *rt = &c->rt[rt_i];
    if (rt->msaa_samples > 1u && rt->msaa_color_tex != NULL &&
        rt->tex_slot < c->tex_len && c->tex[rt->tex_slot].alive &&
        c->tex[rt->tex_slot].gen == rt->tex_gen && c->tex[rt->tex_slot].tex != NULL) {
        ID3D11DeviceContext_ResolveSubresource(
            c->ic,
            (ID3D11Resource *)c->tex[rt->tex_slot].tex,
            0u,
            (ID3D11Resource *)rt->msaa_color_tex,
            0u,
            rt->hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM
        );
        if (rt->msaa_depth_srv != NULL && rt->dsv != NULL && !rt->msaa_depth_dirty) {
            rt->msaa_depth_dirty = 1u;
            c->msaa_dirty_rt_count++;
        }
    }
    return flush_ok ? 1 : 0;
}

void fletch_win_rt_pop_discard(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    fletch_win_clear_2d(handle);
    if (c->rt_depth > 0) {
        int32_t rt_i = c->rt_stack[--c->rt_depth];
        if (rt_i >= 0 && (size_t)rt_i < c->rt_len && c->rt[rt_i].msaa_depth_dirty) {
            c->rt[rt_i].msaa_depth_dirty = 0u;
            if (c->msaa_dirty_rt_count > 0u) c->msaa_dirty_rt_count--;
        }
        win_reset_state_shadow(c);
    }
}

void fletch_win_set_blend_mode(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    uint32_t nm = mode < 7u ? mode : 0u;
    if (c->blend_mode != nm) {
        (void)fletch_win_flush_2d(handle);
        c->blend_mode = nm;
    }
}

void fletch_win_set_stencil_mode(uint64_t handle, uint32_t mode, uint32_t ref_val) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    uint32_t nm = mode <= 4u ? mode : 0u;
    uint32_t nr = ref_val & 0xFFu;
    if (c->stencil_mode != nm || c->stencil_ref != nr) {
        (void)fletch_win_flush_2d(handle);
        c->stencil_mode = nm;
        c->stencil_ref = nr;
    }
}

void fletch_win_clear_stencil(uint64_t handle, uint32_t val) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return;
    (void)fletch_win_flush_2d(handle);
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (dsv != NULL) ID3D11DeviceContext_ClearDepthStencilView(c->ic, dsv, D3D11_CLEAR_STENCIL, 1.0f, (UINT8)(val & 0xFFu));
}

void fletch_win_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode, uint32_t blend_mode) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->depth_test_3d = (depth_test <= 2u) ? depth_test : 0u;
    c->depth_write_3d = (depth_write != 0u) ? 1u : 0u;
    c->cull_mode_3d = (cull_mode <= 2u) ? cull_mode : 0u;
    c->blend_mode_3d = (blend_mode <= 3u) ? blend_mode : 0u;
}

void fletch_win_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    int32_t en = enabled ? 1 : 0;
    if (c->scissor_enabled != en || (en && (c->scissor_x != x || c->scissor_y != y || c->scissor_w != w || c->scissor_h != h))) {
        (void)fletch_win_flush_2d(handle);
    }
    c->scissor_enabled = en;
    c->scissor_x = x; c->scissor_y = y; c->scissor_w = w; c->scissor_h = h;
}

static void win_sync_cursor_visibility(FletchWinCtx *c) {
    if (c == NULL) return;
    int32_t want_hidden = (c->cursor_user_hidden || c->cursor_locked) ? 1 : 0;
    if (c->cursor_hidden == want_hidden) return;
    c->cursor_hidden = want_hidden;
    ShowCursor(want_hidden ? FALSE : TRUE);
}

void fletch_win_set_cursor_visible(uint64_t handle, int32_t visible) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->cursor_user_hidden = visible ? 0 : 1;
    win_sync_cursor_visibility(c);
}

void fletch_win_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    int32_t was_locked = c->cursor_locked;
    if (locked && c->hwnd != NULL && !c->offscreen) {
        c->cursor_locked = 1;
        if (!was_locked) {
            c->raw_mouse_x = (double)c->mouse_x;
            c->raw_mouse_y = (double)c->mouse_y;
            c->raw_abs_valid = 0;
        }
        if (!c->raw_input_registered) {
            AcquireSRWLockExclusive(&g_win_raw_mouse_lock);
            int32_t already = 0;
            for (int32_t i = 0; i < g_win_raw_mouse_count; i++) {
                if (g_win_raw_mouse_owners[i] == c->hwnd) { already = 1; break; }
            }
            if (already || g_win_raw_mouse_count < 64) {
                RAWINPUTDEVICE rid;
                rid.usUsagePage = 0x01u;
                rid.usUsage = 0x02u;
                rid.dwFlags = 0u;
                rid.hwndTarget = c->hwnd;
                if (RegisterRawInputDevices(&rid, 1u, sizeof(rid))) {
                    c->raw_input_registered = 1;
                    if (already) {
                        int32_t w_i = 0;
                        for (int32_t i = 0; i < g_win_raw_mouse_count; i++) {
                            if (g_win_raw_mouse_owners[i] != c->hwnd) g_win_raw_mouse_owners[w_i++] = g_win_raw_mouse_owners[i];
                        }
                        g_win_raw_mouse_count = w_i;
                    }
                    g_win_raw_mouse_owners[g_win_raw_mouse_count++] = c->hwnd;
                }
            }
            ReleaseSRWLockExclusive(&g_win_raw_mouse_lock);
        }
        win_clip_cursor_to_client(c);
        win_sync_cursor_visibility(c);
    } else {
        c->cursor_locked = 0;
        c->raw_abs_valid = 0;
        if (c->raw_input_registered) {
            c->raw_input_registered = 0;
            AcquireSRWLockExclusive(&g_win_raw_mouse_lock);
            win_raw_mouse_unregister_locked(c->hwnd);
            ReleaseSRWLockExclusive(&g_win_raw_mouse_lock);
        }
        ClipCursor(NULL);
        if (was_locked && c->hwnd != NULL && !c->offscreen) {
            POINT pt;
            if (GetCursorPos(&pt) && ScreenToClient(c->hwnd, &pt)) {
                c->mouse_x = (float)pt.x;
                c->mouse_y = (float)pt.y;
                c->raw_mouse_x = (double)pt.x;
                c->raw_mouse_y = (double)pt.y;
            }
        }
        win_sync_cursor_visibility(c);
    }
}

static float fletch_win_query_dpi_scale(HWND hwnd) {
    typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn pGetDpi = NULL;
    static int probed = 0;
    if (!probed) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32 != NULL) {
            union { FARPROC fp; GetDpiForWindowFn fn; } u;
            u.fp = GetProcAddress(u32, "GetDpiForWindow");
            pGetDpi = u.fn;
        }
        probed = 1;
    }
    if (hwnd != NULL && pGetDpi != NULL) {
        UINT dpi = pGetDpi(hwnd);
        if (dpi >= 24u && dpi <= 768u) return (float)dpi / 96.0f;
    }
    HDC hdc = GetDC(hwnd);
    float sc = 1.0f;
    if (hdc != NULL) {
        int px = GetDeviceCaps(hdc, LOGPIXELSX);
        if (px >= 24 && px <= 768) sc = (float)px / 96.0f;
        ReleaseDC(hwnd, hdc);
    }
    return sc;
}

float fletch_win_backing_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->backing_scale > 0.0f) return c->backing_scale;
    return fletch_win_query_dpi_scale(c->hwnd);
}

static HCURSOR win_create_hand_cursor(int closed) {
    /* 32x32 1bpp AND/XOR masks (MSB first) for open-hand Grab and closed-hand Grabbing. */
    uint8_t and_mask[128];
    uint8_t xor_mask[128];
    memset(and_mask, 0xFF, sizeof(and_mask));
    memset(xor_mask, 0x00, sizeof(xor_mask));
    static const uint16_t open_out[16] = {
        0x0300u, 0x0C80u, 0x1B60u, 0x1B68u, 0x1FF4u, 0x1FF4u, 0x7FFCu, 0xCFFCu,
        0xE7FCu, 0x7FF8u, 0x3FF8u, 0x1FF0u, 0x0FF0u, 0x07E0u, 0x07E0u, 0x0000u,
    };
    static const uint16_t open_in[16] = {
        0x0000u, 0x0300u, 0x0480u, 0x0490u, 0x0008u, 0x0008u, 0x0008u, 0x3008u,
        0x1808u, 0x0010u, 0x0010u, 0x0020u, 0x0020u, 0x0000u, 0x0000u, 0x0000u,
    };
    static const uint16_t shut_out[16] = {
        0x0000u, 0x0000u, 0x0000u, 0x0660u, 0x1FF8u, 0x3FFCu, 0x7FFCu, 0x7FFCu,
        0x7FFCu, 0x3FF8u, 0x1FF8u, 0x0FF0u, 0x07E0u, 0x07E0u, 0x0000u, 0x0000u,
    };
    static const uint16_t shut_in[16] = {
        0x0000u, 0x0000u, 0x0000u, 0x0000u, 0x0660u, 0x1990u, 0x3008u, 0x3008u,
        0x3008u, 0x1810u, 0x0010u, 0x0020u, 0x0020u, 0x0000u, 0x0000u, 0x0000u,
    };
    const uint16_t *om = closed ? shut_out : open_out;
    const uint16_t *im = closed ? shut_in : open_in;
    for (int y = 0; y < 16; y++) {
        uint16_t a_bits = (uint16_t)(~om[y]);
        uint16_t x_bits = im[y];
        and_mask[y * 4 + 0] = (uint8_t)((a_bits >> 8) & 0xFFu);
        and_mask[y * 4 + 1] = (uint8_t)(a_bits & 0xFFu);
        xor_mask[y * 4 + 0] = (uint8_t)((x_bits >> 8) & 0xFFu);
        xor_mask[y * 4 + 1] = (uint8_t)(x_bits & 0xFFu);
    }
    return CreateCursor(GetModuleHandleW(NULL), 8, 8, 32, 32, and_mask, xor_mask);
}

void fletch_win_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    HCURSOR hc = NULL;
    if (cursor_id == 8u) {
        if (c->cursor_grab == NULL) c->cursor_grab = win_create_hand_cursor(0);
        hc = c->cursor_grab;
    } else if (cursor_id == 9u) {
        if (c->cursor_grabbing == NULL) c->cursor_grabbing = win_create_hand_cursor(1);
        hc = c->cursor_grabbing;
    }
    if (hc == NULL) {
        LPCWSTR idc = MAKEINTRESOURCEW(32512);
        switch (cursor_id) {
            case 1u: idc = MAKEINTRESOURCEW(32649); break; /* IDC_HAND */
            case 2u: idc = MAKEINTRESOURCEW(32513); break; /* IDC_IBEAM */
            case 3u: idc = MAKEINTRESOURCEW(32515); break; /* IDC_CROSS */
            case 4u: idc = MAKEINTRESOURCEW(32644); break; /* IDC_SIZEWE */
            case 5u: idc = MAKEINTRESOURCEW(32645); break; /* IDC_SIZENS */
            case 6u: idc = MAKEINTRESOURCEW(32643); break; /* IDC_SIZENESW */
            case 7u: idc = MAKEINTRESOURCEW(32642); break; /* IDC_SIZENWSE */
            case 10u: idc = MAKEINTRESOURCEW(32648); break; /* IDC_NO */
            default: idc = MAKEINTRESOURCEW(32512); break; /* IDC_ARROW */
        }
        hc = LoadCursorW(NULL, idc);
    }
    c->cursor_id = cursor_id;
    c->current_cursor = hc;
    if (!c->offscreen && !c->cursor_hidden && c->current_cursor != NULL) {
        SetCursor(c->current_cursor);
    }
}

void fletch_win_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL) {
        wchar_t wtitle[512];
        if (win_utf8_to_wide(title, wtitle, 512) > 0) {
            SetWindowTextW(c->hwnd, wtitle);
        }
    }
}

void fletch_win_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL && !c->offscreen && !c->fullscreen) {
        DWORD style = (DWORD)GetWindowLongPtrW(c->hwnd, GWL_STYLE);
        UINT dpi = (UINT)(fletch_win_backing_scale(handle) * 96.0f + 0.5f);
        RECT r = { 0, 0, (LONG)w, (LONG)h };
        fletch_win_adjust_rect_dpi(&r, style, dpi);
        SetWindowPos(
            c->hwnd, NULL, 0, 0,
            r.right - r.left, r.bottom - r.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
        );
    }
}

void fletch_win_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd == NULL) return;
    if (!c->fullscreen) {
        c->saved_style = (DWORD)GetWindowLongPtrW(c->hwnd, GWL_STYLE);
        GetWindowRect(c->hwnd, &c->saved_rect);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromWindow(c->hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(c->hwnd, GWL_STYLE, (LONG_PTR)(c->saved_style & ~(WS_OVERLAPPEDWINDOW)));
            SetWindowPos(
                c->hwnd, HWND_TOP,
                mi.rcMonitor.left, mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left,
                mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED
            );
            c->fullscreen = 1;
        }
    } else {
        SetWindowLongPtrW(c->hwnd, GWL_STYLE, (LONG_PTR)c->saved_style);
        SetWindowPos(
            c->hwnd, NULL,
            c->saved_rect.left, c->saved_rect.top,
            c->saved_rect.right - c->saved_rect.left,
            c->saved_rect.bottom - c->saved_rect.top,
            SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED
        );
        c->fullscreen = 0;
    }
}

int32_t fletch_win_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    fletch_win_clear_2d(handle);
    if (!c->d3d_ready) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL) return 0;
    win_unbind_ps_srvs(c);
    float rgba[4] = { (float)r / 255.0f, (float)g / 255.0f, (float)b / 255.0f, (float)a / 255.0f };
    ID3D11DeviceContext_ClearRenderTargetView(c->ic, rtv, rgba);
    if (dsv != NULL) ID3D11DeviceContext_ClearDepthStencilView(c->ic, dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0u);
    return 1;
}

static int win_ensure_dyn_buf(
    FletchWinCtx *c,
    ID3D11Buffer **buf,
    size_t *cap,
    size_t need,
    UINT bind_flags,
    UINT misc_flags,
    UINT struct_stride,
    int *recreated
) {
    if (recreated != NULL) *recreated = 0;
    if (need == 0u || need > (size_t)UINT_MAX) return 0;
    if (*buf != NULL && *cap >= need) return 1;
    size_t new_cap = (*cap == 0u) ? 65536u : *cap;
    if (struct_stride > 0u && new_cap < (size_t)struct_stride) new_cap = (size_t)struct_stride;
    while (new_cap < need) {
        if (new_cap > (size_t)UINT_MAX / 2u) { new_cap = need; break; }
        new_cap *= 2u;
    }
    if (struct_stride > 0u) {
        size_t rem = new_cap % (size_t)struct_stride;
        if (rem != 0u) {
            size_t add = (size_t)struct_stride - rem;
            if (new_cap <= (size_t)UINT_MAX - add) new_cap += add;
            else new_cap = need;
        }
    }
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT)new_cap;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = bind_flags;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    bd.MiscFlags = misc_flags;
    bd.StructureByteStride = struct_stride;
    ID3D11Buffer *nb = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, NULL, &nb))) return 0;
    if (*buf != NULL) {
        win_reset_state_shadow(c);
        ID3D11Buffer_Release(*buf);
    }
    *buf = nb;
    *cap = new_cap;
    if (recreated != NULL) *recreated = 1;
    return 1;
}

static int win_upload_dyn_buf(FletchWinCtx *c, ID3D11Buffer *buf, const void *src, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE mr;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)buf, 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mr)) || mr.pData == NULL) {
        return 0;
    }
    memcpy(mr.pData, src, bytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)buf, 0u);
    return 1;
}

static int win_ring_upload(
    FletchWinCtx *c,
    ID3D11Buffer **buf,
    size_t *cap,
    size_t *off,
    int32_t *need_discard,
    UINT bind_flags,
    const void *src,
    size_t bytes,
    size_t align,
    UINT *out_off
) {
    if (bytes == 0u || bytes > (size_t)UINT_MAX) return 0;
    int recreated = 0;
    if (!win_ensure_dyn_buf(c, buf, cap, bytes, bind_flags, 0u, 0u, &recreated)) return 0;
    if (recreated) {
        *off = 0u;
        *need_discard = 1;
    }
    size_t mask = align > 1u ? (align - 1u) : 0u;
    size_t cur = *off;
    if (mask != 0u) {
        if (cur > SIZE_MAX - mask) { *need_discard = 1; cur = 0u; }
        else cur = (cur + mask) & ~mask;
    }
    int do_discard = (*need_discard || cur > *cap || bytes > *cap - cur) ? 1 : 0;
    size_t write_off = do_discard ? 0u : cur;
    D3D11_MAP mode = do_discard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE;
    D3D11_MAPPED_SUBRESOURCE mr;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)*buf, 0u, mode, 0u, &mr)) || mr.pData == NULL) {
        return 0;
    }
    memcpy((uint8_t *)mr.pData + write_off, src, bytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)*buf, 0u);
    *out_off = (UINT)write_off;
    size_t end = write_off + bytes;
    if (mask != 0u && end <= SIZE_MAX - mask) end = (end + mask) & ~mask;
    *off = end;
    *need_discard = 0;
    return 1;
}

static int win_is_ident_char(uint8_t ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9') || ch == '_';
}

static int win_bytes_contains(const uint8_t *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (hay == NULL || nlen == 0u || hay_len < nlen) return 0;
    int lead_ident = win_is_ident_char((uint8_t)needle[0]);
    int trail_ident = win_is_ident_char((uint8_t)needle[nlen - 1u]);
    size_t i = 0u;
    while (i + nlen <= hay_len) {
        if (hay[i] == '/' && i + 1u < hay_len) {
            if (hay[i + 1u] == '/') {
                i += 2u;
                while (i < hay_len && hay[i] != '\n') i++;
                continue;
            }
            if (hay[i + 1u] == '*') {
                i += 2u;
                while (i + 1u < hay_len && !(hay[i] == '*' && hay[i + 1u] == '/')) i++;
                i = (i + 1u < hay_len) ? i + 2u : hay_len;
                continue;
            }
        }
        if (hay[i] == '"' || hay[i] == '\'') {
            uint8_t delim = hay[i++];
            while (i < hay_len) {
                uint8_t q = hay[i++];
                if (q == '\\' && i < hay_len) { i++; continue; }
                if (q == delim) break;
            }
            continue;
        }
        if (hay[i] == (uint8_t)needle[0] && memcmp(hay + i, needle, nlen) == 0) {
            int ok_l = !lead_ident || i == 0u || !win_is_ident_char(hay[i - 1u]);
            int ok_r = !trail_ident || (i + nlen >= hay_len) || !win_is_ident_char(hay[i + nlen]);
            if (ok_l && ok_r) return 1;
        }
        i++;
    }
    return 0;
}

static size_t win_skip_hlsl_ws_comments(const uint8_t *hay, size_t hay_len, size_t i) {
    while (i < hay_len) {
        if (hay[i] == ' ' || hay[i] == '\t' || hay[i] == '\r' || hay[i] == '\n') { i++; continue; }
        if (hay[i] == '/' && i + 1u < hay_len && hay[i + 1u] == '/') {
            i += 2u;
            while (i < hay_len && hay[i] != '\n') i++;
            continue;
        }
        if (hay[i] == '/' && i + 1u < hay_len && hay[i + 1u] == '*') {
            i += 2u;
            while (i + 1u < hay_len && !(hay[i] == '*' && hay[i + 1u] == '/')) i++;
            i = (i + 1u < hay_len) ? i + 2u : hay_len;
            continue;
        }
        break;
    }
    return i;
}

static int win_hlsl_has_tang_texcoord5(const uint8_t *hay, size_t hay_len) {
    if (hay == NULL || hay_len == 0u) return 0;
    size_t i = 0u;
    while (i < hay_len) {
        i = win_skip_hlsl_ws_comments(hay, hay_len, i);
        if (i >= hay_len) break;
        if (hay[i] == '"' || hay[i] == '\'') {
            uint8_t delim = hay[i++];
            while (i < hay_len) {
                uint8_t q = hay[i++];
                if (q == '\\' && i < hay_len) { i++; continue; }
                if (q == delim) break;
            }
            continue;
        }
        if (i + 6u <= hay_len && memcmp(hay + i, "float4", 6u) == 0 &&
            (i == 0u || !win_is_ident_char(hay[i - 1u])) &&
            (i + 6u >= hay_len || !win_is_ident_char(hay[i + 6u]))) {
            size_t j = win_skip_hlsl_ws_comments(hay, hay_len, i + 6u);
            if (j + 4u <= hay_len && memcmp(hay + j, "tang", 4u) == 0 &&
                (j + 4u >= hay_len || !win_is_ident_char(hay[j + 4u]))) {
                j = win_skip_hlsl_ws_comments(hay, hay_len, j + 4u);
                if (j < hay_len && hay[j] == ':') {
                    j = win_skip_hlsl_ws_comments(hay, hay_len, j + 1u);
                    if (j + 9u <= hay_len && memcmp(hay + j, "TEXCOORD5", 9u) == 0 &&
                        (j + 9u >= hay_len || !win_is_ident_char(hay[j + 9u]))) {
                        j = win_skip_hlsl_ws_comments(hay, hay_len, j + 9u);
                        if (j < hay_len && hay[j] == ';') return 1;
                    }
                }
            }
        }
        i++;
    }
    return 0;
}

static int win_hlsl_has_register_t3(const uint8_t *hay, size_t hay_len) {
    if (hay == NULL || hay_len == 0u) return 0;
    size_t i = 0u;
    while (i < hay_len) {
        i = win_skip_hlsl_ws_comments(hay, hay_len, i);
        if (i >= hay_len) break;
        if (hay[i] == '"' || hay[i] == '\'') {
            uint8_t delim = hay[i++];
            while (i < hay_len) {
                uint8_t q = hay[i++];
                if (q == '\\' && i < hay_len) { i++; continue; }
                if (q == delim) break;
            }
            continue;
        }
        if (i + 8u <= hay_len && memcmp(hay + i, "register", 8u) == 0 &&
            (i == 0u || !win_is_ident_char(hay[i - 1u])) &&
            (i + 8u >= hay_len || !win_is_ident_char(hay[i + 8u]))) {
            size_t j = win_skip_hlsl_ws_comments(hay, hay_len, i + 8u);
            if (j < hay_len && hay[j] == '(') {
                j = win_skip_hlsl_ws_comments(hay, hay_len, j + 1u);
                if (j + 2u <= hay_len && memcmp(hay + j, "t3", 2u) == 0 &&
                    (j + 2u >= hay_len || !win_is_ident_char(hay[j + 2u]))) {
                    j = win_skip_hlsl_ws_comments(hay, hay_len, j + 2u);
                    if (j < hay_len && hay[j] == ')') return 1;
                }
            }
        }
        i++;
    }
    return 0;
}

static ID3D11Buffer *win_resolve_tang_buf(
    FletchWinCtx *c,
    size_t vert_count,
    int use_static,
    ID3D11Buffer *static_tb,
    uint32_t static_tang_count,
    UINT *out_off
) {
    *out_off = 0u;
    if (vert_count == 0u) return NULL;
    if (use_static && static_tb != NULL && (size_t)static_tang_count >= vert_count) {
        return static_tb;
    }
    if (!use_static && c->pending_tangs != NULL && c->pending_tang_count >= vert_count &&
        vert_count <= SIZE_MAX / (4u * sizeof(float))) {
        size_t tbytes = vert_count * 4u * sizeof(float);
        if (win_ring_upload(c, &c->dyn_tb, &c->dyn_tb_cap, &c->dyn_tb_off, &c->dyn_tb_need_discard,
                D3D11_BIND_VERTEX_BUFFER, c->pending_tangs, tbytes, 16u, out_off)) {
            return c->dyn_tb;
        }
    }
    if (c->fb_tb != NULL && c->fb_tb_count >= vert_count) return c->fb_tb;
    size_t nc = vert_count < 64u ? 64u : vert_count;
    if (nc > SIZE_MAX / (4u * sizeof(float))) return NULL;
    size_t nbytes = nc * 4u * sizeof(float);
    float *tmp = (float *)malloc(nbytes);
    if (tmp == NULL) return NULL;
    for (size_t i = 0u; i < nc; i++) {
        tmp[i * 4u + 0u] = 1.0f; tmp[i * 4u + 1u] = 0.0f; tmp[i * 4u + 2u] = 0.0f; tmp[i * 4u + 3u] = 1.0f;
    }
    int ok = win_ensure_dyn_buf(c, &c->fb_tb, &c->fb_tb_cap, nbytes, D3D11_BIND_VERTEX_BUFFER, 0u, 0u, NULL) &&
        win_upload_dyn_buf(c, c->fb_tb, tmp, nbytes);
    free(tmp);
    if (!ok) return NULL;
    c->fb_tb_count = nc;
    return c->fb_tb;
}

static int win_submit_common(
    FletchWinCtx *c,
    int is_3d,
    const void *verts,
    size_t vert_bytes,
    UINT stride,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms,
    ID3D11Buffer *static_vb,
    ID3D11Buffer *static_ib,
    ID3D11Buffer *static_tb,
    uint32_t static_tang_count,
    ID3D11Buffer *static_sb,
    uint32_t static_skin_count
) {
    int had_pending_skin = (is_3d && c->pending_skin_count > 0u) ? 1 : 0;
    c->pending_skin_count = 0u;
    if (!fletch_win_flush_2d((uint64_t)(uintptr_t)c)) { if (is_3d) c->pending_tang_count = 0u; return 0; }
    size_t draw_verts = (is_3d && stride > 0u) ? (vert_bytes / (size_t)stride) : 0u;
    int depth_only = (is_3d && c->shadow_active && c->shadow_dsv != NULL && c->shadow_size > 0u) ? 1 : 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    if (depth_only) {
        dsv = c->shadow_dsv;
        aw = c->shadow_w ? c->shadow_w : c->shadow_size;
        ah = c->shadow_h ? c->shadow_h : c->shadow_size;
    } else {
        win_active_target(c, &rtv, &dsv, &aw, &ah);
        if (rtv == NULL || aw == 0u || ah == 0u) { if (is_3d) c->pending_tang_count = 0u; return 0; }
    }

    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)aw; sc.bottom = (LONG)ah;
    if (!depth_only && c->scissor_enabled) {
        int64_t x0 = c->scissor_x < 0 ? 0 : (int64_t)c->scissor_x;
        int64_t y0 = c->scissor_y < 0 ? 0 : (int64_t)c->scissor_y;
        int64_t x1 = (int64_t)c->scissor_x + (int64_t)c->scissor_w;
        int64_t y1 = (int64_t)c->scissor_y + (int64_t)c->scissor_h;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) { if (is_3d) c->pending_tang_count = 0u; return 1; }
        sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;
    }

    int use_static = (static_vb != NULL && static_ib != NULL);
    ID3D11Buffer *vb = static_vb;
    ID3D11Buffer *ib = static_ib;
    UINT dyn_vb_off = 0u;
    UINT dyn_ib_off = 0u;
    if (!use_static) {
        if (index_count > SIZE_MAX / sizeof(uint32_t) || vert_bytes > (size_t)UINT_MAX) { if (is_3d) c->pending_tang_count = 0u; return 0; }
        size_t idx_bytes = index_count * sizeof(uint32_t);
        UINT rvb_off = 0u, rib_off = 0u;
        if (!win_ring_upload(c, &c->dyn_vb, &c->dyn_vb_cap, &c->dyn_vb_off, &c->dyn_vb_need_discard,
                D3D11_BIND_VERTEX_BUFFER, verts, vert_bytes, 16u, &rvb_off)) { if (is_3d) c->pending_tang_count = 0u; return 0; }
        if (!win_ring_upload(c, &c->dyn_ib, &c->dyn_ib_cap, &c->dyn_ib_off, &c->dyn_ib_need_discard,
                D3D11_BIND_INDEX_BUFFER, indices, idx_bytes, 16u, &rib_off)) { if (is_3d) c->pending_tang_count = 0u; return 0; }
        vb = c->dyn_vb;
        ib = c->dyn_ib;
        dyn_vb_off = rvb_off;
        dyn_ib_off = rib_off;
    }

    int instanced = (is_3d && instances != NULL && instance_count > 0u) ? 1 : 0;
    if (instanced) {
        if (instance_count > SIZE_MAX / sizeof(FletchWinInstance3D)) { c->pending_tang_count = 0u; return 0; }
        size_t inst_bytes = instance_count * sizeof(FletchWinInstance3D);
        int recreated = 0;
        if (!win_ensure_dyn_buf(c, &c->dyn_inst, &c->dyn_inst_cap, inst_bytes, D3D11_BIND_SHADER_RESOURCE,
                D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, (UINT)sizeof(FletchWinInstance3D), &recreated)) {
            c->pending_tang_count = 0u;
            return 0;
        }
        if (recreated || c->dyn_inst_srv == NULL) {
            if (c->dyn_inst_srv != NULL) { ID3D11ShaderResourceView_Release(c->dyn_inst_srv); c->dyn_inst_srv = NULL; }
            D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
            memset(&srvd, 0, sizeof(srvd));
            srvd.Format = DXGI_FORMAT_UNKNOWN;
            srvd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            srvd.Buffer.FirstElement = 0u;
            srvd.Buffer.NumElements = (UINT)(c->dyn_inst_cap / sizeof(FletchWinInstance3D));
            if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->dyn_inst, &srvd, &c->dyn_inst_srv))) {
                c->pending_tang_count = 0u;
                return 0;
            }
        }
        if (!win_upload_dyn_buf(c, c->dyn_inst, instances, inst_bytes)) { c->pending_tang_count = 0u; return 0; }
    }
    ID3D11ShaderResourceView *inst_srv = instanced ? c->dyn_inst_srv : NULL;

    if (is_3d && !depth_only && c->c3d_active && c->c3d_depth_gen != 0u) {
        win_ensure_rt_depth_resolved(c, c->c3d_depth_slot, c->c3d_depth_gen);
    }
    if (depth_only) {
        win_sh_set_rt(c, 0u, NULL, dsv);
    } else {
        win_sh_set_rt(c, 1u, rtv, dsv);
    }

    D3D11_VIEWPORT vp;
    vp.TopLeftX = (depth_only && c->shadow_csm && c->shadow_cascade) ? (float)c->shadow_size : 0.0f;
    vp.TopLeftY = 0.0f;
    vp.Width = (depth_only && c->shadow_csm) ? (float)c->shadow_size : (float)aw;
    vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    win_sh_set_vp(c, vp);
    win_sh_set_sc(c, sc);
    win_sh_set_rs(c, (is_3d && !depth_only) ? c->rs3d[c->cull_mode_3d <= 2u ? c->cull_mode_3d : 0u] : c->rs);

    uint32_t sm2 = c->stencil_mode <= 4u ? c->stencil_mode : 0u;
    uint32_t bm = depth_only
        ? 0u
        : (is_3d
            ? ((c->blend_mode_3d == 1u) ? 0u : (c->blend_mode_3d == 2u) ? 1u : (c->blend_mode_3d == 3u) ? 4u : (c->blend_mode < 7u ? c->blend_mode : 0u))
            : ((sm2 == 1u) ? 7u : (c->blend_mode < 7u ? c->blend_mode : 0u)));
    win_sh_set_blend(c, c->blend[bm]);
    win_sh_set_dss(c, is_3d ? (depth_only ? c->ds3d : c->ds3d_states[c->depth_test_3d <= 2u ? c->depth_test_3d : 0u][c->depth_write_3d ? 1u : 0u]) : c->ds2d_stencil[sm2], is_3d ? 0u : c->stencil_ref);
    win_sh_set_topo(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    int active_c3d_tang = (is_3d && c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
        c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen &&
        c->shaders_3d[c->c3d_slot].uses_tangent && c->shaders_3d[c->c3d_slot].il_tang != NULL &&
        (!depth_only || c->shaders_3d[c->c3d_slot].vs_shadow != NULL));
    int active_c3d_slot_ok = (is_3d && c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
        c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen);
    int use_skin = (had_pending_skin && is_3d && use_static && instanced &&
        static_sb != NULL && (size_t)static_skin_count >= draw_verts && c->cb_bones != NULL);
    if (use_skin && active_c3d_slot_ok) {
        FletchWinShader3DSlot *cs_chk = &c->shaders_3d[c->c3d_slot];
        if (depth_only) {
            if (cs_chk->vs_shadow != NULL && cs_chk->vs_shadow_skin_inst == NULL) use_skin = 0;
        } else {
            if (cs_chk->vs_skin_inst == NULL) use_skin = 0;
        }
        if (active_c3d_tang && cs_chk->il_skin_tang == NULL) use_skin = 0;
    }
    if (use_skin && !active_c3d_tang && c->il3d_skin == NULL) use_skin = 0;
    ID3D11InputLayout *chosen_il = use_skin
        ? (active_c3d_tang ? c->shaders_3d[c->c3d_slot].il_skin_tang : c->il3d_skin)
        : (active_c3d_tang ? c->shaders_3d[c->c3d_slot].il_tang : (is_3d ? c->il3d : c->il2d));
    win_sh_set_il(c, chosen_il);
    if (active_c3d_tang) {
        UINT tb_off = 0u;
        ID3D11Buffer *tb = win_resolve_tang_buf(c, draw_verts, use_static, static_tb, static_tang_count, &tb_off);
        c->pending_tang_count = 0u;
        if (tb == NULL) return 0;
        if (use_skin) {
            ID3D11Buffer *vbs[3] = { vb, tb, static_sb };
            UINT strides[3] = { stride, 16u, 20u };
            UINT offsets[3] = { dyn_vb_off, tb_off, 0u };
            win_sh_set_vb(c, 0u, 3u, vbs, strides, offsets);
        } else {
            ID3D11Buffer *vbs[2] = { vb, tb };
            UINT strides[2] = { stride, 16u };
            UINT offsets[2] = { dyn_vb_off, tb_off };
            win_sh_set_vb(c, 0u, 2u, vbs, strides, offsets);
        }
    } else {
        if (is_3d) c->pending_tang_count = 0u;
        if (use_skin) {
            ID3D11Buffer *vbs[3] = { vb, NULL, static_sb };
            UINT strides[3] = { stride, 0u, 20u };
            UINT offsets[3] = { dyn_vb_off, 0u, 0u };
            win_sh_set_vb(c, 0u, 3u, vbs, strides, offsets);
        } else {
            win_sh_set_vb(c, 0u, 1u, &vb, &stride, &dyn_vb_off);
        }
    }
    if (use_skin) {
        (void)win_update_cb(c, c->cb_bones, c->pending_skin_bones, 4096u);
        win_sh_set_vs_cbs(c, 4u, 1u, &c->cb_bones);
    }
    win_sh_set_ib(c, ib, dyn_ib_off);

    if (depth_only) {
        const FletchWinEnvShadowUniforms *senv = (c->shadow_csm && c->shadow_cascade) ? &c->shadow_vp1 : &c->env3d;
        int use_c3d_sh = (c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
            c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen &&
            c->shaders_3d[c->c3d_slot].vs_shadow != NULL);
        if (use_c3d_sh) {
            FletchWinShader3DSlot *cs = &c->shaders_3d[c->c3d_slot];
            FletchWinShader3DScene sc_sh = c->c3d_scene;
            memcpy(sc_sh.vp, senv->light_vp, sizeof(sc_sh.vp));
            (void)win_update_cb(c, c->cb_c3d_scene, &sc_sh, sizeof(sc_sh));
            if (!c->sh.c3d_params_valid || memcmp(c->sh.c3d_params_cache, c->c3d_params, 1024u) != 0) {
                if (win_update_cb(c, c->cb_c3d_params, c->c3d_params, 1024u)) {
                    memcpy(c->sh.c3d_params_cache, c->c3d_params, 1024u);
                    c->sh.c3d_params_valid = 1u;
                }
            }
            ID3D11Buffer *scbs[2] = { c->cb_c3d_scene, c->cb_c3d_params };
            win_sh_set_vs(c, (use_skin && cs->vs_shadow_skin_inst != NULL) ? cs->vs_shadow_skin_inst : ((instanced && cs->vs_shadow_inst != NULL) ? cs->vs_shadow_inst : cs->vs_shadow));
            win_sh_set_ps(c, NULL);
            win_sh_set_vs_cbs(c, 0u, 2u, scbs);
            ID3D11ShaderResourceView *aux_srvs[8];
            ID3D11SamplerState *aux_smps[8];
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                aux_srvs[ai] = c->white_srv;
                aux_smps[ai] = c->samplers[0];
                if (c->c3d_aux_gen[ai] != 0u && c->c3d_aux_slot[ai] < c->tex_len &&
                    !win_is_active_rt_tex(c, c->c3d_aux_slot[ai], c->c3d_aux_gen[ai]) &&
                    c->tex[c->c3d_aux_slot[ai]].alive && c->tex[c->c3d_aux_slot[ai]].gen == c->c3d_aux_gen[ai] &&
                    !c->tex[c->c3d_aux_slot[ai]].is_depth &&
                    c->tex[c->c3d_aux_slot[ai]].srv != NULL && c->tex[c->c3d_aux_slot[ai]].tex != c->shadow_tex) {
                    aux_srvs[ai] = c->tex[c->c3d_aux_slot[ai]].srv;
                    aux_smps[ai] = win_tex_sampler(c, &c->tex[c->c3d_aux_slot[ai]]);
                }
            }
            win_sh_set_vs_srvs(c, 3u, 8u, aux_srvs);
            win_sh_set_vs_smps(c, 2u, 8u, aux_smps);
        } else {
            (void)win_update_cb(c, c->cb_env, senv, sizeof(*senv));
            c->env_dirty = 1;
            c->env_cb_mode = -1;
            win_sh_set_vs(c, use_skin ? c->vs_shadow_skin_inst : (instanced ? c->vs_shadow_inst : c->vs_shadow));
            win_sh_set_ps(c, NULL);
            win_sh_set_vs_cbs(c, 1u, 1u, &c->cb_env);
        }
        if (instanced) {
            win_sh_set_vs_srvs(c, 2u, 1u, &inst_srv);
        }
        for (size_t i = 0u; i < cmd_count; i++) {
            if (instanced) {
                ID3D11DeviceContext_DrawIndexedInstanced(c->ic, cmds[i].index_count, (UINT)instance_count, cmds[i].first_index, 0, 0u);
            } else {
                ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
            }
        }
    } else if (is_3d) {
        int use_c3d = (c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
            c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen);
        int pbr_flags = (uniforms != NULL) ? (int)(uniforms->camera_pos[3] + 0.5f) : 0;
        if (use_c3d) {
            FletchWinShader3DSlot *cs = &c->shaders_3d[c->c3d_slot];
            FletchWinShader3DScene sc_copy = c->c3d_scene;
            sc_copy.env_params[0] = win_active_is_hdr(c) ? 65504.0f : 1.0f;
            (void)win_update_cb(c, c->cb_c3d_scene, &sc_copy, sizeof(sc_copy));
            if (!c->sh.c3d_params_valid || memcmp(c->sh.c3d_params_cache, c->c3d_params, 1024u) != 0) {
                if (win_update_cb(c, c->cb_c3d_params, c->c3d_params, 1024u)) {
                    memcpy(c->sh.c3d_params_cache, c->c3d_params, 1024u);
                    c->sh.c3d_params_valid = 1u;
                }
            }
            ID3D11ShaderResourceView *c_env_srv = c->white_srv;
            int c_has_env = 0;
            if (c->env_map_gen != 0u && c->env_map_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->env_map_slot, c->env_map_gen) &&
                c->tex[c->env_map_slot].alive && c->tex[c->env_map_slot].gen == c->env_map_gen && !c->tex[c->env_map_slot].is_depth && c->tex[c->env_map_slot].srv != NULL) {
                c_env_srv = c->tex[c->env_map_slot].srv;
                c_has_env = 1;
            }
            int c_mode = c_has_env ? 2 : 0;
            if (c->env_dirty || c->env_cb_mode != c_mode) {
                FletchWinEnvShadowUniforms c_env_copy = c->env3d;
                if (c_has_env) {
                    c_env_copy.sky_zenith[3] = (c_env_copy.sky_zenith[3] > 0.5f) ? 2.0f : -1.0f;
                }
                (void)win_update_cb(c, c->cb_env, &c_env_copy, sizeof(c_env_copy));
                c->env_cb_mode = c_mode;
                c->env_dirty = 0;
            }
            win_sh_set_ps_srvs(c, 12u, 1u, &c_env_srv);
            win_sh_set_ps_smps(c, 10u, 1u, &c->env_sampler);
            if (c->ext_dirty || c->ext_cb_w != (float)aw || c->ext_cb_h != (float)ah) {
                FletchWinExt3DUniforms ext_copy = c->ext3d;
                ext_copy.extra_meta[2] = (float)aw;
                ext_copy.extra_meta[3] = (float)ah;
                (void)win_update_cb(c, c->cb_ext3d, &ext_copy, sizeof(ext_copy));
                c->ext_cb_w = (float)aw;
                c->ext_cb_h = (float)ah;
                c->ext_dirty = 0;
            }
            ID3D11Buffer *cbs[4] = { c->cb_c3d_scene, c->cb_c3d_params, c->cb_env, c->cb_ext3d };
            win_sh_set_vs(c, (use_skin && cs->vs_skin_inst != NULL) ? cs->vs_skin_inst : (instanced ? cs->vs_inst : cs->vs));
            win_sh_set_ps(c, cs->ps);
            win_sh_set_vs_cbs(c, 0u, 4u, cbs);
            win_sh_set_ps_cbs(c, 0u, 4u, cbs);
            ID3D11ShaderResourceView *aux_srvs[8];
            ID3D11SamplerState *aux_smps[8];
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                aux_srvs[ai] = c->white_srv;
                aux_smps[ai] = c->samplers[0];
                if (c->c3d_aux_gen[ai] != 0u && c->c3d_aux_slot[ai] < c->tex_len &&
                    !win_is_active_rt_tex(c, c->c3d_aux_slot[ai], c->c3d_aux_gen[ai]) &&
                    c->tex[c->c3d_aux_slot[ai]].alive && c->tex[c->c3d_aux_slot[ai]].gen == c->c3d_aux_gen[ai] &&
                    !c->tex[c->c3d_aux_slot[ai]].is_depth &&
                    c->tex[c->c3d_aux_slot[ai]].srv != NULL) {
                    FletchWinTexSlot *ats = &c->tex[c->c3d_aux_slot[ai]];
                    aux_srvs[ai] = ats->srv;
                    aux_smps[ai] = win_tex_sampler(c, ats);
                }
            }
            win_sh_set_vs_srvs(c, 3u, 8u, aux_srvs);
            win_sh_set_vs_smps(c, 2u, 8u, aux_smps);
            win_sh_set_ps_srvs(c, 3u, 8u, aux_srvs);
            win_sh_set_ps_smps(c, 2u, 8u, aux_smps);
            ID3D11ShaderResourceView *sd_srv = c->dummy_shadow_srv;
            if (c->c3d_depth_gen != 0u && c->c3d_depth_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->c3d_depth_slot, c->c3d_depth_gen)) {
                FletchWinTexSlot *dts = &c->tex[c->c3d_depth_slot];
                if (dts->alive && dts->gen == c->c3d_depth_gen && dts->is_depth && dts->srv != NULL) {
                    sd_srv = dts->srv;
                }
            }
            win_sh_set_ps_srvs(c, 11u, 1u, &sd_srv);
        } else {
            FletchWinUniforms3D u_copy = *uniforms;
            u_copy.l3_cone[3] = win_active_is_hdr(c) ? 1.0f : 0.0f;
            (void)win_update_cb(c, c->cb3d, &u_copy, sizeof(u_copy));
            ID3D11ShaderResourceView *env_srv = c->white_srv;
            int has_env_tex = 0;
            if (c->env_map_gen != 0u && c->env_map_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->env_map_slot, c->env_map_gen) &&
                c->tex[c->env_map_slot].alive && c->tex[c->env_map_slot].gen == c->env_map_gen && !c->tex[c->env_map_slot].is_depth && c->tex[c->env_map_slot].srv != NULL) {
                env_srv = c->tex[c->env_map_slot].srv;
                has_env_tex = 1;
            }
            int b_mode = has_env_tex ? 1 : 0;
            if (c->env_dirty || c->env_cb_mode != b_mode) {
                FletchWinEnvShadowUniforms env_copy = c->env3d;
                if (has_env_tex && env_copy.sky_zenith[3] > 0.5f) {
                    env_copy.sky_zenith[3] = 2.0f;
                }
                (void)win_update_cb(c, c->cb_env, &env_copy, sizeof(env_copy));
                c->env_cb_mode = b_mode;
                c->env_dirty = 0;
            }
            win_sh_set_ps_srvs(c, 6u, 1u, &env_srv);
            win_sh_set_ps_smps(c, 5u, 1u, &c->env_sampler);
            if (c->ext_dirty || c->ext_cb_w != (float)aw || c->ext_cb_h != (float)ah) {
                FletchWinExt3DUniforms ext_copy = c->ext3d;
                ext_copy.extra_meta[2] = (float)aw;
                ext_copy.extra_meta[3] = (float)ah;
                (void)win_update_cb(c, c->cb_ext3d, &ext_copy, sizeof(ext_copy));
                c->ext_cb_w = (float)aw;
                c->ext_cb_h = (float)ah;
                c->ext_dirty = 0;
            }
            ID3D11Buffer *cbs[3] = { c->cb3d, c->cb_env, c->cb_ext3d };
            win_sh_set_vs(c, use_skin ? c->vs3d_skin_inst : (instanced ? c->vs3d_inst : c->vs3d));
            win_sh_set_ps(c, (bm == 4u && c->ps3d_opaque != NULL) ? c->ps3d_opaque : c->ps3d);
            win_sh_set_vs_cbs(c, 0u, 3u, cbs);
            win_sh_set_ps_cbs(c, 0u, 3u, cbs);
        }
        if (instanced) {
            win_sh_set_vs_srvs(c, 2u, 1u, &inst_srv);
        }
        ID3D11ShaderResourceView *sh_srv = (!c->shadow_active && c->env3d.shadow_params[0] > 0.5f && c->shadow_srv != NULL) ? c->shadow_srv : c->dummy_shadow_srv;
        win_sh_set_ps_srvs(c, 1u, 1u, &sh_srv);
        if (!use_c3d && pbr_flags != 0) {
            ID3D11ShaderResourceView *pbr_srvs[3] = { c->white_srv, c->white_srv, c->white_srv };
            ID3D11SamplerState *pbr_smps[3] = { c->samplers[0], c->samplers[0], c->samplers[0] };
            if ((pbr_flags & 1) != 0 && c->pbr_normal_gen != 0u && c->pbr_normal_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_normal_slot, c->pbr_normal_gen) &&
                c->tex[c->pbr_normal_slot].alive && c->tex[c->pbr_normal_slot].gen == c->pbr_normal_gen && !c->tex[c->pbr_normal_slot].is_depth && c->tex[c->pbr_normal_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_normal_slot];
                pbr_srvs[0] = pts->srv;
                pbr_smps[0] = win_tex_sampler(c, pts);
            }
            if ((pbr_flags & 2) != 0 && c->pbr_mr_gen != 0u && c->pbr_mr_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_mr_slot, c->pbr_mr_gen) &&
                c->tex[c->pbr_mr_slot].alive && c->tex[c->pbr_mr_slot].gen == c->pbr_mr_gen && !c->tex[c->pbr_mr_slot].is_depth && c->tex[c->pbr_mr_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_mr_slot];
                pbr_srvs[1] = pts->srv;
                pbr_smps[1] = win_tex_sampler(c, pts);
            }
            if ((pbr_flags & 4) != 0 && c->pbr_em_gen != 0u && c->pbr_em_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_em_slot, c->pbr_em_gen) &&
                c->tex[c->pbr_em_slot].alive && c->tex[c->pbr_em_slot].gen == c->pbr_em_gen && !c->tex[c->pbr_em_slot].is_depth && c->tex[c->pbr_em_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_em_slot];
                pbr_srvs[2] = pts->srv;
                pbr_smps[2] = win_tex_sampler(c, pts);
            }
            win_sh_set_ps_srvs(c, 3u, 3u, pbr_srvs);
            win_sh_set_ps_smps(c, 2u, 3u, pbr_smps);
        }
        win_sh_set_ps_smps(c, 1u, 1u, &c->shadow_sampler);
        for (size_t i = 0u; i < cmd_count; i++) {
            ID3D11ShaderResourceView *srv = c->white_srv;
            uint32_t sidx = 0u;
            uint32_t tslot = cmds[i].tex_slot;
            uint32_t tgen = cmds[i].tex_gen;
            if (tgen != 0u && tslot < c->tex_len &&
                !win_is_active_rt_tex(c, tslot, tgen)) {
                FletchWinTexSlot *ts = &c->tex[tslot];
                if (ts->alive && ts->gen == tgen && !ts->is_depth && ts->srv != NULL) {
                    srv = ts->srv;
                    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
                    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
                    sidx = fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai;
                }
            }
            win_sh_set_ps_srvs(c, 0u, 1u, &srv);
            win_sh_set_ps_smps(c, 0u, 1u, &c->samplers[sidx]);
            if (instanced) {
                ID3D11DeviceContext_DrawIndexedInstanced(c->ic, cmds[i].index_count, (UINT)instance_count, cmds[i].first_index, 0, 0u);
            } else {
                ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
            }
        }
    } else {
        if (!c->sh.cb2d_valid || c->sh.cb2d_w != (float)aw || c->sh.cb2d_h != (float)ah) {
            FletchWinUniforms2D u2;
            u2.viewport_w = (float)aw; u2.viewport_h = (float)ah; u2.pad0 = 0.0f; u2.pad1 = 0.0f;
            if (win_update_cb(c, c->cb2d, &u2, sizeof(u2))) {
                c->sh.cb2d_valid = 1u;
                c->sh.cb2d_w = (float)aw;
                c->sh.cb2d_h = (float)ah;
            }
        }
        win_sh_set_vs(c, c->vs2d);
        win_sh_set_ps(c, c->ps);
        win_sh_set_vs_cbs(c, 0u, 1u, &c->cb2d);
        for (size_t i = 0u; i < cmd_count; i++) {
            ID3D11ShaderResourceView *srv = c->white_srv;
            uint32_t sidx = 0u;
            uint32_t tslot = cmds[i].tex_slot;
            uint32_t tgen = cmds[i].tex_gen;
            if (tgen != 0u && tslot < c->tex_len &&
                !win_is_active_rt_tex(c, tslot, tgen)) {
                FletchWinTexSlot *ts = &c->tex[tslot];
                if (ts->alive && ts->gen == tgen && !ts->is_depth && ts->srv != NULL) {
                    srv = ts->srv;
                    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
                    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
                    sidx = fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai;
                }
            }
            win_sh_set_ps_srvs(c, 0u, 1u, &srv);
            win_sh_set_ps_smps(c, 0u, 1u, &c->samplers[sidx]);
            ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
        }
    }

    return 1;
}

static inline FletchWinVertex2D win_apply_cam2d(const FletchWinCtx *c, FletchWinVertex2D v) {
    float dx = (v.px - c->cam2d_tx) * c->cam2d_zoom;
    float dy = (v.py - c->cam2d_ty) * c->cam2d_zoom;
    v.px = dx * c->cam2d_cos - dy * c->cam2d_sin + c->cam2d_ox;
    v.py = dx * c->cam2d_sin + dy * c->cam2d_cos + c->cam2d_oy;
    return v;
}

static int win_reserve_2d_cpu(FletchWinCtx *c, size_t add_v, size_t add_i) {
    if (c->staged_2d_vlen > SIZE_MAX - add_v || c->staged_2d_ilen > SIZE_MAX - add_i) return 0;
    size_t need_v = c->staged_2d_vlen + add_v;
    if (need_v > c->staged_2d_vcap) {
        if (need_v > SIZE_MAX / sizeof(FletchWinVertex2D)) return 0;
        size_t max_v = SIZE_MAX / sizeof(FletchWinVertex2D);
        size_t nc = c->staged_2d_vcap == 0u ? 1024u : c->staged_2d_vcap;
        while (nc < need_v) {
            if (nc > max_v / 2u) { nc = need_v; break; }
            nc *= 2u;
        }
        FletchWinVertex2D *nv = realloc(c->staged_2d_verts, nc * sizeof(FletchWinVertex2D));
        if (nv == NULL) return 0;
        c->staged_2d_verts = nv;
        c->staged_2d_vcap = nc;
    }
    size_t need_i = c->staged_2d_ilen + add_i;
    if (need_i > c->staged_2d_icap) {
        if (need_i > SIZE_MAX / sizeof(uint32_t)) return 0;
        size_t max_i = SIZE_MAX / sizeof(uint32_t);
        size_t nc = c->staged_2d_icap == 0u ? 2048u : c->staged_2d_icap;
        while (nc < need_i) {
            if (nc > max_i / 2u) { nc = need_i; break; }
            nc *= 2u;
        }
        uint32_t *ni = realloc(c->staged_2d_indices, nc * sizeof(uint32_t));
        if (ni == NULL) return 0;
        c->staged_2d_indices = ni;
        c->staged_2d_icap = nc;
    }
    return 1;
}

static int win_append_2d_cmd(FletchWinCtx *c, uint32_t tex_slot, uint32_t tex_gen, uint32_t added_indices) {
    if (added_indices == 0u) return 1;
    if (c->staged_2d_clen > 0u) {
        FletchWinDrawCmd *last = &c->staged_2d_cmds[c->staged_2d_clen - 1u];
        if (last->tex_slot == tex_slot && last->tex_gen == tex_gen) {
            last->index_count += added_indices;
            return 1;
        }
    }
    if (c->staged_2d_clen >= c->staged_2d_ccap) {
        size_t max_c = SIZE_MAX / sizeof(FletchWinDrawCmd);
        if (c->staged_2d_clen >= max_c) return 0;
        size_t nc = c->staged_2d_ccap == 0u ? 256u : (c->staged_2d_ccap > max_c / 2u ? max_c : c->staged_2d_ccap * 2u);
        FletchWinDrawCmd *nd = realloc(c->staged_2d_cmds, nc * sizeof(FletchWinDrawCmd));
        if (nd == NULL) return 0;
        c->staged_2d_cmds = nd;
        c->staged_2d_ccap = nc;
    }
    FletchWinDrawCmd cmd;
    cmd.first_index = (uint32_t)(c->staged_2d_ilen - (size_t)added_indices);
    cmd.index_count = added_indices;
    cmd.tex_slot = tex_slot;
    cmd.tex_gen = tex_gen;
    c->staged_2d_cmds[c->staged_2d_clen++] = cmd;
    return 1;
}

void fletch_win_set_camera_2d(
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
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->cam2d_active = 1;
    c->cam2d_tx = target_x;
    c->cam2d_ty = target_y;
    c->cam2d_ox = offset_x;
    c->cam2d_oy = offset_y;
    c->cam2d_zoom = zoom;
    c->cam2d_sin = rot_sin;
    c->cam2d_cos = rot_cos;
}

void fletch_win_clear_camera_2d(uint64_t handle) {
    if (handle == 0u) return;
    ((FletchWinCtx *)(uintptr_t)handle)->cam2d_active = 0;
}

static void win_clear_2d_geometry(FletchWinCtx *c) {
    c->staged_2d_vlen = 0u;
    c->staged_2d_ilen = 0u;
    c->staged_2d_clen = 0u;
}

void fletch_win_clear_2d(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    win_clear_2d_geometry(c);
    c->cam2d_active = 0;
}

int32_t fletch_win_push_triangle_2d(
    uint64_t handle,
    const FletchWinVertex2D *v0,
    const FletchWinVertex2D *v1,
    const FletchWinVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (c->staged_2d_vlen > (size_t)UINT32_MAX - 3u || c->staged_2d_ilen > (size_t)UINT32_MAX - 3u) return 0;
    if (!win_reserve_2d_cpu(c, 3u, 3u)) return 0;
    uint32_t base = (uint32_t)c->staged_2d_vlen;
    FletchWinVertex2D *dv = c->staged_2d_verts + c->staged_2d_vlen;
    uint32_t *di = c->staged_2d_indices + c->staged_2d_ilen;
    if (c->cam2d_active) {
        dv[0] = win_apply_cam2d(c, *v0);
        dv[1] = win_apply_cam2d(c, *v1);
        dv[2] = win_apply_cam2d(c, *v2);
    } else {
        dv[0] = *v0; dv[1] = *v1; dv[2] = *v2;
    }
    di[0] = base; di[1] = base + 1u; di[2] = base + 2u;
    c->staged_2d_vlen += 3u;
    c->staged_2d_ilen += 3u;
    return win_append_2d_cmd(c, tex_slot, tex_gen, 3u);
}

int32_t fletch_win_push_quad_2d(
    uint64_t handle,
    const FletchWinVertex2D *v0,
    const FletchWinVertex2D *v1,
    const FletchWinVertex2D *v2,
    const FletchWinVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL || v3 == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (c->staged_2d_vlen > (size_t)UINT32_MAX - 4u || c->staged_2d_ilen > (size_t)UINT32_MAX - 6u) return 0;
    if (!win_reserve_2d_cpu(c, 4u, 6u)) return 0;
    uint32_t base = (uint32_t)c->staged_2d_vlen;
    FletchWinVertex2D *dv = c->staged_2d_verts + c->staged_2d_vlen;
    uint32_t *di = c->staged_2d_indices + c->staged_2d_ilen;
    if (c->cam2d_active) {
        dv[0] = win_apply_cam2d(c, *v0);
        dv[1] = win_apply_cam2d(c, *v1);
        dv[2] = win_apply_cam2d(c, *v2);
        dv[3] = win_apply_cam2d(c, *v3);
    } else {
        dv[0] = *v0; dv[1] = *v1; dv[2] = *v2; dv[3] = *v3;
    }
    di[0] = base; di[1] = base + 1u; di[2] = base + 2u;
    di[3] = base; di[4] = base + 2u; di[5] = base + 3u;
    c->staged_2d_vlen += 4u;
    c->staged_2d_ilen += 6u;
    return win_append_2d_cmd(c, tex_slot, tex_gen, 6u);
}

int32_t fletch_win_push_mesh_2d(
    uint64_t handle,
    const FletchWinVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u) return 1;
    if (index_count < 3u || (index_count % 3u) != 0u) return 0;
    if (verts == NULL || indices == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > (size_t)UINT32_MAX || index_count > (size_t)UINT32_MAX) return 0;
    if (c->staged_2d_vlen > (size_t)UINT32_MAX - vert_count || c->staged_2d_ilen > (size_t)UINT32_MAX - index_count) return 0;
    if (!win_reserve_2d_cpu(c, vert_count, index_count)) return 0;
    uint32_t base = (uint32_t)c->staged_2d_vlen;
    FletchWinVertex2D *dv = c->staged_2d_verts + c->staged_2d_vlen;
    uint32_t *di = c->staged_2d_indices + c->staged_2d_ilen;
    uint32_t max_i = 0u;
    for (size_t i = 0u; i < index_count; i++) {
        uint32_t ix = indices[i];
        if (ix > max_i) max_i = ix;
        di[i] = base + ix;
    }
    if ((size_t)max_i >= vert_count) return 0;
    if (c->cam2d_active) {
        for (size_t i = 0u; i < vert_count; i++) dv[i] = win_apply_cam2d(c, verts[i]);
    } else {
        memcpy(dv, verts, vert_count * sizeof(FletchWinVertex2D));
    }
    c->staged_2d_vlen += vert_count;
    c->staged_2d_ilen += index_count;
    return win_append_2d_cmd(c, tex_slot, tex_gen, (uint32_t)index_count);
}

int32_t fletch_win_flush_2d(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->staged_2d_ilen == 0u || c->staged_2d_clen == 0u) return 1;
    if (!c->d3d_ready) { fletch_win_clear_2d(handle); return 0; }
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) { fletch_win_clear_2d(handle); return 0; }
    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)aw; sc.bottom = (LONG)ah;
    if (c->scissor_enabled) {
        int64_t x0 = c->scissor_x < 0 ? 0 : (int64_t)c->scissor_x;
        int64_t y0 = c->scissor_y < 0 ? 0 : (int64_t)c->scissor_y;
        int64_t x1 = (int64_t)c->scissor_x + (int64_t)c->scissor_w;
        int64_t y1 = (int64_t)c->scissor_y + (int64_t)c->scissor_h;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) { fletch_win_clear_2d(handle); return 1; }
        sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;
    }
    if (c->staged_2d_vlen > SIZE_MAX / sizeof(FletchWinVertex2D) || c->staged_2d_ilen > SIZE_MAX / sizeof(uint32_t)) {
        fletch_win_clear_2d(handle); return 0;
    }
    size_t vbytes = c->staged_2d_vlen * sizeof(FletchWinVertex2D);
    size_t ibytes = c->staged_2d_ilen * sizeof(uint32_t);
    int vb_rec = 0, ib_rec = 0;
    if (!win_ensure_dyn_buf(c, &c->ring_vb2d, &c->ring_vb2d_cap, vbytes, D3D11_BIND_VERTEX_BUFFER, 0u, 0u, &vb_rec) ||
        !win_ensure_dyn_buf(c, &c->ring_ib2d, &c->ring_ib2d_cap, ibytes, D3D11_BIND_INDEX_BUFFER, 0u, 0u, &ib_rec)) {
        fletch_win_clear_2d(handle); return 0;
    }
    if (vb_rec) c->ring_vb2d_off = 0u;
    if (ib_rec) c->ring_ib2d_off = 0u;
    int do_discard = (c->ring_2d_need_discard || vb_rec || ib_rec ||
        c->ring_vb2d_off > c->ring_vb2d_cap || vbytes > c->ring_vb2d_cap - c->ring_vb2d_off ||
        c->ring_ib2d_off > c->ring_ib2d_cap || ibytes > c->ring_ib2d_cap - c->ring_ib2d_off) ? 1 : 0;
    size_t voff = do_discard ? 0u : c->ring_vb2d_off;
    size_t ioff = do_discard ? 0u : c->ring_ib2d_off;
    D3D11_MAP map_mode = do_discard ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE;
    D3D11_MAPPED_SUBRESOURCE mv, mi;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)c->ring_vb2d, 0u, map_mode, 0u, &mv)) || mv.pData == NULL) {
        fletch_win_clear_2d(handle); return 0;
    }
    memcpy((uint8_t *)mv.pData + voff, c->staged_2d_verts, vbytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)c->ring_vb2d, 0u);
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)c->ring_ib2d, 0u, map_mode, 0u, &mi)) || mi.pData == NULL) {
        c->ring_2d_need_discard = 1;
        fletch_win_clear_2d(handle); return 0;
    }
    memcpy((uint8_t *)mi.pData + ioff, c->staged_2d_indices, ibytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)c->ring_ib2d, 0u);
    size_t v_end = voff + vbytes;
    size_t i_end = ioff + ibytes;
    if (v_end > SIZE_MAX - 15u || i_end > SIZE_MAX - 15u) {
        c->ring_vb2d_off = 0u;
        c->ring_ib2d_off = 0u;
        c->ring_2d_need_discard = 1;
    } else {
        c->ring_vb2d_off = (v_end + 15u) & ~(size_t)15u;
        c->ring_ib2d_off = (i_end + 15u) & ~(size_t)15u;
        c->ring_2d_need_discard = 0;
    }

    win_sh_set_rt(c, 1u, rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    win_sh_set_vp(c, vp);
    win_sh_set_sc(c, sc);
    win_sh_set_rs(c, c->rs);
    uint32_t sm2 = c->stencil_mode <= 4u ? c->stencil_mode : 0u;
    uint32_t bm = (sm2 == 1u) ? 7u : (c->blend_mode < 7u ? c->blend_mode : 0u);
    win_sh_set_blend(c, c->blend[bm]);
    win_sh_set_dss(c, c->ds2d_stencil[sm2], c->stencil_ref);
    win_sh_set_topo(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    win_sh_set_il(c, c->il2d);
    UINT stride = (UINT)sizeof(FletchWinVertex2D);
    UINT vb_offset = (UINT)voff;
    win_sh_set_vb(c, 0u, 1u, &c->ring_vb2d, &stride, &vb_offset);
    win_sh_set_ib(c, c->ring_ib2d, (UINT)ioff);
    if (!c->sh.cb2d_valid || c->sh.cb2d_w != (float)aw || c->sh.cb2d_h != (float)ah) {
        FletchWinUniforms2D u2;
        u2.viewport_w = (float)aw; u2.viewport_h = (float)ah; u2.pad0 = 0.0f; u2.pad1 = 0.0f;
        if (win_update_cb(c, c->cb2d, &u2, sizeof(u2))) {
            c->sh.cb2d_valid = 1u;
            c->sh.cb2d_w = (float)aw;
            c->sh.cb2d_h = (float)ah;
        }
    }
    win_sh_set_vs(c, c->vs2d);
    win_sh_set_ps(c, c->ps);
    win_sh_set_vs_cbs(c, 0u, 1u, &c->cb2d);
    for (size_t i = 0u; i < c->staged_2d_clen; i++) {
        ID3D11ShaderResourceView *srv = c->white_srv;
        uint32_t sidx = 0u;
        uint32_t tslot = c->staged_2d_cmds[i].tex_slot;
        uint32_t tgen = c->staged_2d_cmds[i].tex_gen;
        if (tgen != 0u && tslot < c->tex_len && !win_is_active_rt_tex(c, tslot, tgen)) {
            FletchWinTexSlot *ts = &c->tex[tslot];
            if (ts->alive && ts->gen == tgen && !ts->is_depth && ts->srv != NULL) {
                srv = ts->srv;
                uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
                uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
                sidx = fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai;
            }
        }
        win_sh_set_ps_srvs(c, 0u, 1u, &srv);
        win_sh_set_ps_smps(c, 0u, 1u, &c->samplers[sidx]);
        ID3D11DeviceContext_DrawIndexed(c->ic, c->staged_2d_cmds[i].index_count, c->staged_2d_cmds[i].first_index, 0);
    }
    win_clear_2d_geometry(c);
    return 1;
}

int32_t fletch_win_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->d3d_ready && c->swap != NULL && c->rtv == NULL && c->width > 0u && c->height > 0u) {
        HRESULT hr = IDXGISwapChain_ResizeBuffers(c->swap, 0u, c->width, c->height, DXGI_FORMAT_UNKNOWN, 0u);
        if (FAILED(hr)) {
            if (win_hr_device_lost(hr)) {
                c->d3d_ready = 0;
            }
            return 0;
        }
        if (!win_create_main_targets(c, c->width, c->height)) {
            return 0;
        }
    }
    fletch_win_clear_2d(handle);
    c->ring_2d_need_discard = 1;
    c->dyn_vb_need_discard = 1;
    c->dyn_ib_need_discard = 1;
    c->dyn_tb_need_discard = 1;
    c->vb_sh_quad_need_discard = 1;
    win_reset_state_shadow(c);
    win_reset_cb_caches(c);
    c->clear_rgba[0] = r; c->clear_rgba[1] = g; c->clear_rgba[2] = b; c->clear_rgba[3] = a;
    return fletch_win_clear_active(handle, r, g, b, a);
}

int32_t fletch_win_submit_batch(
    uint64_t handle,
    const FletchWinVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex2D)) return 0;
    return win_submit_common(c, 0, verts, vert_count * sizeof(FletchWinVertex2D), (UINT)sizeof(FletchWinVertex2D), indices, index_count, cmds, cmd_count, NULL, 0u, NULL, NULL, NULL, NULL, 0u, NULL, 0u);
}

int32_t fletch_win_submit_batch_3d(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D)) return 0;
    return win_submit_common(c, 1, verts, vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, NULL, NULL, NULL, 0u, NULL, 0u);
}

int32_t fletch_win_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    uint32_t sz = map_size < 32u ? 32u : (map_size > 2048u ? 2048u : map_size);
    (void)fletch_win_flush_2d(handle);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    if (c->shadow_tex == NULL || c->shadow_w != sz || c->shadow_h != sz) {
        if (c->shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->shadow_srv); c->shadow_srv = NULL; }
        if (c->shadow_dsv != NULL) { ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL; }
        if (c->shadow_tex != NULL) { ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL; }
        c->shadow_size = 0u;
        D3D11_TEXTURE2D_DESC td;
        memset(&td, 0, sizeof(td));
        td.Width = sz; td.Height = sz; td.MipLevels = 1u; td.ArraySize = 1u;
        td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1u;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &c->shadow_tex))) {
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
        memset(&dsvd, 0, sizeof(dsvd));
        dsvd.Format = DXGI_FORMAT_D32_FLOAT;
        dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)c->shadow_tex, &dsvd, &c->shadow_dsv))) {
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
        memset(&srvd, 0, sizeof(srvd));
        srvd.Format = DXGI_FORMAT_R32_FLOAT;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MostDetailedMip = 0u;
        srvd.Texture2D.MipLevels = 1u;
        if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->shadow_tex, &srvd, &c->shadow_srv))) {
            ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL;
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        c->shadow_size = sz; c->shadow_w = sz; c->shadow_h = sz;
    }
    c->shadow_csm = 0; c->shadow_cascade = 0u;
    c->env3d = *env;
    c->env_dirty = 1;
    c->shadow_active = 1;
    ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    return 1;
}

int32_t fletch_win_shadow_end(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_reset_state_shadow(c);
    c->shadow_active = 0;
    return 1;
}

void fletch_win_shadow_clear(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->shadow_active = 0;
    c->shadow_csm = 0;
    c->shadow_cascade = 0u;
    c->env3d.shadow_params[0] = 0.0f;
    c->ext3d.csm_params[0] = 0.0f;
    c->env_dirty = 1;
    c->ext_dirty = 1;
    if (c->d3d_ready && c->shadow_dsv != NULL) {
        win_unbind_ps_srvs(c);
        win_unbind_vs_srvs(c);
        win_reset_state_shadow(c);
        ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    }
}

void fletch_win_set_env_3d(uint64_t handle, const FletchWinEnvShadowUniforms *env) {
    if (handle == 0u || env == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->env3d = *env;
    c->env_dirty = 1;
}

void fletch_win_set_ext_3d(uint64_t handle, const FletchWinExt3DUniforms *ext) {
    if (handle == 0u || ext == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->ext3d = *ext;
    c->ext_dirty = 1;
}

int32_t fletch_win_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    uint32_t sz = map_size < 32u ? 32u : (map_size > 2048u ? 2048u : map_size);
    uint32_t aw = sz * 2u;
    (void)fletch_win_flush_2d(handle);
    win_unbind_ps_srvs(c);
    win_reset_state_shadow(c);
    int need_clear = (cascade == 0u) ? 1 : 0;
    if (c->shadow_tex == NULL || c->shadow_w != aw || c->shadow_h != sz) {
        if (c->shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->shadow_srv); c->shadow_srv = NULL; }
        if (c->shadow_dsv != NULL) { ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL; }
        if (c->shadow_tex != NULL) { ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL; }
        c->shadow_size = 0u; c->shadow_w = 0u; c->shadow_h = 0u;
        D3D11_TEXTURE2D_DESC td;
        memset(&td, 0, sizeof(td));
        td.Width = aw; td.Height = sz; td.MipLevels = 1u; td.ArraySize = 1u;
        td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1u;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &c->shadow_tex))) {
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1; c->ext3d.csm_params[0] = 0.0f; c->ext_dirty = 1;
            return 0;
        }
        D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
        memset(&dsvd, 0, sizeof(dsvd));
        dsvd.Format = DXGI_FORMAT_D32_FLOAT;
        dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)c->shadow_tex, &dsvd, &c->shadow_dsv))) {
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1; c->ext3d.csm_params[0] = 0.0f; c->ext_dirty = 1;
            return 0;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
        memset(&srvd, 0, sizeof(srvd));
        srvd.Format = DXGI_FORMAT_R32_FLOAT;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MostDetailedMip = 0u;
        srvd.Texture2D.MipLevels = 1u;
        if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->shadow_tex, &srvd, &c->shadow_srv))) {
            ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL;
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1; c->ext3d.csm_params[0] = 0.0f; c->ext_dirty = 1;
            return 0;
        }
        c->shadow_size = sz; c->shadow_w = aw; c->shadow_h = sz;
        need_clear = 1;
    }
    if (cascade == 0u) {
        c->env3d = *env;
        c->env_dirty = 1;
        c->shadow_cascade = 0u;
    } else {
        c->shadow_vp1 = *env;
        c->shadow_cascade = 1u;
    }
    c->shadow_csm = 1;
    c->shadow_active = 1;
    if (need_clear) {
        ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    }
    return 1;
}

uint64_t fletch_win_shader3d_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len) {
    if (handle == 0u || hlsl_src == NULL || hlsl_len == 0u || hlsl_len >= 16u * 1024u * 1024u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    FletchWinDxbcBuf vb = {0}, vbi = {0}, vbsi = {0}, vsb = {0}, vsbi = {0}, vsbsi = {0}, pb = {0};
    if (!win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_main", "vs_5_0", "fletch3d.hlsl", 1, &vb)) return 0u;
    if (!win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_inst_main", "vs_5_0", "fletch3d.hlsl", 1, &vbi)) { win_dxbc_release(&vb); return 0u; }
    (void)win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_skin_inst_main", "vs_5_0", "fletch3d.hlsl", 0, &vbsi);
    (void)win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_shadow_main", "vs_5_0", "fletch3d.hlsl", 0, &vsb);
    (void)win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_shadow_inst_main", "vs_5_0", "fletch3d.hlsl", 0, &vsbi);
    (void)win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "vs_shadow_skin_inst_main", "vs_5_0", "fletch3d.hlsl", 0, &vsbsi);
    if (!win_compile_hlsl_cached((const char *)hlsl_src, hlsl_len, NULL, "ps_main", "ps_5_0", "fletch3d.hlsl", 1, &pb)) {
        win_dxbc_release(&vsbsi); win_dxbc_release(&vsbi); win_dxbc_release(&vsb); win_dxbc_release(&vbsi);
        win_dxbc_release(&vb); win_dxbc_release(&vbi); return 0u;
    }
    ID3D11VertexShader *vs = NULL, *vs_inst = NULL, *vs_skin_inst = NULL, *vs_sh = NULL, *vs_sh_inst = NULL, *vs_sh_skin_inst = NULL;
    ID3D11PixelShader *ps = NULL;
    ID3D11InputLayout *il_tang = NULL, *il_skin_tang = NULL;
    int uses_tang = win_hlsl_has_tang_texcoord5(hlsl_src, hlsl_len);
    HRESULT h1 = ID3D11Device_CreateVertexShader(c->dev, vb.ptr, vb.len, NULL, &vs);
    HRESULT h2 = ID3D11Device_CreateVertexShader(c->dev, vbi.ptr, vbi.len, NULL, &vs_inst);
    HRESULT h3 = ID3D11Device_CreatePixelShader(c->dev, pb.ptr, pb.len, NULL, &ps);
    if (vbsi.ptr != NULL) {
        if (!win_check_hr(c, ID3D11Device_CreateVertexShader(c->dev, vbsi.ptr, vbsi.len, NULL, &vs_skin_inst))) vs_skin_inst = NULL;
    }
    if (uses_tang) {
        D3D11_INPUT_ELEMENT_DESC ie3t[5] = {
            { "POSITION", 0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
            { "NORMAL",   0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
            { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 24u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
            { "COLOR",    0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 32u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
            { "TEXCOORD", 5u, DXGI_FORMAT_R32G32B32A32_FLOAT, 1u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        };
        if (!win_check_hr(c, ID3D11Device_CreateInputLayout(c->dev, ie3t, 5u, vb.ptr, vb.len, &il_tang))) {
            il_tang = NULL;
        }
        if (vbsi.ptr != NULL) {
            D3D11_INPUT_ELEMENT_DESC ie3st[7] = {
                { "POSITION",     0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "NORMAL",       0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "TEXCOORD",     0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 24u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "COLOR",        0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 32u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "TEXCOORD",     5u, DXGI_FORMAT_R32G32B32A32_FLOAT, 1u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "BLENDINDICES", 0u, DXGI_FORMAT_R8G8B8A8_UINT, 2u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
                { "BLENDWEIGHT",  0u, DXGI_FORMAT_R32G32B32A32_FLOAT, 2u, 4u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
            };
            if (!win_check_hr(c, ID3D11Device_CreateInputLayout(c->dev, ie3st, 7u, vbsi.ptr, vbsi.len, &il_skin_tang))) {
                il_skin_tang = NULL;
            }
        }
    }
    win_dxbc_release(&vbsi);
    if (vsb.ptr != NULL) {
        if (!win_check_hr(c, ID3D11Device_CreateVertexShader(c->dev, vsb.ptr, vsb.len, NULL, &vs_sh))) vs_sh = NULL;
        win_dxbc_release(&vsb);
    }
    if (vsbi.ptr != NULL) {
        if (!win_check_hr(c, ID3D11Device_CreateVertexShader(c->dev, vsbi.ptr, vsbi.len, NULL, &vs_sh_inst))) vs_sh_inst = NULL;
        win_dxbc_release(&vsbi);
    }
    if (vsbsi.ptr != NULL) {
        if (!win_check_hr(c, ID3D11Device_CreateVertexShader(c->dev, vsbsi.ptr, vsbsi.len, NULL, &vs_sh_skin_inst))) vs_sh_skin_inst = NULL;
        win_dxbc_release(&vsbsi);
    }
    win_dxbc_release(&vb); win_dxbc_release(&vbi); win_dxbc_release(&pb);
    int ok1 = win_check_hr(c, h1);
    int ok2 = win_check_hr(c, h2);
    int ok3 = win_check_hr(c, h3);
    if (!ok1 || !ok2 || !ok3 || vs == NULL || vs_inst == NULL || ps == NULL || (uses_tang && il_tang == NULL)) {
        if (il_skin_tang != NULL) ID3D11InputLayout_Release(il_skin_tang);
        if (il_tang != NULL) ID3D11InputLayout_Release(il_tang);
        if (vs_sh_skin_inst != NULL) ID3D11VertexShader_Release(vs_sh_skin_inst);
        if (vs_sh_inst != NULL) ID3D11VertexShader_Release(vs_sh_inst);
        if (vs_sh != NULL) ID3D11VertexShader_Release(vs_sh);
        if (vs_skin_inst != NULL) ID3D11VertexShader_Release(vs_skin_inst);
        if (vs != NULL) ID3D11VertexShader_Release(vs);
        if (vs_inst != NULL) ID3D11VertexShader_Release(vs_inst);
        if (ps != NULL) ID3D11PixelShader_Release(ps);
        return 0u;
    }
    uint32_t slot = 0u, gen = 1u;
    if (c->sh3d_free_len > 0u) {
        slot = c->sh3d_free[--c->sh3d_free_len];
        gen = c->shaders_3d[slot].gen;
    } else {
        if (c->sh3d_len >= c->sh3d_cap) {
            size_t nc = c->sh3d_cap == 0u ? 16u : c->sh3d_cap * 2u;
            FletchWinShader3DSlot *ns = (FletchWinShader3DSlot *)realloc(c->shaders_3d, nc * sizeof(FletchWinShader3DSlot));
            if (ns == NULL) {
                if (il_skin_tang != NULL) ID3D11InputLayout_Release(il_skin_tang);
                if (il_tang != NULL) ID3D11InputLayout_Release(il_tang);
                if (vs_sh_skin_inst != NULL) ID3D11VertexShader_Release(vs_sh_skin_inst);
                if (vs_sh_inst != NULL) ID3D11VertexShader_Release(vs_sh_inst);
                if (vs_sh != NULL) ID3D11VertexShader_Release(vs_sh);
                if (vs_skin_inst != NULL) ID3D11VertexShader_Release(vs_skin_inst);
                ID3D11VertexShader_Release(vs);
                ID3D11VertexShader_Release(vs_inst);
                ID3D11PixelShader_Release(ps);
                return 0u;
            }
            memset(ns + c->sh3d_cap, 0, (nc - c->sh3d_cap) * sizeof(FletchWinShader3DSlot));
            c->shaders_3d = ns; c->sh3d_cap = nc;
        }
        slot = (uint32_t)c->sh3d_len++;
        gen = 1u;
    }
    c->shaders_3d[slot].vs = vs;
    c->shaders_3d[slot].vs_inst = vs_inst;
    c->shaders_3d[slot].vs_skin_inst = vs_skin_inst;
    c->shaders_3d[slot].vs_shadow = vs_sh;
    c->shaders_3d[slot].vs_shadow_inst = vs_sh_inst;
    c->shaders_3d[slot].vs_shadow_skin_inst = vs_sh_skin_inst;
    c->shaders_3d[slot].ps = ps;
    c->shaders_3d[slot].il_tang = il_tang;
    c->shaders_3d[slot].il_skin_tang = il_skin_tang;
    c->shaders_3d[slot].uses_tangent = uses_tang ? 1u : 0u;
    c->shaders_3d[slot].gen = gen;
    c->shaders_3d[slot].alive = 1u;
    return ((uint64_t)gen << 32) | (uint64_t)slot;
}

int32_t fletch_win_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if ((size_t)slot >= c->sh3d_len) return 0;
    FletchWinShader3DSlot *ss = &c->shaders_3d[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    win_reset_state_shadow(c);
    if (ss->il_skin_tang != NULL) { ID3D11InputLayout_Release(ss->il_skin_tang); ss->il_skin_tang = NULL; }
    if (ss->il_tang != NULL) { ID3D11InputLayout_Release(ss->il_tang); ss->il_tang = NULL; }
    if (ss->ps != NULL) { ID3D11PixelShader_Release(ss->ps); ss->ps = NULL; }
    if (ss->vs_shadow_skin_inst != NULL) { ID3D11VertexShader_Release(ss->vs_shadow_skin_inst); ss->vs_shadow_skin_inst = NULL; }
    if (ss->vs_shadow_inst != NULL) { ID3D11VertexShader_Release(ss->vs_shadow_inst); ss->vs_shadow_inst = NULL; }
    if (ss->vs_shadow != NULL) { ID3D11VertexShader_Release(ss->vs_shadow); ss->vs_shadow = NULL; }
    if (ss->vs_skin_inst != NULL) { ID3D11VertexShader_Release(ss->vs_skin_inst); ss->vs_skin_inst = NULL; }
    if (ss->vs_inst != NULL) { ID3D11VertexShader_Release(ss->vs_inst); ss->vs_inst = NULL; }
    if (ss->vs != NULL) { ID3D11VertexShader_Release(ss->vs); ss->vs = NULL; }
    ss->alive = 0u;
    ss->gen = (ss->gen == UINT32_MAX) ? 1u : (ss->gen + 1u);
    if (c->c3d_active && c->c3d_slot == slot && c->c3d_gen == gen) c->c3d_active = 0;
    if (c->sh3d_free_len >= c->sh3d_free_cap) {
        size_t nc = c->sh3d_free_cap == 0u ? 16u : c->sh3d_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->sh3d_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        c->sh3d_free = nf; c->sh3d_free_cap = nc;
    }
    c->sh3d_free[c->sh3d_free_len++] = slot;
    return 1;
}

int32_t fletch_win_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchWinShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || (size_t)slot >= c->sh3d_len) return 0;
    if (!c->shaders_3d[slot].alive || c->shaders_3d[slot].gen != gen) return 0;
    c->c3d_active = 1;
    c->c3d_slot = slot;
    c->c3d_gen = gen;
    c->c3d_aux_slot[0] = aux_tex_slot;
    c->c3d_aux_gen[0] = aux_tex_gen;
    c->c3d_scene = *scene;
    memset(c->c3d_params, 0, sizeof(c->c3d_params));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < sizeof(c->c3d_params) ? params_len : sizeof(c->c3d_params);
        memcpy(c->c3d_params, params_ptr, cp);
    }
    return 1;
}

void fletch_win_set_shader_aux_texture(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u || slot_idx >= 4u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->c2d_aux_slot[slot_idx] = tex_slot;
    c->c2d_aux_gen[slot_idx] = tex_gen;
}

void fletch_win_clear_shader_aux_textures(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    for (uint32_t i = 0u; i < 4u; i++) {
        c->c2d_aux_slot[i] = 0u;
        c->c2d_aux_gen[i] = 0u;
    }
}

void fletch_win_set_custom_shader_3d_slot(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        c->c3d_aux_slot[slot_idx] = tex_slot;
        c->c3d_aux_gen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        c->c3d_depth_slot = tex_slot;
        c->c3d_depth_gen = tex_gen;
    }
}

void fletch_win_clear_custom_shader_3d(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->c3d_active = 0;
}

void fletch_win_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->pbr_normal_slot = normal_slot;
    c->pbr_normal_gen = normal_gen;
    c->pbr_mr_slot = mr_slot;
    c->pbr_mr_gen = mr_gen;
    c->pbr_em_slot = em_slot;
    c->pbr_em_gen = em_gen;
}

void fletch_win_set_env_map_3d(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (gen != 0u && (slot >= c->tex_len || !c->tex[slot].alive || c->tex[slot].gen != gen || c->tex[slot].is_depth)) {
        c->env_map_slot = 0u;
        c->env_map_gen = 0u;
        c->env_dirty = 1;
        return;
    }
    c->env_map_slot = slot;
    c->env_map_gen = gen;
    c->env_dirty = 1;
}

int32_t fletch_win_draw_skybox_3d(
    uint64_t handle,
    const FletchWinSkyboxUniforms *sky_u,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->shadow_active) return 0;
    if (!c->d3d_ready || c->vs_sky == NULL || c->ps_sky == NULL) return 0;
    if (!fletch_win_flush_2d(handle)) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) return 0;

    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)aw; sc.bottom = (LONG)ah;
    if (c->scissor_enabled) {
        int64_t x0 = c->scissor_x < 0 ? 0 : (int64_t)c->scissor_x;
        int64_t y0 = c->scissor_y < 0 ? 0 : (int64_t)c->scissor_y;
        int64_t x1 = (int64_t)c->scissor_x + (int64_t)c->scissor_w;
        int64_t y1 = (int64_t)c->scissor_y + (int64_t)c->scissor_h;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) return 1;
        sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;
    }

    (void)win_update_cb(c, c->cb_env, env, sizeof(*env));
    c->env_dirty = 1;
    c->env_cb_mode = -1;
    FletchWinSkyboxUniforms sky_copy = *sky_u;
    sky_copy.cam_pos[3] = win_active_is_hdr(c) ? 2.0f : 1.0f;
    (void)win_update_cb(c, c->cb_sky, &sky_copy, sizeof(sky_copy));
    win_sh_set_rt(c, 1u, rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    win_sh_set_vp(c, vp);
    win_sh_set_sc(c, sc);
    win_sh_set_rs(c, c->rs);
    win_sh_set_blend(c, c->blend[0]);
    win_sh_set_dss(c, c->ds_sky, 0u);
    win_sh_set_il(c, NULL);
    win_sh_set_topo(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    win_sh_set_vs(c, c->vs_sky);
    win_sh_set_ps(c, c->ps_sky);
    ID3D11Buffer *cbs[2] = { c->cb_env, c->cb_sky };
    win_sh_set_ps_cbs(c, 1u, 2u, cbs);
    ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
    return 1;
}

int32_t fletch_win_submit_batch_3d_inst(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u || instance_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || instances == NULL || uniforms == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D)) return 0;
    return win_submit_common(c, 1, verts, vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, NULL, NULL, NULL, 0u, NULL, 0u);
}

uint64_t fletch_win_mesh_create(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    size_t vb_bytes = vert_count * sizeof(FletchWinVertex3D);
    size_t ib_bytes = index_count * sizeof(uint32_t);
    if (vb_bytes > (size_t)UINT_MAX || ib_bytes > (size_t)UINT_MAX) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->dev == NULL) return 0u;
    D3D11_BUFFER_DESC vbd;
    memset(&vbd, 0, sizeof(vbd));
    vbd.ByteWidth = (UINT)vb_bytes;
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vsd;
    memset(&vsd, 0, sizeof(vsd));
    vsd.pSysMem = verts;
    ID3D11Buffer *vb = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &vbd, &vsd, &vb)) || vb == NULL) return 0u;
    D3D11_BUFFER_DESC ibd;
    memset(&ibd, 0, sizeof(ibd));
    ibd.ByteWidth = (UINT)ib_bytes;
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA isd;
    memset(&isd, 0, sizeof(isd));
    isd.pSysMem = indices;
    ID3D11Buffer *ib = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &ibd, &isd, &ib)) || ib == NULL) {
        ID3D11Buffer_Release(vb);
        return 0u;
    }
    uint32_t slot = 0u;
    if (c->mesh_free_len > 0u) {
        slot = c->mesh_free[--c->mesh_free_len];
    } else {
        if (c->mesh_len >= UINT32_MAX) {
            ID3D11Buffer_Release(ib);
            ID3D11Buffer_Release(vb);
            return 0u;
        }
        if (c->mesh_len == c->mesh_cap) {
            if (c->mesh_cap > SIZE_MAX / 2u) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            size_t nc = c->mesh_cap == 0u ? 16u : c->mesh_cap * 2u;
            if (nc > SIZE_MAX / sizeof(FletchWinMeshSlot)) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            FletchWinMeshSlot *nm = (FletchWinMeshSlot *)realloc(c->meshes, nc * sizeof(FletchWinMeshSlot));
            if (nm == NULL) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            memset(nm + c->mesh_cap, 0, (nc - c->mesh_cap) * sizeof(FletchWinMeshSlot));
            c->meshes = nm;
            c->mesh_cap = nc;
        }
        slot = (uint32_t)c->mesh_len++;
        c->meshes[slot].gen = 1u;
    }
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (ms->gen == 0u) ms->gen = 1u;
    ms->vb = vb;
    ms->ib = ib;
    ms->vb_cap = vert_count * sizeof(FletchWinVertex3D);
    ms->ib_cap = index_count * sizeof(uint32_t);
    ms->sb = NULL;
    ms->sb_cap = 0u;
    ms->skin_count = 0u;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    ms->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ms->gen << 32u);
}

int32_t fletch_win_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    size_t vb_bytes = vert_count * sizeof(FletchWinVertex3D);
    size_t ib_bytes = index_count * sizeof(uint32_t);
    if (vb_bytes > UINT32_MAX || ib_bytes > UINT32_MAX) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    ID3D11Buffer *nvb = NULL;
    ID3D11Buffer *nib = NULL;
    int need_vb = !(ms->vb != NULL && ms->vb_cap >= vb_bytes);
    int need_ib = !(ms->ib != NULL && ms->ib_cap >= ib_bytes);
    if (need_vb) {
        D3D11_BUFFER_DESC bd;
        memset(&bd, 0, sizeof(bd));
        bd.ByteWidth = (UINT)vb_bytes;
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd = { verts, 0u, 0u };
        if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &nvb)) || nvb == NULL) return 0;
    }
    if (need_ib) {
        D3D11_BUFFER_DESC bd;
        memset(&bd, 0, sizeof(bd));
        bd.ByteWidth = (UINT)ib_bytes;
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd = { indices, 0u, 0u };
        if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &nib)) || nib == NULL) {
            if (nvb != NULL) ID3D11Buffer_Release(nvb);
            return 0;
        }
    }
    if (need_vb) {
        if (ms->vb != NULL) ID3D11Buffer_Release(ms->vb);
        ms->vb = nvb;
        ms->vb_cap = vb_bytes;
    } else {
        D3D11_BOX box = { 0u, 0u, 0u, (UINT)vb_bytes, 1u, 1u };
        ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)ms->vb, 0u, &box, verts, (UINT)vb_bytes, 0u);
    }
    if (need_ib) {
        if (ms->ib != NULL) ID3D11Buffer_Release(ms->ib);
        ms->ib = nib;
        ms->ib_cap = ib_bytes;
    } else {
        D3D11_BOX box = { 0u, 0u, 0u, (UINT)ib_bytes, 1u, 1u };
        ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)ms->ib, 0u, &box, indices, (UINT)ib_bytes, 0u);
    }
    if (ms->vert_count != (uint32_t)vert_count) {
        if (ms->sb != NULL) { ID3D11Buffer_Release(ms->sb); ms->sb = NULL; }
        ms->sb_cap = 0u;
        ms->skin_count = 0u;
    }
    if (ms->tb != NULL) { ID3D11Buffer_Release(ms->tb); ms->tb = NULL; }
    ms->tb_cap = 0u;
    ms->tang_count = 0u;
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    win_reset_state_shadow(c);
    return 1;
}

int32_t fletch_win_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    win_reset_state_shadow(c);
    if (ms->sb != NULL) { ID3D11Buffer_Release(ms->sb); ms->sb = NULL; }
    if (ms->tb != NULL) { ID3D11Buffer_Release(ms->tb); ms->tb = NULL; }
    if (ms->ib != NULL) { ID3D11Buffer_Release(ms->ib); ms->ib = NULL; }
    if (ms->vb != NULL) { ID3D11Buffer_Release(ms->vb); ms->vb = NULL; }
    ms->sb_cap = 0u;
    ms->skin_count = 0u;
    ms->tb_cap = 0u;
    ms->tang_count = 0u;
    ms->vert_count = 0u;
    ms->index_count = 0u;
    ms->alive = 0u;
    ms->gen = (ms->gen == 0xFFFFFFFFu) ? 1u : (ms->gen + 1u);
    if (c->mesh_free_len == c->mesh_free_cap) {
        if (c->mesh_free_cap > SIZE_MAX / 2u) return 1;
        size_t nc = c->mesh_free_cap == 0u ? 16u : c->mesh_free_cap * 2u;
        if (nc > SIZE_MAX / sizeof(uint32_t)) return 1;
        uint32_t *nf = (uint32_t *)realloc(c->mesh_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        c->mesh_free = nf;
        c->mesh_free_cap = nc;
    }
    c->mesh_free[c->mesh_free_len++] = slot;
    return 1;
}

int32_t fletch_win_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    return (ms->alive && ms->gen == gen && ms->vb != NULL && ms->ib != NULL) ? 1 : 0;
}

void fletch_win_set_pending_tangents(uint64_t handle, const float *tangs, size_t vec4_count) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (tangs == NULL || vec4_count == 0u) {
        c->pending_tang_count = 0u;
        return;
    }
    if (vec4_count > SIZE_MAX / (4u * sizeof(float))) return;
    size_t vcount = vec4_count;
    size_t nfloats = vcount * 4u;
    if (nfloats > c->pending_tang_cap) {
        float *nf = (float *)realloc(c->pending_tangs, nfloats * sizeof(float));
        if (nf == NULL) { c->pending_tang_count = 0u; return; }
        c->pending_tangs = nf;
        c->pending_tang_cap = nfloats;
    }
    memcpy(c->pending_tangs, tangs, nfloats * sizeof(float));
    c->pending_tang_count = vcount;
}

int32_t fletch_win_mesh_set_tangents(uint64_t handle, uint32_t slot, uint32_t gen, const float *tangs, size_t vec4_count) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (tangs == NULL || vec4_count == 0u) {
        if (ms->tb != NULL) { ID3D11Buffer_Release(ms->tb); ms->tb = NULL; win_reset_state_shadow(c); }
        ms->tb_cap = 0u;
        ms->tang_count = 0u;
        return 1;
    }
    size_t vcount = vec4_count;
    if (vcount != (size_t)ms->vert_count) return 0;
    if (vcount > SIZE_MAX / (4u * sizeof(float))) return 0;
    size_t tbytes = vcount * 4u * sizeof(float);
    if (tbytes > (size_t)UINT_MAX) return 0;
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT)tbytes;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA sd;
    memset(&sd, 0, sizeof(sd));
    sd.pSysMem = tangs;
    ID3D11Buffer *ntb = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &ntb)) || ntb == NULL) return 0;
    if (ms->tb != NULL) ID3D11Buffer_Release(ms->tb);
    ms->tb = ntb;
    ms->tb_cap = tbytes;
    ms->tang_count = (uint32_t)vcount;
    win_reset_state_shadow(c);
    return 1;
}

void fletch_win_set_pending_skin_palette(uint64_t handle, const float *bones, size_t float_count) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (bones == NULL || float_count < 16u) {
        c->pending_skin_count = 0u;
        return;
    }
    size_t active = float_count / 16u;
    if (active > 64u) active = 64u;
    for (size_t i = 0u; i < 64u; i++) {
        float *dst = &c->pending_skin_bones[i * 16u];
        int finite = (i < active);
        if (finite) {
            const float *src = &bones[i * 16u];
            for (int k = 0; k < 16; k++) {
                if (!isfinite(src[k])) { finite = 0; break; }
            }
            if (finite) {
                memcpy(dst, src, 16u * sizeof(float));
                continue;
            }
        }
        memset(dst, 0, 16u * sizeof(float));
        dst[0] = 1.0f; dst[5] = 1.0f; dst[10] = 1.0f; dst[15] = 1.0f;
    }
    c->pending_skin_count = (uint32_t)active;
}

int32_t fletch_win_mesh_set_skin(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *joints,
    size_t joint_count,
    const float *weights,
    size_t weight_count
) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (joints == NULL || joint_count == 0u || weights == NULL || weight_count == 0u) {
        if (ms->sb != NULL) { ID3D11Buffer_Release(ms->sb); ms->sb = NULL; win_reset_state_shadow(c); }
        ms->sb_cap = 0u;
        ms->skin_count = 0u;
        return 1;
    }
    size_t vcount = (size_t)ms->vert_count;
    if (vcount == 0u || vcount > SIZE_MAX / 4u || vcount > SIZE_MAX / sizeof(FletchWinSkinVert)) return 0;
    size_t need = vcount * 4u;
    if (joint_count != need || weight_count != need) return 0;
    size_t sbytes = vcount * sizeof(FletchWinSkinVert);
    if (sbytes > (size_t)UINT_MAX) return 0;
    FletchWinSkinVert *tmp = (FletchWinSkinVert *)malloc(sbytes);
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
            tmp[i] = (FletchWinSkinVert){ j0, j1, j2, j3, w0 * inv_w, w1 * inv_w, w2 * inv_w, w3 * inv_w };
        } else {
            tmp[i] = (FletchWinSkinVert){ 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, 0.0f };
        }
    }
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT)sbytes;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA sd;
    memset(&sd, 0, sizeof(sd));
    sd.pSysMem = tmp;
    ID3D11Buffer *nsb = NULL;
    HRESULT hr = ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &nsb);
    free(tmp);
    if (!win_check_hr(c, hr) || nsb == NULL) return 0;
    if (ms->sb != NULL) ID3D11Buffer_Release(ms->sb);
    ms->sb = nsb;
    ms->sb_cap = sbytes;
    ms->skin_count = (uint32_t)vcount;
    win_reset_state_shadow(c);
    return 1;
}

int32_t fletch_win_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u || uniforms == NULL) {
        if (handle != 0u) ((FletchWinCtx *)(uintptr_t)handle)->pending_skin_count = 0u;
        return 0;
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) { c->pending_skin_count = 0u; return 0; }
    if (instance_count == 0u) { c->pending_skin_count = 0u; return 1; }
    if (instances == NULL) { c->pending_skin_count = 0u; return 0; }
    if (mesh_gen == 0u || mesh_slot >= c->mesh_len) { c->pending_skin_count = 0u; return 1; }
    FletchWinMeshSlot *ms = &c->meshes[mesh_slot];
    if (!ms->alive || ms->gen != mesh_gen || ms->vb == NULL || ms->ib == NULL) { c->pending_skin_count = 0u; return 1; }
    FletchWinDrawCmd cmd = { 0u, ms->index_count, tex_slot, tex_gen };
    return win_submit_common(c, 1, NULL, (size_t)ms->vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), NULL, ms->index_count, &cmd, 1u, instances, instance_count, uniforms, ms->vb, ms->ib, ms->tb, ms->tang_count, ms->sb, ms->skin_count);
}

int32_t fletch_win_end_frame(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (!fletch_win_flush_2d(handle)) return 0;
    if (c->swap != NULL) {
        HRESULT hr = c->occluded
            ? IDXGISwapChain_Present(c->swap, 0u, DXGI_PRESENT_TEST)
            : IDXGISwapChain_Present(c->swap, 1u, 0u);
        if (hr == DXGI_STATUS_OCCLUDED) {
            c->occluded = 1;
            Sleep(1u);
            return 1;
        }
        c->occluded = 0;
        win_reset_state_shadow(c);
        if (win_hr_device_lost(hr)) {
            c->d3d_ready = 0;
            return 0;
        }
        if (FAILED(hr)) return 0;
    } else if (c->ic != NULL) {
        ID3D11DeviceContext_Flush(c->ic);
        if (c->dev != NULL && FAILED(ID3D11Device_GetDeviceRemovedReason(c->dev))) {
            c->d3d_ready = 0;
            return 0;
        }
    }
    return 1;
}

int32_t fletch_win_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->rt_depth > 0) return 0;
    if (c->width == 0u || c->height == 0u || (size_t)c->height > (SIZE_MAX / 4u) / (size_t)c->width) return 0;
    size_t need = (size_t)c->width * (size_t)c->height * 4u;
    if (!c->d3d_ready || c->color_tex == NULL || out_len < need) return 0;
    if (!fletch_win_flush_2d(handle)) return 0;
    if (c->staging_tex == NULL || c->staging_w != c->width || c->staging_h != c->height) {
        if (c->staging_tex != NULL) { ID3D11Texture2D_Release(c->staging_tex); c->staging_tex = NULL; }
        D3D11_TEXTURE2D_DESC sd;
        memset(&sd, 0, sizeof(sd));
        sd.Width = c->width; sd.Height = c->height; sd.MipLevels = 1u; sd.ArraySize = 1u;
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count = 1u;
        sd.Usage = D3D11_USAGE_STAGING; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &sd, NULL, &c->staging_tex))) return 0;
        c->staging_w = c->width; c->staging_h = c->height;
    }
    ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)c->staging_tex, (ID3D11Resource *)c->color_tex);
    D3D11_MAPPED_SUBRESOURCE map;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)c->staging_tex, 0u, D3D11_MAP_READ, 0u, &map))) return 0;
    size_t row = (size_t)c->width * 4u;
    const uint8_t *src = (const uint8_t *)map.pData;
    for (uint32_t y = 0u; y < c->height; y++) {
        memcpy(out_rgba + (size_t)y * row, src + (size_t)y * map.RowPitch, row);
    }
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)c->staging_tex, 0u);
    return 1;
}

uint64_t fletch_win_shader_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len) {
    if (handle == 0u || hlsl_src == NULL || hlsl_len == 0u || hlsl_len >= 16u * 1024u * 1024u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    FletchWinDxbcBuf vsb = {0}, psb = {0}, vqsb = {0};
    int compiled = win_compile_hlsl_len((const char *)hlsl_src, hlsl_len, "vs_main", "vs_5_0", &vsb) &&
                   win_compile_hlsl_len((const char *)hlsl_src, hlsl_len, "ps_main", "ps_5_0", &psb);
    int has_quad = win_bytes_contains(hlsl_src, hlsl_len, "vs_quad_main");
    int uses_screen = win_hlsl_has_register_t3(hlsl_src, hlsl_len);
    if (compiled && has_quad) {
        compiled = win_compile_hlsl_len((const char *)hlsl_src, hlsl_len, "vs_quad_main", "vs_5_0", &vqsb);
    }
    if (!compiled) {
        win_dxbc_release(&vsb);
        win_dxbc_release(&psb);
        win_dxbc_release(&vqsb);
        return 0u;
    }
    ID3D11VertexShader *vs = NULL;
    ID3D11VertexShader *vs_quad = NULL;
    ID3D11PixelShader *ps = NULL;
    HRESULT hrv = ID3D11Device_CreateVertexShader(c->dev, vsb.ptr, vsb.len, NULL, &vs);
    HRESULT hrp = ID3D11Device_CreatePixelShader(c->dev, psb.ptr, psb.len, NULL, &ps);
    HRESULT hrvq = S_OK;
    if (vqsb.ptr != NULL) {
        hrvq = ID3D11Device_CreateVertexShader(c->dev, vqsb.ptr, vqsb.len, NULL, &vs_quad);
        if (SUCCEEDED(hrvq) && c->il_sh_quad == NULL) {
            D3D11_INPUT_ELEMENT_DESC qdesc[4] = {
                { "TEXCOORD", 0u, DXGI_FORMAT_R32G32B32A32_FLOAT, 0u, 0u, D3D11_INPUT_PER_INSTANCE_DATA, 1u },
                { "TEXCOORD", 1u, DXGI_FORMAT_R32G32B32A32_FLOAT, 0u, 16u, D3D11_INPUT_PER_INSTANCE_DATA, 1u },
                { "TEXCOORD", 2u, DXGI_FORMAT_R32G32B32A32_FLOAT, 0u, 32u, D3D11_INPUT_PER_INSTANCE_DATA, 1u },
                { "TEXCOORD", 3u, DXGI_FORMAT_R32G32B32A32_FLOAT, 0u, 48u, D3D11_INPUT_PER_INSTANCE_DATA, 1u },
            };
            (void)ID3D11Device_CreateInputLayout(c->dev, qdesc, 4u, vqsb.ptr, vqsb.len, &c->il_sh_quad);
        }
        win_dxbc_release(&vqsb);
    }
    win_dxbc_release(&vsb);
    win_dxbc_release(&psb);
    int okv = win_check_hr(c, hrv);
    int okp = win_check_hr(c, hrp);
    int okvq = win_check_hr(c, hrvq);
    if (!okv || !okp || !okvq || vs == NULL || ps == NULL || (has_quad && (vs_quad == NULL || c->il_sh_quad == NULL))) {
        if (vs != NULL) ID3D11VertexShader_Release(vs);
        if (vs_quad != NULL) ID3D11VertexShader_Release(vs_quad);
        if (ps != NULL) ID3D11PixelShader_Release(ps);
        return 0u;
    }
    uint32_t slot = 0u;
    if (c->sh_free_len > 0u) {
        slot = c->sh_free[--c->sh_free_len];
    } else {
        if (c->sh_len == c->sh_cap) {
            size_t nc = c->sh_cap == 0u ? 8u : c->sh_cap * 2u;
            FletchWinShaderSlot *ns = (FletchWinShaderSlot *)realloc(c->shaders, nc * sizeof(FletchWinShaderSlot));
            if (ns == NULL) {
                ID3D11VertexShader_Release(vs);
                if (vs_quad != NULL) ID3D11VertexShader_Release(vs_quad);
                ID3D11PixelShader_Release(ps);
                return 0u;
            }
            memset(ns + c->sh_cap, 0, (nc - c->sh_cap) * sizeof(FletchWinShaderSlot));
            c->shaders = ns; c->sh_cap = nc;
        }
        slot = (uint32_t)c->sh_len++;
        c->shaders[slot].gen = 1u;
    }
    c->shaders[slot].vs = vs;
    c->shaders[slot].vs_quad = vs_quad;
    c->shaders[slot].ps = ps;
    c->shaders[slot].uses_screen = (uint8_t)(uses_screen ? 1u : 0u);
    c->shaders[slot].alive = 1u;
    return (uint64_t)slot | ((uint64_t)c->shaders[slot].gen << 32u);
}

int32_t fletch_win_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (slot >= c->sh_len) return 0;
    FletchWinShaderSlot *ss = &c->shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    win_reset_state_shadow(c);
    if (ss->ps != NULL) { ID3D11PixelShader_Release(ss->ps); ss->ps = NULL; }
    if (ss->vs_quad != NULL) { ID3D11VertexShader_Release(ss->vs_quad); ss->vs_quad = NULL; }
    if (ss->vs != NULL) { ID3D11VertexShader_Release(ss->vs); ss->vs = NULL; }
    ss->alive = 0u;
    ss->gen = (ss->gen == 0xFFFFFFFFu) ? 1u : ss->gen + 1u;
    if (c->sh_free_len == c->sh_free_cap) {
        size_t nc = c->sh_free_cap == 0u ? 8u : c->sh_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->sh_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->sh_free = nf; c->sh_free_cap = nc; }
    }
    if (c->sh_free_len < c->sh_free_cap) c->sh_free[c->sh_free_len++] = slot;
    return 1;
}

/* Draws a batch of instanced 2D custom shader quads (64 B per quad: rect, UV, tint, aux). */
static int32_t win_shader_draw_quads_ex(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    const float *quads_f32,
    size_t quads_f32_len,
    int force_bilinear
) {
    /* Validate state and flush pending 2D batches before switching to the quad pipeline. */
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    size_t quad_count = quads_f32_len / 16u;
    if (quad_count == 0u || quads_f32 == NULL) return 1;
    if (!fletch_win_flush_2d(handle)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->sh_len || c->il_sh_quad == NULL) return 0;
    FletchWinShaderSlot *ss = &c->shaders[slot];
    if (!ss->alive || ss->gen != gen || ss->vs_quad == NULL) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) return 0;

    /* Clip scissor rectangle in physical target pixels. */
    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (c->scissor_enabled) {
        int64_t sx0 = (int64_t)c->scissor_x, sy0 = (int64_t)c->scissor_y;
        int64_t sx1 = sx0 + (int64_t)c->scissor_w, sy1 = sy0 + (int64_t)c->scissor_h;
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    D3D11_RECT sc;
    sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;

    /* Sub-allocate quad instance descriptors from ring buffer. */
    size_t quad_bytes = quad_count * 64u;
    UINT quad_off = 0u;
    if (!win_ring_upload(c, &c->vb_sh_quad, &c->vb_sh_quad_cap, &c->vb_sh_quad_off, &c->vb_sh_quad_need_discard,
            D3D11_BIND_VERTEX_BUFFER, quads_f32, quad_bytes, 16u, &quad_off)) return 0;

    /* Upload frame/params constant buffers and resolve source texture SRV. */
    uint8_t params_buf[4096];
    memset(params_buf, 0, sizeof(params_buf));
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < sizeof(params_buf) ? params_len : sizeof(params_buf)) : 0u;
    if (copy_n > 0u) memcpy(params_buf, params_bytes, copy_n);
    if (!win_update_cb(c, c->cb_sh_frame, frame_bytes, 32u) ||
        !win_update_cb(c, c->cb_sh_params, params_buf, 4096u)) return 0;

    ID3D11ShaderResourceView *src_srv = c->white_srv;
    ID3D11SamplerState *src_samp = c->samplers[0];
    if (tex_gen != 0u && tex_slot < c->tex_len && !win_is_active_rt_tex(c, tex_slot, tex_gen)) {
        FletchWinTexSlot *ts = &c->tex[tex_slot];
        if (ts->alive && ts->gen == tex_gen && !ts->is_depth && ts->srv != NULL) {
            src_srv = ts->srv;
            src_samp = force_bilinear ? c->samplers[10] : win_tex_sampler(c, ts);
        }
    }
    ID3D11ShaderResourceView *sc_srv = ss->uses_screen ? win_capture_screen_grab(c) : NULL;
    if (!c->d3d_ready) return 0;
    win_sh_set_rt(c, 1u, rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    win_sh_set_vp(c, vp);
    win_sh_set_sc(c, sc);
    win_sh_set_rs(c, c->rs);
    uint32_t sm2 = c->stencil_mode <= 4u ? c->stencil_mode : 0u;
    uint32_t bm = (sm2 == 1u) ? 7u : (c->blend_mode < 7u ? c->blend_mode : 0u);
    win_sh_set_blend(c, c->blend[bm]);
    win_sh_set_dss(c, c->ds2d_stencil[sm2], c->stencil_ref);
    UINT stride = 64u;
    win_sh_set_il(c, c->il_sh_quad);
    win_sh_set_vb(c, 0u, 1u, &c->vb_sh_quad, &stride, &quad_off);
    win_sh_set_topo(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    win_sh_set_vs(c, ss->vs_quad);
    win_sh_set_ps(c, ss->ps);
    ID3D11Buffer *cbs[2] = { c->cb_sh_frame, c->cb_sh_params };
    win_sh_set_vs_cbs(c, 0u, 1u, &c->cb_sh_frame);
    win_sh_set_ps_cbs(c, 0u, 2u, cbs);
    ID3D11ShaderResourceView *sh_srv = (!c->shadow_active && c->env3d.shadow_params[0] > 0.5f && c->shadow_srv != NULL) ? c->shadow_srv : c->dummy_shadow_srv;
    ID3D11ShaderResourceView *srvs[8] = { src_srv, c->dummy_shadow_srv, sh_srv, (sc_srv != NULL) ? sc_srv : c->white_srv, c->white_srv, c->white_srv, c->white_srv, c->white_srv };
    ID3D11SamplerState *smps[8] = { src_samp, c->shadow_sampler, c->shadow_sampler, ss->uses_screen ? c->samplers[10] : c->samplers[0], c->samplers[0], c->samplers[0], c->samplers[0], c->samplers[0] };
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        uint32_t aslot = c->c2d_aux_slot[ai];
        uint32_t agen = c->c2d_aux_gen[ai];
        if (agen != 0u && aslot < c->tex_len && !win_is_active_rt_tex(c, aslot, agen)) {
            FletchWinTexSlot *ats = &c->tex[aslot];
            if (ats->alive && ats->gen == agen && !ats->is_depth && ats->srv != NULL) {
                srvs[4u + ai] = ats->srv;
                smps[4u + ai] = win_tex_sampler(c, ats);
            }
        }
    }
    win_sh_set_ps_srvs(c, 0u, 8u, srvs);
    win_sh_set_ps_smps(c, 0u, 8u, smps);
    ID3D11DeviceContext_DrawInstanced(c->ic, 6u, (UINT)quad_count, 0u, 0u);
    return 1;
}

int32_t fletch_win_shader_draw_quads(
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
    return win_shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, frame_bytes, frame_len, params_bytes, params_len, quads, quad_count * 16u, 0);
}

int32_t fletch_win_shader_draw_tex_depth(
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
    float dst_h
) {
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    if (!fletch_win_flush_2d(handle)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->sh_len) return 0;
    FletchWinShaderSlot *ss = &c->shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    int use_dst = (has_dst & 1) != 0;
    int force_bilinear = (has_dst & 2) != 0;
    if (ss->vs_quad != NULL && depth_gen == 0u) {
        float fw = 0.0f, fh = 0.0f;
        memcpy(&fw, frame_bytes, sizeof(float));
        memcpy(&fh, frame_bytes + 4u, sizeof(float));
        float qx = use_dst ? dst_x : 0.0f;
        float qy = use_dst ? dst_y : 0.0f;
        float qw = use_dst ? dst_w : fw;
        float qh = use_dst ? dst_h : fh;
        if (!isfinite(qx) || !isfinite(qy) || !isfinite(qw) || !isfinite(qh) || qw <= 0.0f || qh <= 0.0f) return 1;
        float single_quad[16] = {
            qx, qy, qw, qh,
            0.0f, 0.0f, 1.0f, 1.0f,
            1.0f, 1.0f, 1.0f, 1.0f,
            0.0f, 0.0f, 0.0f, 0.0f,
        };
        return win_shader_draw_quads_ex(handle, slot, gen, tex_slot, tex_gen, frame_bytes, frame_len, params_bytes, params_len, single_quad, 16u, force_bilinear);
    }
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) return 0;

    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (c->scissor_enabled) {
        int64_t sx0 = (int64_t)c->scissor_x, sy0 = (int64_t)c->scissor_y;
        int64_t sx1 = sx0 + (int64_t)c->scissor_w, sy1 = sy0 + (int64_t)c->scissor_h;
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (use_dst) {
        if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) return 1;
        double clx = fmax(-1000000.0, fmin(1000000.0, (double)dst_x));
        double cly = fmax(-1000000.0, fmin(1000000.0, (double)dst_y));
        double clw = fmin(1000000.0, (double)dst_w);
        double clh = fmin(1000000.0, (double)dst_h);
        int64_t dx0 = (int64_t)clx;
        int64_t dy0 = (int64_t)cly;
        int64_t dx1 = (int64_t)(clx + clw + 0.5);
        int64_t dy1 = (int64_t)(cly + clh + 0.5);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    D3D11_RECT sc;
    sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;

    uint8_t params_buf[4096];
    memset(params_buf, 0, sizeof(params_buf));
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < sizeof(params_buf) ? params_len : sizeof(params_buf)) : 0u;
    if (copy_n > 0u) {
        memcpy(params_buf, params_bytes, copy_n);
    }
    if (!win_update_cb(c, c->cb_sh_frame, frame_bytes, 32u) ||
        !win_update_cb(c, c->cb_sh_params, params_buf, 4096u)) return 0;

    ID3D11ShaderResourceView *src_srv = c->white_srv;
    ID3D11SamplerState *src_samp = c->samplers[0];
    if (tex_gen != 0u && tex_slot < c->tex_len && !win_is_active_rt_tex(c, tex_slot, tex_gen)) {
        FletchWinTexSlot *ts = &c->tex[tex_slot];
        if (ts->alive && ts->gen == tex_gen && !ts->is_depth && ts->srv != NULL) {
            src_srv = ts->srv;
            src_samp = force_bilinear ? c->samplers[10] : win_tex_sampler(c, ts);
        }
    }
    if (depth_gen != 0u) win_ensure_rt_depth_resolved(c, depth_slot, depth_gen);
    ID3D11ShaderResourceView *d_srv = c->dummy_shadow_srv;
    if (depth_gen != 0u && depth_slot < c->tex_len && !win_is_active_rt_tex(c, depth_slot, depth_gen)) {
        FletchWinTexSlot *ds = &c->tex[depth_slot];
        if (ds->alive && ds->gen == depth_gen && ds->is_depth && ds->srv != NULL) {
            d_srv = ds->srv;
        }
    }
    ID3D11ShaderResourceView *sc_srv = ss->uses_screen ? win_capture_screen_grab(c) : NULL;
    if (!c->d3d_ready) return 0;
    win_sh_set_rt(c, 1u, rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    win_sh_set_vp(c, vp);
    win_sh_set_sc(c, sc);
    win_sh_set_rs(c, c->rs);
    uint32_t sm2 = c->stencil_mode <= 4u ? c->stencil_mode : 0u;
    uint32_t bm = (sm2 == 1u) ? 7u : (c->blend_mode < 7u ? c->blend_mode : 0u);
    win_sh_set_blend(c, c->blend[bm]);
    win_sh_set_dss(c, c->ds2d_stencil[sm2], c->stencil_ref);
    win_sh_set_il(c, NULL);
    win_sh_set_topo(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    win_sh_set_vs(c, ss->vs);
    win_sh_set_ps(c, ss->ps);
    ID3D11Buffer *cbs[2] = { c->cb_sh_frame, c->cb_sh_params };
    win_sh_set_ps_cbs(c, 0u, 2u, cbs);
    ID3D11ShaderResourceView *sh_srv = (!c->shadow_active && c->env3d.shadow_params[0] > 0.5f && c->shadow_srv != NULL) ? c->shadow_srv : c->dummy_shadow_srv;
    ID3D11ShaderResourceView *srvs[8] = { src_srv, d_srv, sh_srv, (sc_srv != NULL) ? sc_srv : c->white_srv, c->white_srv, c->white_srv, c->white_srv, c->white_srv };
    ID3D11SamplerState *smps[8] = { src_samp, c->shadow_sampler, c->shadow_sampler, ss->uses_screen ? c->samplers[10] : c->samplers[0], c->samplers[0], c->samplers[0], c->samplers[0], c->samplers[0] };
    for (uint32_t ai = 0u; ai < 4u; ai++) {
        uint32_t aslot = c->c2d_aux_slot[ai];
        uint32_t agen = c->c2d_aux_gen[ai];
        if (agen != 0u && aslot < c->tex_len && !win_is_active_rt_tex(c, aslot, agen)) {
            FletchWinTexSlot *ats = &c->tex[aslot];
            if (ats->alive && ats->gen == agen && !ats->is_depth && ats->srv != NULL) {
                srvs[4u + ai] = ats->srv;
                smps[4u + ai] = win_tex_sampler(c, ats);
            }
        }
    }
    win_sh_set_ps_srvs(c, 0u, 8u, srvs);
    win_sh_set_ps_smps(c, 0u, 8u, smps);
    ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
    return 1;
}

int32_t fletch_win_shader_draw_tex(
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
    float dst_h
) {
    return fletch_win_shader_draw_tex_depth(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t fletch_win_shader_draw(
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
    float dst_h
) {
    return fletch_win_shader_draw_tex(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

#ifndef AUDCLNT_E_BUFFER_TOO_LARGE
#define AUDCLNT_E_BUFFER_TOO_LARGE ((HRESULT)0x88890006L)
#endif
#ifndef AUDCLNT_E_BUFFER_OPERATION_PENDING
#define AUDCLNT_E_BUFFER_OPERATION_PENDING ((HRESULT)0x8889000BL)
#endif
#ifndef AUDCLNT_E_BUFFER_ERROR
#define AUDCLNT_E_BUFFER_ERROR ((HRESULT)0x88890018L)
#endif
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000u
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000u
#endif
#ifndef AUDCLNT_BUFFERFLAGS_SILENT
#define AUDCLNT_BUFFERFLAGS_SILENT 0x2u
#endif

uint32_t fletch_win_audio_pull_cb_fallback(uint64_t ctx, float *out_pcm, size_t sample_count) {
    (void)ctx;
    (void)out_pcm;
    (void)sample_count;
    return 0u;
}
#ifdef _MSC_VER
#pragma comment(linker, "/alternatename:fletch_win_audio_pull_cb=fletch_win_audio_pull_cb_fallback")
extern uint32_t fletch_win_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);
#else
__attribute__((weak)) extern uint32_t fletch_win_audio_pull_cb(uint64_t ctx, float *out_pcm, size_t sample_count);
#endif

typedef struct FletchWinNotifClient {
    IMMNotificationClient iface;
    SRWLOCK lock;
    volatile LONG ref_count;
    void *audio;
} FletchWinNotifClient;

static HRESULT STDMETHODCALLTYPE win_notif_qi(IMMNotificationClient *self, REFIID riid, void **ppv) {
    if (ppv == NULL) return E_POINTER;
    if (riid != NULL && (memcmp(riid, &kFletchIidIUnknown, sizeof(GUID)) == 0 || memcmp(riid, &kFletchIidIMMNotificationClient, sizeof(GUID)) == 0)) {
        *ppv = self;
        self->lpVtbl->AddRef(self);
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE win_notif_addref(IMMNotificationClient *self) {
    FletchWinNotifClient *c = (FletchWinNotifClient *)self;
    return (ULONG)InterlockedIncrement(&c->ref_count);
}

static ULONG STDMETHODCALLTYPE win_notif_release(IMMNotificationClient *self) {
    FletchWinNotifClient *c = (FletchWinNotifClient *)self;
    LONG r = InterlockedDecrement(&c->ref_count);
    if (r == 0) {
        free(c);
    }
    return (ULONG)r;
}

static HRESULT STDMETHODCALLTYPE win_notif_state(IMMNotificationClient *self, LPCWSTR id, DWORD state) {
    (void)self; (void)id; (void)state; return S_OK;
}
static HRESULT STDMETHODCALLTYPE win_notif_added(IMMNotificationClient *self, LPCWSTR id) {
    (void)self; (void)id; return S_OK;
}
static HRESULT STDMETHODCALLTYPE win_notif_removed(IMMNotificationClient *self, LPCWSTR id) {
    (void)self; (void)id; return S_OK;
}
static HRESULT STDMETHODCALLTYPE win_notif_default_changed(
    IMMNotificationClient *self,
    EDataFlow flow,
    ERole role,
    LPCWSTR id
) {
    (void)id;
    if (flow == eRender && role == eConsole) {
        FletchWinNotifClient *c = (FletchWinNotifClient *)self;
        AcquireSRWLockShared(&c->lock);
        FletchWinAudio *a = (FletchWinAudio *)c->audio;
        if (a != NULL) {
            InterlockedExchange(&a->device_changed, 1);
            if (a->reopen_ev != NULL) SetEvent(a->reopen_ev);
        }
        ReleaseSRWLockShared(&c->lock);
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE win_notif_prop(IMMNotificationClient *self, LPCWSTR id, const PROPERTYKEY key) {
    (void)self; (void)id; (void)key; return S_OK;
}

static IMMNotificationClientVtbl kFletchWinNotifVtbl = {
    win_notif_qi,
    win_notif_addref,
    win_notif_release,
    win_notif_state,
    win_notif_added,
    win_notif_removed,
    win_notif_default_changed,
    win_notif_prop,
};

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002u
#endif

typedef HANDLE (WINAPI *PFN_FletchAvSetMmThreadCharacteristicsW)(LPCWSTR, LPDWORD);
typedef BOOL (WINAPI *PFN_FletchAvRevertMmThreadCharacteristics)(HANDLE);
typedef HANDLE (WINAPI *PFN_FletchCreateWaitableTimerExW)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);

static void win_audio_sleep_hi_res(HANDLE stop_ev, HANDLE timer, LONGLONG rel_100ns) {
    if (timer != NULL) {
        LARGE_INTEGER due;
        due.QuadPart = rel_100ns;
        if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
            HANDLE waits[2] = { stop_ev, timer };
            (void)WaitForMultipleObjects(2u, waits, FALSE, 20u);
            return;
        }
    }
    (void)WaitForSingleObject(stop_ev, 2u);
}

static DWORD WINAPI fletch_win_audio_pull_worker(LPVOID arg) {
    FletchWinAudio *a = (FletchWinAudio *)arg;
    (void)fletch_audio_ftz_enter();
    HMODULE avrt_mod = LoadLibraryW(L"avrt.dll");
    PFN_FletchAvSetMmThreadCharacteristicsW fn_av_set = NULL;
    PFN_FletchAvRevertMmThreadCharacteristics fn_av_rev = NULL;
    HANDLE avrt_handle = NULL;
    if (avrt_mod != NULL) {
        fn_av_set = (PFN_FletchAvSetMmThreadCharacteristicsW)(void *)GetProcAddress(avrt_mod, "AvSetMmThreadCharacteristicsW");
        fn_av_rev = (PFN_FletchAvRevertMmThreadCharacteristics)(void *)GetProcAddress(avrt_mod, "AvRevertMmThreadCharacteristics");
        if (fn_av_set != NULL) {
            DWORD task_idx = 0u;
            avrt_handle = fn_av_set(L"Pro Audio", &task_idx);
        }
    }
    HMODULE k32_mod = GetModuleHandleW(L"kernel32.dll");
    HANDLE hi_timer = NULL;
    if (k32_mod != NULL) {
        PFN_FletchCreateWaitableTimerExW fn_ct = (PFN_FletchCreateWaitableTimerExW)(void *)GetProcAddress(k32_mod, "CreateWaitableTimerExW");
        if (fn_ct != NULL) {
            hi_timer = fn_ct(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        }
    }
    while (fletch_spsc_load_acq(&a->stop_req) == 0u) {
        uint32_t q = fletch_spsc_queued(&a->spsc);
        if (q < a->target_fill) {
            uint32_t want = a->target_fill - q;
            if (want > 1024u) want = 1024u;
            float *dst = NULL;
            uint32_t span = fletch_spsc_write_span(&a->spsc, want, &dst);
            if (span > 0u && dst != NULL) {
                uint32_t got = fletch_win_audio_pull_cb(a->pull_ctx, dst, (size_t)span * 2u);
                if (got > 0u) {
                    if (got > span) got = span;
                    fletch_spsc_commit_write(&a->spsc, got);
                    if (got == span && q + got < a->target_fill) {
                        continue;
                    }
                } else {
                    win_audio_sleep_hi_res(a->stop_ev, hi_timer, -5000LL);
                }
            } else {
                win_audio_sleep_hi_res(a->stop_ev, hi_timer, -20000LL);
            }
        } else {
            win_audio_sleep_hi_res(a->stop_ev, hi_timer, -20000LL);
        }
    }
    if (hi_timer != NULL) CloseHandle(hi_timer);
    if (avrt_handle != NULL && fn_av_rev != NULL) (void)fn_av_rev(avrt_handle);
    if (avrt_mod != NULL) FreeLibrary(avrt_mod);
    return 0u;
}

static int win_wasapi_hr_fatal(HRESULT hr) {
    return FAILED(hr) &&
           hr != AUDCLNT_E_BUFFER_TOO_LARGE &&
           hr != AUDCLNT_E_BUFFER_OPERATION_PENDING &&
           hr != AUDCLNT_E_BUFFER_ERROR;
}

static int win_audio_open_client(
    FletchWinAudio *a,
    IMMDeviceEnumerator *en,
    HANDLE buf_ev,
    IMMDevice **out_dev,
    IAudioClient **out_client,
    IAudioRenderClient **out_render,
    UINT32 *out_bf,
    int *out_use_event
) {
    IMMDevice *mm_dev = NULL;
    IAudioClient *client = NULL;
    IAudioRenderClient *render = NULL;
    UINT32 bf = 0u;
    int use_event = 0;

    if (FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &mm_dev)) || mm_dev == NULL) {
        return 0;
    }
    if (FAILED(IMMDevice_Activate(mm_dev, &kFletchIidIAudioClient, CLSCTX_ALL, NULL, (void **)&client)) || client == NULL) {
        IMMDevice_Release(mm_dev);
        return 0;
    }
    WAVEFORMATEXTENSIBLE wf;
    memset(&wf, 0, sizeof(wf));
    wf.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wf.Format.nChannels = 2u;
    wf.Format.nSamplesPerSec = a->sample_rate;
    wf.Format.wBitsPerSample = 32u;
    wf.Format.nBlockAlign = 8u;
    wf.Format.nAvgBytesPerSec = a->sample_rate * 8u;
    wf.Format.cbSize = 22u;
    wf.Samples.wValidBitsPerSample = 32u;
    wf.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    wf.SubFormat = kFletchSubtypeIeeeFloat;

    REFERENCE_TIME def_period = 0;
    if (FAILED(IAudioClient_GetDevicePeriod(client, &def_period, NULL)) || def_period <= 0) {
        def_period = 200000;
    }
    DWORD ev_flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    HRESULT init_hr = E_FAIL;
    if (buf_ev != NULL) {
        init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, ev_flags, def_period, 0, &wf.Format, NULL);
        if (FAILED(init_hr)) {
            init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, def_period, 0, &wf.Format, NULL);
        }
        if (SUCCEEDED(init_hr) && SUCCEEDED(IAudioClient_SetEventHandle(client, buf_ev))) {
            use_event = 1;
        }
    }
    if (FAILED(init_hr) || (buf_ev != NULL && !use_event)) {
        IAudioClient_Release(client);
        client = NULL;
        if (FAILED(IMMDevice_Activate(mm_dev, &kFletchIidIAudioClient, CLSCTX_ALL, NULL, (void **)&client)) || client == NULL) {
            IMMDevice_Release(mm_dev);
            return 0;
        }
        DWORD poll_flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, poll_flags, def_period * 2, 0, &wf.Format, NULL);
        if (init_hr == E_INVALIDARG) {
            init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, 0u, def_period * 2, 0, &wf.Format, NULL);
        }
        use_event = 0;
    }
    if (SUCCEEDED(init_hr) &&
        SUCCEEDED(IAudioClient_GetBufferSize(client, &bf)) && bf > 0u &&
        SUCCEEDED(IAudioClient_GetService(client, &kFletchIidIAudioRenderClient, (void **)&render)) && render != NULL) {
        BYTE *pre_dst = NULL;
        if (SUCCEEDED(IAudioRenderClient_GetBuffer(render, bf, &pre_dst)) && pre_dst != NULL) {
            (void)IAudioRenderClient_ReleaseBuffer(render, bf, AUDCLNT_BUFFERFLAGS_SILENT);
        }
        if (SUCCEEDED(IAudioClient_Start(client))) {
            *out_dev = mm_dev;
            *out_client = client;
            *out_render = render;
            *out_bf = bf;
            *out_use_event = use_event;
            return 1;
        }
    }
    if (render != NULL) IAudioRenderClient_Release(render);
    if (client != NULL) IAudioClient_Release(client);
    IMMDevice_Release(mm_dev);
    return 0;
}

static void win_audio_release_ref(FletchWinAudio *a) {
    if (a == NULL) return;
    if (InterlockedDecrement(&a->ref_count) == 0) {
        if (a->init_ev != NULL) { CloseHandle(a->init_ev); a->init_ev = NULL; }
        if (a->reopen_ev != NULL) { CloseHandle(a->reopen_ev); a->reopen_ev = NULL; }
        if (a->stop_ev != NULL) { CloseHandle(a->stop_ev); a->stop_ev = NULL; }
        fletch_spsc_destroy(&a->spsc);
        fletch_aligned64_free(a);
    }
}

static DWORD WINAPI fletch_win_audio_worker(LPVOID arg) {
    FletchWinAudio *a = (FletchWinAudio *)arg;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    int co_init = (co_hr == S_OK || co_hr == S_FALSE) ? 1 : 0;
    IMMDeviceEnumerator *en = NULL;
    FletchWinNotifClient *notif = NULL;
    int notif_reg = 0;
    HANDLE buf_ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    IMMDevice *mm_dev = NULL;
    IAudioClient *client = NULL;
    IAudioRenderClient *render = NULL;
    UINT32 bf = 0u;
    int use_event = 0;
    int started = 0;

    if (fletch_spsc_load_acq(&a->stop_req) == 0u &&
        SUCCEEDED(CoCreateInstance(&kFletchClsidMMDeviceEnumerator, NULL, CLSCTX_ALL, &kFletchIidIMMDeviceEnumerator, (void **)&en)) && en != NULL) {
        if (fletch_spsc_load_acq(&a->stop_req) == 0u) {
            started = win_audio_open_client(a, en, buf_ev, &mm_dev, &client, &render, &bf, &use_event);
        }
        if (started && fletch_spsc_load_acq(&a->stop_req) == 0u) {
            InterlockedExchange(&a->had_live, 1);
            InterlockedExchange(&a->audio_live, 1);
            notif = (FletchWinNotifClient *)calloc(1u, sizeof(FletchWinNotifClient));
            if (notif != NULL) {
                notif->iface.lpVtbl = &kFletchWinNotifVtbl;
                InitializeSRWLock(&notif->lock);
                notif->ref_count = 1;
                notif->audio = a;
                if (SUCCEEDED(IMMDeviceEnumerator_RegisterEndpointNotificationCallback(en, &notif->iface))) {
                    notif_reg = 1;
                }
            }
        }
    }

    if (a->init_ev != NULL) {
        SetEvent(a->init_ev);
    }

    if (started && en != NULL) {
        while (fletch_spsc_load_acq(&a->stop_req) == 0u) {
            if (InterlockedExchange(&a->device_changed, 0) != 0) {
                InterlockedExchange(&a->audio_live, 0);
                InterlockedExchange(&a->hw_pad_frames, 0);
                if (client != NULL) (void)IAudioClient_Stop(client);
                if (render != NULL) { IAudioRenderClient_Release(render); render = NULL; }
                if (client != NULL) { IAudioClient_Release(client); client = NULL; }
                if (mm_dev != NULL) { IMMDevice_Release(mm_dev); mm_dev = NULL; }
                fletch_spsc_clear_consumer(&a->spsc);
                while (fletch_spsc_load_acq(&a->stop_req) == 0u) {
                    if (win_audio_open_client(a, en, buf_ev, &mm_dev, &client, &render, &bf, &use_event)) {
                        InterlockedExchange(&a->audio_live, 1);
                        break;
                    }
                    if (WaitForSingleObject(a->stop_ev, 100u) == WAIT_OBJECT_0) break;
                }
                continue;
            }
            if (client == NULL || render == NULL) {
                break;
            }
            UINT32 pad = 0u;
            HRESULT pad_hr = IAudioClient_GetCurrentPadding(client, &pad);
            if (FAILED(pad_hr)) {
                if (win_wasapi_hr_fatal(pad_hr) || pad_hr == AUDCLNT_E_DEVICE_INVALIDATED || pad_hr == AUDCLNT_E_SERVICE_NOT_RUNNING) {
                    InterlockedExchange(&a->device_changed, 1);
                    continue;
                }
                WaitForSingleObject(a->stop_ev, 5u);
                continue;
            }
            InterlockedExchange(&a->hw_pad_frames, (LONG)pad);
            uint32_t avail = pad < bf ? (bf - pad) : 0u;
            uint32_t queued = fletch_spsc_queued(&a->spsc);
            uint32_t take = queued < avail ? queued : avail;
            if (take > 1024u) take = 1024u;
            if (take > 0u) {
                BYTE *dst = NULL;
                HRESULT buf_hr = IAudioRenderClient_GetBuffer(render, take, &dst);
                if (SUCCEEDED(buf_hr) && dst != NULL) {
                    uint32_t popped = fletch_spsc_pop(&a->spsc, (float *)dst, take);
                    DWORD flags = (popped == 0u) ? AUDCLNT_BUFFERFLAGS_SILENT : 0u;
                    HRESULT rel_hr = IAudioRenderClient_ReleaseBuffer(render, take, flags);
                    if (FAILED(rel_hr)) {
                        if (win_wasapi_hr_fatal(rel_hr) || rel_hr == AUDCLNT_E_DEVICE_INVALIDATED) {
                            InterlockedExchange(&a->device_changed, 1);
                            continue;
                        }
                    } else {
                        InterlockedExchange(&a->hw_pad_frames, (LONG)(pad + take));
                    }
                } else if (FAILED(buf_hr) && (win_wasapi_hr_fatal(buf_hr) || buf_hr == AUDCLNT_E_DEVICE_INVALIDATED)) {
                    InterlockedExchange(&a->device_changed, 1);
                    continue;
                }
            }
            if (use_event && buf_ev != NULL && a->reopen_ev != NULL) {
                HANDLE waits[3] = { a->stop_ev, buf_ev, a->reopen_ev };
                (void)WaitForMultipleObjects(3u, waits, FALSE, 20u);
            } else if (a->reopen_ev != NULL) {
                HANDLE waits[2] = { a->stop_ev, a->reopen_ev };
                (void)WaitForMultipleObjects(2u, waits, FALSE, 5u);
            } else {
                WaitForSingleObject(a->stop_ev, 5u);
            }
        }
        if (client != NULL) (void)IAudioClient_Stop(client);
    }

    if (render != NULL) IAudioRenderClient_Release(render);
    if (client != NULL) IAudioClient_Release(client);
    if (mm_dev != NULL) IMMDevice_Release(mm_dev);
    if (notif != NULL) {
        AcquireSRWLockExclusive(&notif->lock);
        notif->audio = NULL;
        ReleaseSRWLockExclusive(&notif->lock);
        if (notif_reg && en != NULL) {
            (void)IMMDeviceEnumerator_UnregisterEndpointNotificationCallback(en, &notif->iface);
        }
        notif->iface.lpVtbl->Release(&notif->iface);
    }
    if (en != NULL) IMMDeviceEnumerator_Release(en);
    if (buf_ev != NULL) CloseHandle(buf_ev);
    if (co_init) CoUninitialize();
    win_audio_release_ref(a);
    return 0u;
}

uint64_t fletch_win_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = sample_rate == 0u ? 48000u : sample_rate;
    FletchWinAudio *a = (FletchWinAudio *)fletch_aligned64_calloc(sizeof(FletchWinAudio));
    if (a == NULL) return 0u;
    a->sample_rate = sr;
    a->headless = headless_null;
    a->ref_count = 1;
    uint32_t usable_cap = headless_null ? sr : 4096u;
    a->target_fill = (usable_cap < 1024u) ? (usable_cap / 2u) : 1024u;
    if (a->target_fill < 128u) a->target_fill = usable_cap;
    if (!fletch_spsc_init(&a->spsc, usable_cap)) { fletch_aligned64_free(a); return 0u; }
    a->stop_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!headless_null) {
        a->init_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        a->reopen_ev = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (a->init_ev == NULL || a->stop_ev == NULL || a->reopen_ev == NULL) {
            if (a->reopen_ev != NULL) CloseHandle(a->reopen_ev);
            if (a->init_ev != NULL) CloseHandle(a->init_ev);
            if (a->stop_ev != NULL) CloseHandle(a->stop_ev);
            fletch_spsc_destroy(&a->spsc);
            fletch_aligned64_free(a);
            return 0u;
        }
        {
            InterlockedIncrement(&a->ref_count);
            a->worker = CreateThread(NULL, 0u, fletch_win_audio_worker, a, 0u, NULL);
            if (a->worker != NULL) {
                DWORD wr = WaitForSingleObject(a->init_ev, 5000u);
                if (wr != WAIT_OBJECT_0 || InterlockedCompareExchange(&a->audio_live, 0, 0) == 0) {
                    InterlockedExchange(&a->stop_req, 1);
                    SetEvent(a->stop_ev);
                    DWORD join_wr = (wr == WAIT_TIMEOUT)
                        ? WaitForSingleObject(a->worker, 500u)
                        : WaitForSingleObject(a->worker, INFINITE);
                    CloseHandle(a->worker);
                    a->worker = NULL;
                    if (join_wr != WAIT_OBJECT_0) {
                        win_audio_release_ref(a);
                        return 0u;
                    }
                }
            } else {
                InterlockedDecrement(&a->ref_count);
            }
        }
    }
    return (uint64_t)(uintptr_t)a;
}

int32_t fletch_win_audio_start_pull(uint64_t handle, uint64_t ctx) {
    if (handle == 0u || ctx == 0u || fletch_win_audio_pull_cb == NULL ||
        fletch_win_audio_pull_cb == fletch_win_audio_pull_cb_fallback) return 0;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    if (!InterlockedCompareExchange(&a->audio_live, 0, 0)) return 0;
    LONG prev = InterlockedCompareExchange(&a->pull_started, 1, 0);
    if (prev == 2) return 1;
    if (prev != 0) return 0;
    a->pull_ctx = ctx;
    a->pull_worker = CreateThread(NULL, 0u, fletch_win_audio_pull_worker, a, 0u, NULL);
    if (a->pull_worker != NULL) {
        InterlockedExchange(&a->pull_started, 2);
        return 1;
    }
    a->pull_ctx = 0u;
    InterlockedExchange(&a->pull_started, 0);
    return 0;
}

void fletch_win_audio_destroy(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    InterlockedExchange(&a->stop_req, 1);
    InterlockedExchange(&a->audio_live, 0);
    if (a->stop_ev != NULL) SetEvent(a->stop_ev);
    if (a->reopen_ev != NULL) SetEvent(a->reopen_ev);
    if (a->pull_worker != NULL) {
        WaitForSingleObject(a->pull_worker, INFINITE);
        CloseHandle(a->pull_worker);
        a->pull_worker = NULL;
    }
    InterlockedExchange(&a->pull_started, 0);
    if (a->worker != NULL) {
        WaitForSingleObject(a->worker, INFINITE);
        CloseHandle(a->worker);
        a->worker = NULL;
    }
    win_audio_release_ref(a);
}

uint32_t fletch_win_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    if (InterlockedCompareExchange(&a->pull_started, 0, 0) != 0) {
        return 0u;
    }
    if (!a->headless && InterlockedCompareExchange(&a->had_live, 0, 0) != 0 &&
        InterlockedCompareExchange(&a->audio_live, 0, 0) == 0) {
        return 0u;
    }
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_push(&a->spsc, pcm, req);
}

uint32_t fletch_win_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    if (!a->headless) return 0u;
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_spsc_pop(&a->spsc, out_pcm, req);
}

uint32_t fletch_win_audio_queued_frames(uint64_t handle) {
    if (!handle) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    if (!a->headless && fletch_spsc_load_acq(&a->had_live) != 0u &&
        fletch_spsc_load_acq(&a->audio_live) == 0u) {
        return 0u;
    }
    uint64_t q = (uint64_t)fletch_spsc_queued(&a->spsc) +
        (uint64_t)fletch_spsc_load_acq(&a->hw_pad_frames);
    return q > (uint64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)q;
}

int32_t fletch_win_audio_is_live(uint64_t handle) {
    if (!handle) return 0;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    return fletch_spsc_load_acq(&a->audio_live) != 0u ? 1 : 0;
}

static int32_t fletch_win_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`' || b == '\\') return 0;
    }
    if (n > 7u && _strnicmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && _strnicmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && _strnicmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_win_is_safe_app_name(const char *name) {
    if (name == NULL) return 0;
    size_t n = strnlen(name, 129u);
    if (n == 0u || n > 128u) return 0;
    if ((n == 1u && name[0] == '.') || (n == 2u && name[0] == '.' && name[1] == '.')) return 0;
    if (name[0] == ' ' || name[n - 1u] == ' ' || name[n - 1u] == '.') return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)name[i];
        int ok = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')
            || b == '.' || b == '_' || b == '-' || b == ' ';
        if (!ok) return 0;
    }
    return 1;
}

static size_t win_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes);

int32_t fletch_win_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    if (!OpenClipboard(NULL)) return 0;
    int32_t out_n = 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h != NULL) {
        const wchar_t *ws = (const wchar_t *)GlobalLock(h);
        if (ws != NULL) {
            size_t wlen_sz = wcslen(ws);
            if (wlen_sz > 0u && wlen_sz <= (size_t)INT_MAX && cap <= (size_t)INT_MAX) {
                int wlen = (int)wlen_sz;
                int needed = WideCharToMultiByte(CP_UTF8, 0u, ws, wlen, NULL, 0, NULL, NULL);
                if (needed > 0 && (size_t)needed <= cap) {
                    int wrote = WideCharToMultiByte(CP_UTF8, 0u, ws, wlen, (char *)out_utf8, needed, NULL, NULL);
                    if (wrote > 0) out_n = (int32_t)wrote;
                } else if (needed > 0) {
                    char *tmp = (char *)malloc((size_t)needed);
                    if (tmp != NULL) {
                        int wrote = WideCharToMultiByte(CP_UTF8, 0u, ws, wlen, tmp, needed, NULL, NULL);
                        if (wrote > 0) {
                            size_t cp = win_utf8_trunc_len(tmp, (size_t)wrote, cap);
                            if (cp > 0u) memcpy(out_utf8, tmp, cp);
                            out_n = (cp > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)cp;
                        }
                        free(tmp);
                    }
                }
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out_n;
}

int32_t fletch_win_clipboard_set(const uint8_t *utf8, size_t len) {
    int wcount = 1;
    if (utf8 != NULL && len > 0u) {
        if (len > (size_t)INT_MAX) return 0;
        int n = MultiByteToWideChar(CP_UTF8, 0u, (const char *)utf8, (int)len, NULL, 0);
        if (n <= 0 || n >= INT_MAX) return 0;
        wcount = n + 1;
    }
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (size_t)wcount * sizeof(wchar_t));
    if (hg == NULL) return 0;
    wchar_t *dst = (wchar_t *)GlobalLock(hg);
    if (dst == NULL) { GlobalFree(hg); return 0; }
    if (utf8 != NULL && len > 0u) {
        if (MultiByteToWideChar(CP_UTF8, 0u, (const char *)utf8, (int)len, dst, wcount - 1) <= 0) {
            GlobalUnlock(hg);
            GlobalFree(hg);
            return 0;
        }
    }
    dst[wcount - 1] = L'\0';
    GlobalUnlock(hg);
    if (!OpenClipboard(NULL)) { GlobalFree(hg); return 0; }
    EmptyClipboard();
    if (SetClipboardData(CF_UNICODETEXT, hg) == NULL) {
        GlobalFree(hg);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}

static size_t fletch_win_build_filter_w(const char *spec, wchar_t *out, size_t cap) {
    if (spec == NULL || spec[0] == '\0' || out == NULL || cap < 4u) return 0u;
    size_t pos = 0u;
    const char *p = spec;
    while (*p != '\0' && pos + 8u < cap) {
        const char *semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        const char *bar = (const char *)memchr(p, '|', len);
        if (bar != NULL) {
            size_t nlen = (size_t)(bar - p);
            const char *exts = bar + 1;
            size_t elen = len - nlen - 1u;
            if (nlen > 0u && elen > 0u) {
                char label[256];
                size_t lcopy = nlen < 255u ? nlen : 255u;
                memcpy(label, p, lcopy);
                label[lcopy] = '\0';
                char pat[512];
                size_t ppos = 0u;
                const char *ep = exts;
                const char *eend = exts + elen;
                while (ep < eend && ppos + 6u < sizeof(pat)) {
                    const char *cm = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    size_t tok = cm ? (size_t)(cm - ep) : (size_t)(eend - ep);
                    if (tok > 0u) {
                        if (ppos > 0u) pat[ppos++] = ';';
                        if (ep[0] != '*') { pat[ppos++] = '*'; pat[ppos++] = '.'; }
                        size_t tc = tok < (sizeof(pat) - ppos - 1u) ? tok : (sizeof(pat) - ppos - 1u);
                        memcpy(pat + ppos, ep, tc);
                        ppos += tc;
                    }
                    if (!cm) break;
                    ep = cm + 1;
                }
                pat[ppos] = '\0';
                if (ppos > 0u) {
                    int wn = MultiByteToWideChar(CP_UTF8, 0u, label, -1, out + pos, (int)(cap - pos - 2u));
                    if (wn > 1) {
                        size_t save_pos = pos;
                        pos += (size_t)wn;
                        int wp = MultiByteToWideChar(CP_UTF8, 0u, pat, -1, out + pos, (int)(cap - pos - 1u));
                        if (wp > 1) { pos += (size_t)wp; } else { pos = save_pos; }
                    }
                }
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    if (pos == 0u) return 0u;
    out[pos++] = L'\0';
    return pos;
}

static int32_t fletch_win_file_dialog_impl(
    HWND owner,
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    wchar_t file_buf[1024];
    file_buf[0] = L'\0';
    if (default_name != NULL && default_name[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, default_name, -1, file_buf, 1023) <= 0) {
            file_buf[0] = L'\0';
        }
    }
    wchar_t title_buf[256];
    title_buf[0] = L'\0';
    wchar_t dir_buf[1024];
    dir_buf[0] = L'\0';
    wchar_t filter_buf[1024];
    filter_buf[0] = L'\0';
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (owner != NULL && IsWindow(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) ? owner : NULL;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = 1024u;
    ofn.Flags = OFN_NOCHANGEDIR | (is_save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (title != NULL && title[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, title, -1, title_buf, 255) > 0) {
            ofn.lpstrTitle = title_buf;
        }
    }
    if (default_dir != NULL && default_dir[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, default_dir, -1, dir_buf, 1023) > 0) {
            ofn.lpstrInitialDir = dir_buf;
        }
    }
    if (fletch_win_build_filter_w(filter_spec, filter_buf, 1024u) > 0u) {
        ofn.lpstrFilter = filter_buf;
        ofn.nFilterIndex = 1u;
    }
    BOOL ok = is_save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return 0;
    size_t wlen_sz = wcslen(file_buf);
    if (wlen_sz == 0u || wlen_sz > (size_t)INT_MAX || cap > (size_t)INT_MAX) return 0;
    int wlen = (int)wlen_sz;
    int needed = WideCharToMultiByte(CP_UTF8, 0u, file_buf, wlen, NULL, 0, NULL, NULL);
    if (needed <= 0 || (size_t)needed > cap) return 0;
    int wrote = WideCharToMultiByte(CP_UTF8, 0u, file_buf, wlen, (char *)out_utf8, needed, NULL, NULL);
    return wrote > 0 ? (int32_t)wrote : 0;
}

typedef struct FletchWinSyncDlgJob {
    HWND owner;
    int32_t is_save;
    const char *title;
    const char *default_dir;
    const char *default_name;
    const char *filter_spec;
    uint8_t *out_utf8;
    size_t cap;
    int32_t result;
} FletchWinSyncDlgJob;

static DWORD WINAPI fletch_win_sync_sta_thread(LPVOID param) {
    FletchWinSyncDlgJob *j = (FletchWinSyncDlgJob *)param;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(co_hr) || co_hr == RPC_E_CHANGED_MODE) {
        j->result = fletch_win_file_dialog_impl(
            j->owner, j->is_save, j->title, j->default_dir, j->default_name, j->filter_spec, j->out_utf8, j->cap
        );
        if (co_hr == S_OK || co_hr == S_FALSE) CoUninitialize();
    }
    return 0;
}

int32_t fletch_win_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    HWND owner = (HWND)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, NULL);
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (co_hr == S_OK || co_hr == S_FALSE) {
        int32_t n = fletch_win_file_dialog_impl(owner, is_save, title, default_dir, default_name, filter_spec, out_utf8, cap);
        CoUninitialize();
        return n;
    }
    if (co_hr == RPC_E_CHANGED_MODE) {
        FletchWinSyncDlgJob job = { owner, is_save, title, default_dir, default_name, filter_spec, out_utf8, cap, 0 };
        HANDLE th = CreateThread(NULL, 0u, fletch_win_sync_sta_thread, &job, 0u, NULL);
        if (th == NULL) return 0;
        for (;;) {
            DWORD w = MsgWaitForMultipleObjects(1u, &th, FALSE, INFINITE, QS_PAINT);
            if (w == WAIT_OBJECT_0) break;
            if (w == WAIT_OBJECT_0 + 1u) {
                MSG msg;
                while (PeekMessageW(&msg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            } else {
                WaitForSingleObject(th, INFINITE);
                break;
            }
        }
        CloseHandle(th);
        return job.result;
    }
    return 0;
}

typedef struct FletchWinDlgJob {
    HWND owner;
    int32_t is_save;
    char title[256];
    char default_dir[1024];
    char default_name[512];
    char filter_spec[1024];
} FletchWinDlgJob;

static volatile LONG g_win_dlg_lock = 0;
static int32_t g_win_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static uint8_t g_win_dlg_path[4096];
static int32_t g_win_dlg_len = 0;

static void fletch_win_dlg_acquire(void) {
    while (InterlockedCompareExchange(&g_win_dlg_lock, 1, 0) != 0) { Sleep(0); }
}

static DWORD WINAPI fletch_win_dlg_thread(LPVOID param) {
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    FletchWinDlgJob *job = (FletchWinDlgJob *)param;
    uint8_t local_buf[4096];
    int32_t n = 0;
    if (co_hr == S_OK || co_hr == S_FALSE || co_hr == RPC_E_CHANGED_MODE) {
        n = fletch_win_file_dialog_impl(
            job->owner, job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec,
            local_buf, sizeof(local_buf)
        );
    }
    free(job);
    if (co_hr == S_OK || co_hr == S_FALSE) CoUninitialize();
    fletch_win_dlg_acquire();
    if (n > 0) {
        size_t cp = (size_t)n < sizeof(g_win_dlg_path) ? (size_t)n : sizeof(g_win_dlg_path);
        memcpy(g_win_dlg_path, local_buf, cp);
        g_win_dlg_len = (int32_t)cp;
        g_win_dlg_status = 2;
    } else {
        g_win_dlg_len = 0;
        g_win_dlg_status = 3;
    }
    InterlockedExchange(&g_win_dlg_lock, 0);
    return 0;
}

static size_t win_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes);

int32_t fletch_win_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    fletch_win_dlg_acquire();
    if (g_win_dlg_status == 1) {
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    FletchWinDlgJob *job = (FletchWinDlgJob *)calloc(1u, sizeof(FletchWinDlgJob));
    if (job == NULL) {
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    job->owner = (HWND)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, NULL);
    job->is_save = is_save;
    if (title != NULL) { size_t l = win_utf8_trunc_len(title, strnlen(title, sizeof(job->title)), sizeof(job->title) - 1u); if (l > 0u) memcpy(job->title, title, l); job->title[l] = '\0'; }
    if (default_dir != NULL) { size_t l = win_utf8_trunc_len(default_dir, strnlen(default_dir, sizeof(job->default_dir)), sizeof(job->default_dir) - 1u); if (l > 0u) memcpy(job->default_dir, default_dir, l); job->default_dir[l] = '\0'; }
    if (default_name != NULL) { size_t l = win_utf8_trunc_len(default_name, strnlen(default_name, sizeof(job->default_name)), sizeof(job->default_name) - 1u); if (l > 0u) memcpy(job->default_name, default_name, l); job->default_name[l] = '\0'; }
    if (filter_spec != NULL) { size_t l = win_utf8_trunc_len(filter_spec, strnlen(filter_spec, sizeof(job->filter_spec)), sizeof(job->filter_spec) - 1u); if (l > 0u) memcpy(job->filter_spec, filter_spec, l); job->filter_spec[l] = '\0'; }
    g_win_dlg_status = 1;
    g_win_dlg_len = 0;
    InterlockedExchange(&g_win_dlg_lock, 0);
    HANDLE th = CreateThread(NULL, 0u, fletch_win_dlg_thread, job, 0u, NULL);
    if (th == NULL) {
        free(job);
        fletch_win_dlg_acquire();
        g_win_dlg_status = 0;
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    CloseHandle(th);
    return 1;
}

int32_t fletch_win_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    fletch_win_dlg_acquire();
    int32_t st = g_win_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        if (g_win_dlg_len > 0) {
            if (out_utf8 != NULL && (size_t)g_win_dlg_len <= cap) {
                memcpy(out_utf8, g_win_dlg_path, (size_t)g_win_dlg_len);
                wrote = g_win_dlg_len;
                g_win_dlg_status = 0;
                g_win_dlg_len = 0;
            } else {
                g_win_dlg_status = 0;
                g_win_dlg_len = 0;
                st = 3;
                wrote = -1;
            }
        } else {
            g_win_dlg_status = 0;
            g_win_dlg_len = 0;
        }
    } else if (st == 3) {
        g_win_dlg_status = 0;
        g_win_dlg_len = 0;
    }
    InterlockedExchange(&g_win_dlg_lock, 0);
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_win_shell_open_url(const char *url) {
    if (!fletch_win_is_safe_url(url)) return 0;
    wchar_t wurl[2050];
    int wn = MultiByteToWideChar(CP_UTF8, 0u, url, -1, wurl, 2049);
    if (wn <= 0) return 0;
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, L"open", wurl, NULL, NULL, SW_SHOWNORMAL);
    return r > 32 ? 1 : 0;
}

int32_t fletch_win_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_win_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    wchar_t base[1024];
    DWORD bn = GetEnvironmentVariableW(L"APPDATA", base, 1024u);
    if (bn == 0u || bn >= 1024u) return 0;
    wchar_t leaf[256];
    if (MultiByteToWideChar(CP_UTF8, 0u, app_name, -1, leaf, 255) <= 0) return 0;
    wchar_t full[1400];
    size_t blen = wcslen(base);
    size_t llen = wcslen(leaf);
    if (blen == 0u || llen == 0u || blen + 1u + llen >= 1400u) return 0;
    memcpy(full, base, blen * sizeof(wchar_t));
    full[blen] = L'\\';
    memcpy(full + blen + 1u, leaf, (llen + 1u) * sizeof(wchar_t));
    size_t flen = blen + 1u + llen;
    if (flen > (size_t)INT_MAX || cap > (size_t)INT_MAX) return 0;
    int needed = WideCharToMultiByte(CP_UTF8, 0u, full, (int)flen, NULL, 0, NULL, NULL);
    if (needed <= 0 || (size_t)needed > cap) return 0;
    int wrote = WideCharToMultiByte(CP_UTF8, 0u, full, (int)flen, (char *)out_utf8, needed, NULL, NULL);
    return wrote > 0 ? (int32_t)wrote : 0;
}

static size_t win_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes);

int32_t fletch_win_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->drop_count == 0u) return 0;
    const char *p = c->drop_paths[c->drop_head];
    size_t len = strnlen(p, 1023u);
    size_t cp = win_utf8_trunc_len(p, len, cap);
    if (cp > 0u) memcpy(out_utf8, p, cp);
    c->drop_head = (c->drop_head + 1u) % 32u;
    c->drop_count -= 1u;
    return (int32_t)cp;
}

static size_t win_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes) {
    size_t n = total_len < max_bytes ? total_len : max_bytes;
    if (n < total_len && n > 0u) {
        size_t back = n;
        while (back > 0u && (((uint8_t)s[back]) & 0xC0u) == 0x80u) {
            back -= 1u;
        }
        if (back < n) {
            uint8_t lead = (uint8_t)s[back];
            size_t need = 1u;
            if ((lead & 0xE0u) == 0xC0u) need = 2u;
            else if ((lead & 0xF0u) == 0xE0u) need = 3u;
            else if ((lead & 0xF8u) == 0xF0u) need = 4u;
            if (back + need > n) {
                n = back;
            }
        }
    }
    return n;
}

static uint32_t win_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

int32_t fletch_win_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    size_t len = strnlen(c->ime_preedit, sizeof(c->ime_preedit) - 1u);
    if (len == 0u) return 0;
    size_t cp = win_utf8_trunc_len(c->ime_preedit, len, cap);
    if (cp > 0u) memcpy(out_utf8, c->ime_preedit, cp);
    if (cursor_out != NULL && cursor_out_len > 0u) {
        *cursor_out = win_utf8_snap_cursor(c->ime_preedit, cp, (size_t)c->ime_cursor);
    }
    return (int32_t)cp;
}

#else

uint64_t fletch_win_offscreen_create(uint32_t w, uint32_t h) { (void)w; (void)h; return 0u; }
uint64_t fletch_win_window_create(const char *t, uint32_t w, uint32_t h) { (void)t; (void)w; (void)h; return 0u; }
void fletch_win_destroy(uint64_t h) { (void)h; }
uint32_t fletch_win_width(uint64_t h) { (void)h; return 0u; }
uint32_t fletch_win_height(uint64_t h) { (void)h; return 0u; }
uint64_t fletch_win_now_ns(void) { return 0u; }
int32_t fletch_win_d3d_is_active(uint64_t h) { (void)h; return 0; }
int32_t fletch_win_d3d_is_warp(uint64_t h) { (void)h; return 0; }
uint32_t fletch_win_poll_events(uint64_t h, FletchWinEvent *e, size_t c) { (void)h; (void)e; (void)c; return 0u; }
uint32_t fletch_win_poll_gamepads(FletchWinGamepad *p, size_t c) { (void)p; (void)c; return 0u; }
int32_t fletch_win_set_gamepad_vibration(uint64_t h, uint32_t p, float l, float r, float d) { (void)h; (void)p; (void)l; (void)r; (void)d; return 0; }
uint64_t fletch_win_tex_create(uint64_t h, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)w; (void)ht; (void)r; (void)l; return 0u; }
uint64_t fletch_win_tex_create_srgb(uint64_t h, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)w; (void)ht; (void)r; (void)l; return 0u; }
int32_t fletch_win_supports_compressed_texture(uint64_t h, uint32_t f) { (void)h; (void)f; return 0; }
uint64_t fletch_win_tex_create_compressed(uint64_t h, uint32_t w, uint32_t ht, uint32_t f, uint32_t mc, const uint8_t *mb, size_t tl, const uint64_t *mo, size_t ol, const uint64_t *ms, size_t sl) { (void)h; (void)w; (void)ht; (void)f; (void)mc; (void)mb; (void)tl; (void)mo; (void)ol; (void)ms; (void)sl; return 0u; }
int32_t fletch_win_tex_update(uint64_t h, uint32_t s, uint32_t g, const uint8_t *r, size_t l) { (void)h; (void)s; (void)g; (void)r; (void)l; return 0; }
int32_t fletch_win_tex_update_rec(uint64_t h, uint32_t s, uint32_t g, uint32_t x, uint32_t y, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)s; (void)g; (void)x; (void)y; (void)w; (void)ht; (void)r; (void)l; return 0; }
void fletch_win_tex_set_filter(uint64_t h, uint32_t s, uint32_t g, uint32_t f) { (void)h; (void)s; (void)g; (void)f; }
void fletch_win_tex_set_wrap(uint64_t h, uint32_t s, uint32_t g, uint32_t w) { (void)h; (void)s; (void)g; (void)w; }
void fletch_win_tex_set_anisotropy(uint64_t h, uint32_t s, uint32_t g, uint32_t a) { (void)h; (void)s; (void)g; (void)a; }
int32_t fletch_win_tex_gen_mipmaps(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_tex_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_tex_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
uint64_t fletch_win_rt_create(uint64_t h, uint32_t w, uint32_t ht) { (void)h; (void)w; (void)ht; return 0u; }
uint64_t fletch_win_rt_create_msaa(uint64_t h, uint32_t w, uint32_t ht, uint32_t smp) { (void)h; (void)w; (void)ht; (void)smp; return 0u; }
uint64_t fletch_win_rt_create_ex(uint64_t h, uint32_t w, uint32_t ht, uint32_t smp, int32_t hdr) { (void)h; (void)w; (void)ht; (void)smp; (void)hdr; return 0u; }
uint64_t fletch_win_rt_tex_packed(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0u; }
uint64_t fletch_win_rt_depth_tex_packed(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0u; }
int32_t fletch_win_rt_copy_depth(uint64_t h, uint32_t ss, uint32_t sg, uint32_t ds, uint32_t dg) { (void)h; (void)ss; (void)sg; (void)ds; (void)dg; return 0; }
int32_t fletch_win_rt_copy_color(uint64_t h, uint32_t ss, uint32_t sg, uint32_t ds, uint32_t dg) { (void)h; (void)ss; (void)sg; (void)ds; (void)dg; return 0; }
int32_t fletch_win_rt_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_begin(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_end(uint64_t h) { (void)h; return 0; }
void fletch_win_rt_pop_discard(uint64_t h) { (void)h; }
void fletch_win_set_blend_mode(uint64_t h, uint32_t m) { (void)h; (void)m; }
void fletch_win_set_stencil_mode(uint64_t h, uint32_t m, uint32_t r) { (void)h; (void)m; (void)r; }
void fletch_win_clear_stencil(uint64_t h, uint32_t v) { (void)h; (void)v; }
void fletch_win_set_render_state_3d(uint64_t h, uint32_t dt, uint32_t dw, uint32_t cm, uint32_t bm) { (void)h; (void)dt; (void)dw; (void)cm; (void)bm; }
void fletch_win_set_scissor(uint64_t h, int32_t e, int32_t x, int32_t y, int32_t w, int32_t ht) { (void)h; (void)e; (void)x; (void)y; (void)w; (void)ht; }
void fletch_win_set_cursor_visible(uint64_t h, int32_t v) { (void)h; (void)v; }
void fletch_win_set_cursor_locked(uint64_t h, int32_t l) { (void)h; (void)l; }
void fletch_win_set_mouse_cursor(uint64_t h, uint32_t c) { (void)h; (void)c; }
float fletch_win_backing_scale(uint64_t h) { (void)h; return 1.0f; }
void fletch_win_set_title(uint64_t h, const char *t) { (void)h; (void)t; }
void fletch_win_set_size(uint64_t h, uint32_t w, uint32_t ht) { (void)h; (void)w; (void)ht; }
void fletch_win_toggle_fullscreen(uint64_t h) { (void)h; }
int32_t fletch_win_clear_active(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
int32_t fletch_win_offscreen_readback(uint64_t h, uint8_t *o, size_t l) { (void)h; (void)o; (void)l; return 0; }
uint64_t fletch_win_shader_create(uint64_t h, const uint8_t *s, size_t l) { (void)h; (void)s; (void)l; return 0u; }
int32_t fletch_win_shader_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_shader_draw(uint64_t h, uint32_t s, uint32_t g, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_shader_draw_tex(uint64_t h, uint32_t s, uint32_t g, uint32_t ts, uint32_t tg, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)ts; (void)tg; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_shader_draw_tex_depth(uint64_t h, uint32_t s, uint32_t g, uint32_t ts, uint32_t tg, uint32_t ds, uint32_t dg, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)ts; (void)tg; (void)ds; (void)dg; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_shader_draw_quads(uint64_t h, uint32_t s, uint32_t g, uint32_t ts, uint32_t tg, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, const float *q, size_t ql) { (void)h; (void)s; (void)g; (void)ts; (void)tg; (void)f; (void)fl; (void)p; (void)pl; (void)q; (void)ql; return 0; }
void fletch_win_set_shader_aux_texture(uint64_t h, uint32_t si, uint32_t ts, uint32_t tg) { (void)h; (void)si; (void)ts; (void)tg; }
void fletch_win_clear_shader_aux_textures(uint64_t h) { (void)h; }
int32_t fletch_win_begin_frame(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
void fletch_win_set_camera_2d(uint64_t h, float tx, float ty, float ox, float oy, float z, float s, float cs) { (void)h; (void)tx; (void)ty; (void)ox; (void)oy; (void)z; (void)s; (void)cs; }
void fletch_win_clear_camera_2d(uint64_t h) { (void)h; }
void fletch_win_clear_2d(uint64_t h) { (void)h; }
int32_t fletch_win_push_triangle_2d(uint64_t h, const FletchWinVertex2D *v0, const FletchWinVertex2D *v1, const FletchWinVertex2D *v2, uint32_t ts, uint32_t tg) { (void)h; (void)v0; (void)v1; (void)v2; (void)ts; (void)tg; return 1; }
int32_t fletch_win_push_quad_2d(uint64_t h, const FletchWinVertex2D *v0, const FletchWinVertex2D *v1, const FletchWinVertex2D *v2, const FletchWinVertex2D *v3, uint32_t ts, uint32_t tg) { (void)h; (void)v0; (void)v1; (void)v2; (void)v3; (void)ts; (void)tg; return 1; }
int32_t fletch_win_push_mesh_2d(uint64_t h, const FletchWinVertex2D *v, size_t vc, const uint32_t *i, size_t ic, uint32_t ts, uint32_t tg) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)ts; (void)tg; return 1; }
int32_t fletch_win_flush_2d(uint64_t h) { (void)h; return 1; }
int32_t fletch_win_submit_batch(uint64_t h, const FletchWinVertex2D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; return 0; }
int32_t fletch_win_submit_batch_3d(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc, const FletchWinUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)u; return 0; }
int32_t fletch_win_shadow_begin(uint64_t h, uint32_t ms, const FletchWinEnvShadowUniforms *e) { (void)h; (void)ms; (void)e; return 0; }
int32_t fletch_win_shadow_end(uint64_t h) { (void)h; return 0; }
void fletch_win_shadow_clear(uint64_t h) { (void)h; }
void fletch_win_set_env_3d(uint64_t h, const FletchWinEnvShadowUniforms *e) { (void)h; (void)e; }
void fletch_win_set_ext_3d(uint64_t h, const FletchWinExt3DUniforms *e) { (void)h; (void)e; }
int32_t fletch_win_begin_shadow_cascade_3d(uint64_t h, uint32_t c, uint32_t ms, const FletchWinEnvShadowUniforms *e) { (void)h; (void)c; (void)ms; (void)e; return 0; }
uint64_t fletch_win_shader3d_create(uint64_t h, const uint8_t *s, size_t l) { (void)h; (void)s; (void)l; return 0u; }
int32_t fletch_win_shader3d_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_set_custom_shader_3d(uint64_t h, uint32_t s, uint32_t g, uint32_t as, uint32_t ag, const FletchWinShader3DScene *sc, const uint8_t *p, size_t pl) { (void)h; (void)s; (void)g; (void)as; (void)ag; (void)sc; (void)p; (void)pl; return 0; }
void fletch_win_set_custom_shader_3d_slot(uint64_t h, uint32_t i, uint32_t s, uint32_t g) { (void)h; (void)i; (void)s; (void)g; }
void fletch_win_clear_custom_shader_3d(uint64_t h) { (void)h; }
void fletch_win_set_material_maps(uint64_t h, uint32_t ns, uint32_t ng, uint32_t ms, uint32_t mg, uint32_t es, uint32_t eg) { (void)h; (void)ns; (void)ng; (void)ms; (void)mg; (void)es; (void)eg; }
void fletch_win_set_env_map_3d(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; }
int32_t fletch_win_draw_skybox_3d(uint64_t h, const FletchWinSkyboxUniforms *s, const FletchWinEnvShadowUniforms *e) { (void)h; (void)s; (void)e; return 0; }
int32_t fletch_win_submit_batch_3d_inst(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc, const FletchWinInstance3D *ins, size_t inc, const FletchWinUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)ins; (void)inc; (void)u; return 0; }
uint64_t fletch_win_mesh_create(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic) { (void)h; (void)v; (void)vc; (void)i; (void)ic; return 0u; }
int32_t fletch_win_mesh_update(uint64_t h, uint32_t s, uint32_t g, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic) { (void)h; (void)s; (void)g; (void)v; (void)vc; (void)i; (void)ic; return 0; }
int32_t fletch_win_mesh_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_mesh_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
void fletch_win_set_pending_tangents(uint64_t h, const float *t, size_t n) { (void)h; (void)t; (void)n; }
int32_t fletch_win_mesh_set_tangents(uint64_t h, uint32_t s, uint32_t g, const float *t, size_t n) { (void)h; (void)s; (void)g; (void)t; (void)n; return 0; }
void fletch_win_set_pending_skin_palette(uint64_t h, const float *b, size_t n) { (void)h; (void)b; (void)n; }
int32_t fletch_win_mesh_set_skin(uint64_t h, uint32_t s, uint32_t g, const uint8_t *j, size_t jn, const float *w, size_t wn) { (void)h; (void)s; (void)g; (void)j; (void)jn; (void)w; (void)wn; return 0; }
int32_t fletch_win_submit_mesh_3d(uint64_t h, uint32_t ms, uint32_t mg, uint32_t ts, uint32_t tg, const FletchWinInstance3D *ins, size_t inc, const FletchWinUniforms3D *u) { (void)h; (void)ms; (void)mg; (void)ts; (void)tg; (void)ins; (void)inc; (void)u; return 0; }
int32_t fletch_win_end_frame(uint64_t h) { (void)h; return 0; }
uint64_t fletch_win_audio_create(uint32_t sr, int32_t hl) { (void)sr; (void)hl; return 0u; }
void fletch_win_audio_destroy(uint64_t h) { (void)h; }
int32_t fletch_win_audio_start_pull(uint64_t h, uint64_t ctx) { (void)h; (void)ctx; return 0; }
uint32_t fletch_win_audio_push(uint64_t h, const float *p, size_t s) { (void)h; (void)p; (void)s; return 0u; }
uint32_t fletch_win_audio_pull_test(uint64_t h, float *o, size_t s) { (void)h; (void)o; (void)s; return 0u; }
uint32_t fletch_win_audio_queued_frames(uint64_t h) { (void)h; return 0u; }
int32_t fletch_win_audio_is_live(uint64_t h) { (void)h; return 0; }
int32_t fletch_win_clipboard_get(uint8_t *o, size_t c) { (void)o; (void)c; return 0; }
int32_t fletch_win_clipboard_set(const uint8_t *u, size_t l) { (void)u; (void)l; return 0; }
int32_t fletch_win_file_dialog(int32_t s, const char *t, const char *d, const char *n, const char *f, uint8_t *o, size_t c) { (void)s; (void)t; (void)d; (void)n; (void)f; (void)o; (void)c; return 0; }
int32_t fletch_win_file_dialog_begin(int32_t s, const char *t, const char *d, const char *n, const char *f) { (void)s; (void)t; (void)d; (void)n; (void)f; return 0; }
int32_t fletch_win_file_dialog_poll(uint8_t *o, size_t c, int32_t *st, size_t sl) { (void)o; (void)c; if (st && sl > 0u) *st = 0; return 0; }
int32_t fletch_win_shell_open_url(const char *u) { (void)u; return 0; }
int32_t fletch_win_app_data_dir(const char *a, uint8_t *o, size_t c) { (void)a; (void)o; (void)c; return 0; }
int32_t fletch_win_poll_dropped_file(uint64_t h, uint8_t *o, size_t c) { (void)h; (void)o; (void)c; return 0; }
int32_t fletch_win_get_ime_preedit(uint64_t h, uint8_t *o, size_t c, uint32_t *cu, size_t cl) { (void)h; (void)o; (void)c; if (cu && cl > 0u) *cu = 0u; return 0; }

#endif // _WIN32
