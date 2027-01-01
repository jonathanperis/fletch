// Zero-dependency Node verifier for freestanding zero-import fletch_web & nebula_drift_web Wasm32 builds.
import fs from "node:fs";
import zlib from "node:zlib";
import assert from "node:assert/strict";
import { allocM15Scratch, freeM15Scratch, readM15MeshDescs, readM15Ext3D, readM15Shader2DDescs, readM15Shader3DDescs, readM15Shader3DDraws, readM15SkinMeshDescs, readM15SkinBindings, createWebHostHelpers, createAudioStreamer, attachWebInputListeners, createM15WebRenderer, WEB_INPUT_PACKET_EX_BYTES } from "./bridge.mjs";

const args = process.argv.slice(2);
if (args.length < 1) {
  console.error("usage: node verify.mjs <fletch_web.wasm> [--nebula <nebula_drift_web.wasm>] [--terra <terra_bot_web.wasm>] [--arena <collision_arena_web.wasm>] [--lantern <lantern_hollow_web.wasm>]");
  process.exit(2);
}

let nebulaPath = null;
let terraPath = null;
let arenaPath = null;
let lanternPath = null;
const wasmPath = args[0];
for (let i = 1; i < args.length; i++) {
  if (args[i] === "--nebula" && args[i + 1]) nebulaPath = args[++i];
  else if (args[i] === "--terra" && args[i + 1]) terraPath = args[++i];
  else if (args[i] === "--arena" && args[i + 1]) arenaPath = args[++i];
  else if (args[i] === "--lantern" && args[i + 1]) lanternPath = args[++i];
}

const bytes = fs.readFileSync(wasmPath);
const mod = new WebAssembly.Module(bytes);
const imports = WebAssembly.Module.imports(mod);
assert.equal(imports.length, 0, `Expected zero Wasm imports, got ${imports.length}`);

const inst = new WebAssembly.Instance(mod, {});
const e = inst.exports;
if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();

// 1. Render deterministic 3D+2D+text RGBA8 frame twice and verify exact checksum parity.
const w = 64, h = 48;
const fbBytes = w * h * 4;
const pFb1 = e.blood_alloc(fbBytes, 16) >>> 0;
const pFb2 = e.blood_alloc(fbBytes, 16) >>> 0;
assert.ok(pFb1 && pFb2, "blood_alloc failed");
const sum1 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 0, pFb1, fbBytes));
const sum2 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 0, pFb2, fbBytes));
assert.notEqual(sum1, 0n);
assert.equal(sum1, sum2, "Render must be deterministic across runs");
const sumTick1 = BigInt.asUintN(64, e.fletch_web_render_demo_rgba(w, h, 5, pFb2, fbBytes));
assert.notEqual(sum1, sumTick1, "Rotating 3D cube must change frame checksum");
e.blood_free(pFb1, fbBytes);
e.blood_free(pFb2, fbBytes);

// 2. Mix stereo f32 sine wave (plus phase-continuous variant).
const floats = 512;
const pcmBytes = floats * 4;
const pPcm = e.blood_alloc(pcmBytes, 16) >>> 0;
assert.ok(pPcm, "blood_alloc failed for PCM");
const frames = BigInt.asUintN(64, e.fletch_web_mix_sine_stereo(48000, 440.0, pPcm, floats));
assert.equal(frames, 256n);
const pcm = new Float32Array(e.memory.buffer, pPcm, floats);
let peak = 0;
for (let i = 0; i < pcm.length; i++) peak = Math.max(peak, Math.abs(pcm[i]));
assert.ok(peak > 0.2, `Expected peak > 0.2, got ${peak}`);
const ph1 = e.fletch_web_mix_sine_stereo_phase(48000, 440.0, 0.0, pPcm, floats);
const endSample = new Float32Array(e.memory.buffer, pPcm, floats)[floats - 2];
const ph2 = e.fletch_web_mix_sine_stereo_phase(48000, 440.0, ph1, pPcm, floats);
const nextSample = new Float32Array(e.memory.buffer, pPcm, floats)[0];
const expectedStep = Math.sin((256 * 2 * Math.PI * 440.0) / 48000.0) * 0.3535534;
assert.ok(Math.abs(nextSample - expectedStep) < 1e-4, `phase discontinuity: got ${nextSample}, expected ${expectedStep}`);
assert.ok(Math.abs(nextSample - endSample) < 0.03, `jump across chunk boundary: ${endSample} -> ${nextSample}`);
assert.ok(Number.isFinite(ph2) && ph2 >= 0 && ph2 < 6.2831854);
e.blood_free(pPcm, pcmBytes);

// 3. Measure ASCII text.
const label = Buffer.from("FLETCH\nWEBGPU!", "utf8");
const pStr = e.blood_alloc(label.length, 4) >>> 0;
new Uint8Array(e.memory.buffer, pStr, label.length).set(label);
assert.equal(e.fletch_web_measure_ascii(pStr, label.length, 8), 56);
e.blood_free(pStr, label.length);

// 4. Verify WebGPU / WebGL2 command-stream export + 400B PBR uniform block.
assert.equal(e.fletch_web_pack_uniforms_3d_size() >>> 0, 400);
const maxV3 = 4096, maxI3 = 8192, maxC3 = 64;
const maxV2 = 4096, maxI2 = 8192, maxC2 = 64;
const texBytes = 16 * 16 * 4;
const must = (n) => {
  const p = e.blood_alloc(n, 16) >>> 0;
  assert.ok(p, `blood_alloc(${n}) failed`);
  return { p, n };
};
const v3 = must(maxV3 * 36), i3 = must(maxI3 * 4), c3 = must(maxC3 * 16), u3 = must(400);
const v2 = must(maxV2 * 20), i2 = must(maxI2 * 4), c2 = must(maxC2 * 16), tex = must(texBytes), desc = must(48);
const okGpu = e.fletch_web_build_gpu_scene(320, 240, 7, v3.p, maxV3, i3.p, maxI3, c3.p, maxC3, u3.p, v2.p, maxV2, i2.p, maxI2, c2.p, maxC2, tex.p, texBytes, desc.p);
assert.equal(okGpu >>> 0, 1);
const d = new Uint32Array(e.memory.buffer, desc.p, 12);
const [v2Count, i2Count, c2Count, v3Count, i3Count, c3Count, texW, texH] = d;
assert.ok(v3Count > 100 && i3Count > 100 && c3Count === 3);
assert.ok(v2Count > 16 && i2Count > 16 && c2Count >= 2);
assert.equal(texW, 16);
assert.equal(texH, 16);
const uf = new Float32Array(e.memory.buffer, u3.p, 100);
assert.equal(uf[39], 1.0); // l0 Directional
assert.equal(uf[55], 2.0); // l1 Point
assert.equal(uf[71], 3.0); // l2 Spot
for (const b of [v3, i3, c3, u3, v2, i2, c2, tex, desc]) e.blood_free(b.p, b.n);

// 5. Verify M15 extended GPU scene export (shadows, skybox/IBL, instancing, GPU RT, PostFX Bloom).
const mv3 = must(8192 * 36), mi3 = must(24576 * 4), md3 = must(64 * 16), mu3 = must(32 * 400);
const mv2 = must(4096 * 20), mi2 = must(8192 * 4), md2 = must(64 * 16), mtd = must(16 * 16), mtp = must(65536), mhdr = must(64);
const msd3 = must(32 * 32), md3x = must(32 * 32), minst = must(64 * 80), md2x = must(128 * 32);
const mrtd = must(8 * 32), mpfx = must(16 * 64), menv = must(144), msky = must(192), mehdr = must(64);
const okM15 = e.fletch_web_build_m15_scene(
  640, 480, 0,
  mv3.p, 8192, mi3.p, 24576, md3.p, 64, mu3.p, 32,
  mv2.p, 4096, mi2.p, 8192, md2.p, 64, mtd.p, 16, mtp.p, 65536, mhdr.p,
  msd3.p, 32, md3x.p, 32, minst.p, 64, md2x.p, 128, mrtd.p, 8, mpfx.p, 16,
  menv.p, msky.p, mehdr.p,
) >>> 0;
assert.equal(okM15, 1, "fletch_web_build_m15_scene failed");
const eh = new Uint32Array(e.memory.buffer, mehdr.p, 16);
const [sd3C, d3xC, instC, d2xC, rtC, pfxC, hasSky, hasSh, shSize] = eh;
assert.ok(sd3C >= 2, `expected shadow_d3 >= 2, got ${sd3C}`);
assert.ok(d3xC >= 3, `expected d3_ex >= 3, got ${d3xC}`);
assert.equal(instC, 8, `expected inst == 8, got ${instC}`);
assert.equal(rtC, 1, `expected rt == 1, got ${rtC}`);
assert.equal(pfxC, 1, `expected postfx == 1, got ${pfxC}`);
assert.equal(hasSky, 1, `expected has_skybox == 1, got ${hasSky}`);
assert.equal(hasSh, 1, `expected has_shadow == 1, got ${hasSh}`);
assert.equal(shSize, 512, `expected shadow_map_size == 512, got ${shSize}`);
const pfx0 = new Uint32Array(e.memory.buffer, mpfx.p, 4);
assert.equal(pfx0[0], 1, `expected PostFxKind.Bloom (1), got ${pfx0[0]}`);
assert.ok(pfx0[1] !== 0, "expected non-zero PostFX source RT texture slot");
const mh = new Uint32Array(e.memory.buffer, mhdr.p, 16);
assert.ok(mh[7] >= 4, `expected texCount >= 4, got ${mh[7]}`);
const md3xu = new Uint32Array(e.memory.buffer, md3x.p, d3xC * 8);
const mu3f = new Float32Array(e.memory.buffer, mu3.p, 32 * 100);
let foundPbr = false, foundReset = false;
for (let i = 0; i < d3xC; i++) {
  const ui = md3xu[i * 8 + 2];
  const flags = md3xu[i * 8 + 7];
  const pbrMask = flags & 0x3FFFFFFF;
  const ub = ui * 100;
  if (pbrMask !== 0) {
    const ns = pbrMask & 1023, ms = (pbrMask >>> 10) & 1023, es = (pbrMask >>> 20) & 1023;
    assert.ok(ns !== 0 && ms !== 0 && es !== 0, `expected all 3 10-bit PBR slots, got ${ns}/${ms}/${es}`);
    assert.equal(mu3f[ub + 19], 15.0, `expected camera_pos.w == 15.0 (1|2|4|8), got ${mu3f[ub + 19]}`);
    assert.ok(Math.abs(mu3f[ub + 35] - 0.9) < 0.001, `expected mat_emissive.w == 0.9, got ${mu3f[ub + 35]}`);
    assert.ok(Math.abs(mu3f[ub + 98] - 0.8) < 0.001, `expected l3_cone.z == 0.8, got ${mu3f[ub + 98]}`);
    foundPbr = true;
  } else {
    assert.equal(mu3f[ub + 19], 0.0, `expected non-PBR draw camera_pos.w == 0.0, got ${mu3f[ub + 19]}`);
    foundReset = true;
  }
}
assert.ok(foundPbr && foundReset, `expected both PBR and reset draws (foundPbr=${foundPbr}, foundReset=${foundReset})`);
const md2xu = new Uint32Array(e.memory.buffer, md2x.p, d2xC * 8);
let hasAdd = false, hasMul = false, hasSc = false;
for (let i = 0; i < d2xC; i++) {
  const fl = md2xu[i * 8 + 3];
  const bm = (fl >>> 3) & 3;
  if (bm === 1) hasAdd = true;
  if (bm === 2) hasMul = true;
  if ((fl & 32) !== 0) hasSc = true;
}
assert.ok(hasAdd && hasMul && hasSc, `expected Additive/Multiply/Scissor in d2_ex (${hasAdd}/${hasMul}/${hasSc})`);
for (const b of [mv3, mi3, md3, mu3, mv2, mi2, md2, mtd, mtp, mhdr, msd3, md3x, minst, md2x, mrtd, mpfx, menv, msky, mehdr]) e.blood_free(b.p, b.n);

// 6. Verify retained GpuMeshId Wasm32 export (dirty -> clean), readM15MeshDescs, and createWebHostHelpers.
{
  const gv3 = must(256 * 36), gi3 = must(512 * 4), gd3 = must(32 * 16), gu3 = must(16 * 400);
  const gv2 = must(2048 * 20), gi2 = must(4096 * 4), gd2 = must(32 * 16), gtd = must(8 * 16), gtp = must(4096), ghdr = must(64);
  const gsd3 = must(16 * 32), gd3x = must(16 * 32), ginst = must(16 * 80), gd2x = must(64 * 32);
  const grtd = must(4 * 32), gpfx = must(4 * 64), genv = must(144), gsky = must(192), gehdr = must(64);
  const gmd = must(8 * 32), gmv = must(512 * 36), gmi = must(1024 * 4), gmc = must(4 * 4);
  const runGm = (cleanFlag) => e.fletch_web_build_gpumesh_frame(
    320, 240, 1, cleanFlag,
    gv3.p, 256, gi3.p, 512, gd3.p, 32, gu3.p, 16,
    gv2.p, 2048, gi2.p, 4096, gd2.p, 32, gtd.p, 8, gtp.p, 4096, ghdr.p,
    gsd3.p, 16, gd3x.p, 16, ginst.p, 16, gd2x.p, 64, grtd.p, 4, gpfx.p, 4,
    genv.p, gsky.p, gehdr.p,
    gmd.p, 8, gmv.p, 512, gmi.p, 1024, gmc.p, 4,
  ) >>> 0;
  assert.equal(runGm(0), 1, "fletch_web_build_gpumesh_frame(0) failed");
  const gh = new Uint32Array(e.memory.buffer, ghdr.p, 16);
  const geh = new Uint32Array(e.memory.buffer, gehdr.p, 16);
  const mc0 = new Uint32Array(e.memory.buffer, gmc.p, 4);
  assert.equal(gh[0], 0, `expected v3_count == 0 in retained mode, got ${gh[0]}`);
  assert.equal(gh[1], 0, `expected i3_count == 0 in retained mode, got ${gh[1]}`);
  assert.equal(geh[0], 1, `expected 1 retained shadow draw, got ${geh[0]}`);
  assert.equal(geh[1], 2, `expected 2 retained color draws, got ${geh[1]}`);
  assert.equal(mc0[0], 2, `expected 2 mesh descriptors, got ${mc0[0]}`);
  assert.ok(mc0[1] > 0 && mc0[2] > 0, `expected dirty geometry counts, got ${mc0[1]}/${mc0[2]}`);
  const d0 = readM15MeshDescs(e.memory, gmd.p, mc0[0]);
  assert.equal(d0.length, 2);
  assert.ok(d0[0].flags === 3 && d0[0].vertCount > 0 && d0[0].idxCount > 0);
  const d3xGm = new Uint32Array(e.memory.buffer, gd3x.p, geh[1] * 8);
  assert.ok((d3xGm[6] >>> 16) > 0 && (d3xGm[14] >>> 16) > 0, "expected packed meshSlot in target_rt upper 16 bits");
  assert.equal(runGm(1), 1, "fletch_web_build_gpumesh_frame(1) failed");
  const mc1 = new Uint32Array(e.memory.buffer, gmc.p, 4);
  assert.equal(mc1[0], 2);
  assert.equal(mc1[1], 0, `expected 0 dirty verts on clean export, got ${mc1[1]}`);
  assert.equal(mc1[2], 0, `expected 0 dirty indices on clean export, got ${mc1[2]}`);
  const d1 = readM15MeshDescs(e.memory, gmd.p, mc1[0]);
  assert.ok(d1[0].flags === 2 && d1[0].vertCount === 0 && d1[0].idxCount === 0);
  for (const b of [gv3, gi3, gd3, gu3, gv2, gi2, gd2, gtd, gtp, ghdr, gsd3, gd3x, ginst, gd2x, grtd, gpfx, genv, gsky, gehdr, gmd, gmv, gmi, gmc]) e.blood_free(b.p, b.n);

  const helpers = createWebHostHelpers();
  assert.equal(helpers.storageGet("k"), null);
  assert.equal(helpers.storageSet("k", "v"), false, "storageSet must return false when localStorage is absent");
  assert.equal(helpers.storageRemove("k"), false, "storageRemove must return false when localStorage is absent");
  assert.equal(helpers.downloadBlob("a.bin", new Uint8Array([1, 2, 3])), false, "downloadBlob must return false when document is absent");
  assert.equal(helpers.openUrl("javascript:alert(1)"), false, "openUrl must reject javascript: scheme");
  assert.equal(helpers.openUrl("file:///etc/passwd"), false, "openUrl must reject file: scheme");
  assert.equal(helpers.openUrl("https://example.com/\nbad"), false, "openUrl must reject control chars");
  assert.equal(helpers.openUrl("https://example.com/"), false, "openUrl returns false cleanly when window.open absent");
  const detachDrop = helpers.attachFileDrop(null, () => {});
  assert.equal(typeof detachDrop, "function", "attachFileDrop must return detach closure");
  detachDrop();
  const fakeListeners = {};
  let droppedFiles = null;
  const fakeEl = {
    addEventListener(name, fn) { fakeListeners[name] = fn; },
    removeEventListener(name, fn) { if (fakeListeners[name] === fn) delete fakeListeners[name]; },
  };
  const detachReal = helpers.attachFileDrop(fakeEl, (files) => { droppedFiles = files; });
  fakeListeners.dragover({ preventDefault() {}, dataTransfer: {} });
  fakeListeners.drop({ preventDefault() {}, dataTransfer: { files: [{ name: "scene.glb" }] } });
  assert.equal(droppedFiles?.length, 1, "attachFileDrop must deliver dropped files");
  assert.equal(droppedFiles[0].name, "scene.glb");
  detachReal();
  assert.equal(fakeListeners.drop, undefined, "attachFileDrop detach must remove listener");
}

// 7. Verify linear HDR RGBA16F + readable Depth32F + diorama PostFX (AgX, Dual-Kawase, TiltShift, SSAO, Mist).
{
  const hv3 = must(2048 * 36), hi3 = must(4096 * 4), hd3 = must(32 * 16), hu3 = must(32 * 400);
  const hv2 = must(2048 * 20), hi2 = must(4096 * 4), hd2 = must(32 * 16), htd = must(8 * 16), htp = must(4096), hhdr = must(64);
  const hsd3 = must(32 * 32), hd3x = must(32 * 32), hinst = must(16 * 80), hd2x = must(64 * 32);
  const hrtd = must(8 * 32), hpfx = must(16 * 64), henv = must(144), hsky = must(192), hehdr = must(64);
  const okHdr = e.fletch_web_build_hdr_diorama_frame(
    320, 240, 2,
    hv3.p, 2048, hi3.p, 4096, hd3.p, 32, hu3.p, 32,
    hv2.p, 2048, hi2.p, 4096, hd2.p, 32, htd.p, 8, htp.p, 4096, hhdr.p,
    hsd3.p, 32, hd3x.p, 32, hinst.p, 16, hd2x.p, 64, hrtd.p, 8, hpfx.p, 16,
    henv.p, hsky.p, hehdr.p,
  ) >>> 0;
  assert.equal(okHdr, 1, "fletch_web_build_hdr_diorama_frame failed");
  const hh = new Uint32Array(e.memory.buffer, hhdr.p, 16);
  const heh = new Uint32Array(e.memory.buffer, hehdr.p, 16);
  assert.equal(heh[4], 6, `expected 6 HDR RTs, got ${heh[4]}`);
  assert.equal(heh[5], 7, `expected 7 diorama PostFX cmds, got ${heh[5]}`);
  const rtdU = new Uint32Array(e.memory.buffer, hrtd.p, heh[4] * 8);
  for (let i = 0; i < heh[4]; i++) {
    const pad1 = rtdU[i * 8 + 7];
    assert.ok((pad1 & 0x10000) !== 0, `expected HDR flag on RT ${i}`);
    assert.ok((pad1 & 0xFFFF) > 0, `expected depthTexSlot > 0 on RT ${i}`);
  }
  const u3F = new Float32Array(e.memory.buffer, hu3.p, hh[3] * 100);
  assert.ok(hh[3] >= 1 && u3F[99] === 1.0, `expected u3[0].l3_cone[3] == 1.0 on HDR RT, got ${u3F[99]}`);
  const pfxU = new Uint32Array(e.memory.buffer, hpfx.p, heh[5] * 16);
  const seenKinds = new Set();
  for (let i = 0; i < heh[5]; i++) seenKinds.add(pfxU[i * 16]);
  for (const k of [7, 8, 9, 10, 11, 12]) {
    assert.ok(seenKinds.has(k), `expected diorama PostFX kind ${k} in [${Array.from(seenKinds).join(",")}]`);
  }
  for (const b of [hv3, hi3, hd3, hu3, hv2, hi2, hd2, htd, htp, hhdr, hsd3, hd3x, hinst, hd2x, hrtd, hpfx, henv, hsky, hehdr]) e.blood_free(b.p, b.n);
}

// 8. Verify M57 diorama export (GGX/clearcoat/wrap-SSS, fog, 2-cascade CSM/PCSS, >4 lights, custom 3D WGSL shaders).
{
  const dv3 = must(4096 * 36), di3 = must(12288 * 4), dd3 = must(32 * 16), du3 = must(32 * 400);
  const dv2 = must(2048 * 20), di2 = must(4096 * 4), dd2 = must(32 * 16), dtd = must(8 * 16), dtp = must(4096), dhdr = must(64);
  const dsd3 = must(32 * 32), dd3x = must(32 * 32), dinst = must(16 * 80), dd2x = must(64 * 32);
  const drtd = must(8 * 32), dpfx = must(16 * 64), denv = must(144), dsky = must(192), dehdr = must(64);
  const dext3 = must(960), dcdesc = must(8 * 40), dcdraw = must(8 * 1552), dcsrc = must(131072);
  const okM57 = e.fletch_web_build_m57_diorama_frame(
    320, 240, 8,
    dv3.p, 4096, di3.p, 12288, dd3.p, 32, du3.p, 32,
    dv2.p, 2048, di2.p, 4096, dd2.p, 32, dtd.p, 8, dtp.p, 4096, dhdr.p,
    dsd3.p, 32, dd3x.p, 32, dinst.p, 16, dd2x.p, 64, drtd.p, 8, dpfx.p, 16,
    denv.p, dsky.p, dehdr.p,
    dext3.p, dcdesc.p, 8, dcdraw.p, 8, dcsrc.p, 131072,
  ) >>> 0;
  assert.equal(okM57, 1, "fletch_web_build_m57_diorama_frame failed");
  const meh = new Uint32Array(e.memory.buffer, dehdr.p, 16);
  assert.ok((meh[9] & 1) !== 0, `expected hasExt3d bit set in pad0=${meh[9]}`);
  assert.ok((meh[9] & 2) !== 0, `expected csmEnabled bit set in pad0=${meh[9]}`);
  assert.ok(meh[10] >= 2, `expected c3dDescCount >= 2, got ${meh[10]}`);
  assert.ok(meh[11] >= 2, `expected c3dDrawCount >= 2, got ${meh[11]}`);
  assert.ok(meh[12] > 500, `expected c3dSrcBytes > 500, got ${meh[12]}`);
  const extBytes = readM15Ext3D(e.memory, dext3.p);
  const extF = new Float32Array(extBytes.buffer, extBytes.byteOffset, 240);
  assert.ok(extF[0] > 0.5 && extF[1] > 0.5 && extF[3] > 0.1, `expected GGX/clearcoat/SSS active: ${extF[0]},${extF[1]},${extF[3]}`);
  assert.ok(extF[11] > 0.5, `expected fog mode active: ${extF[11]}`);
  assert.ok(extF[36] > 0.5 && extF[38] > 0.5, `expected CSM+PCSS active: ${extF[36]},${extF[38]}`);
  assert.equal(extF[40], 8, `expected 8 extra lights, got ${extF[40]}`);
  const descs = readM15Shader3DDescs(e.memory, dcdesc.p, meh[10]);
  const draws = readM15Shader3DDraws(e.memory, dcdraw.p, meh[11]);
  assert.equal(descs.length, meh[10]);
  assert.equal(draws.byteLength, meh[11] * 1552);
  assert.ok(descs[0].wgslLen > 100 && descs[0].vsLen > 100 && descs[0].fsLen > 100);
  for (const b of [dv3, di3, dd3, du3, dv2, di2, dd2, dtd, dtp, dhdr, dsd3, dd3x, dinst, dd2x, drtd, dpfx, denv, dsky, dehdr, dext3, dcdesc, dcdraw, dcsrc]) e.blood_free(b.p, b.n);
}

// 9. Verify M85 scene export (192B skybox starfield/aurora/palette, vec4 tangents, R5-03 custom 2D depth+shadow PostFX).
{
  const mv3 = must(4096 * 36), mi3 = must(12288 * 4), md3 = must(32 * 16), mu3 = must(32 * 400);
  const mv2 = must(2048 * 20), mi2 = must(4096 * 4), md2 = must(32 * 16), mtd = must(8 * 16), mtp = must(4096), mhdr = must(64);
  const msd3 = must(32 * 32), md3x = must(32 * 32), minst = must(16 * 80), md2x = must(64 * 32);
  const mrtd = must(8 * 32), mpfx = must(16 * 64), menv = must(144), msky = must(192), mehdr = must(64);
  const mext3 = must(960), mcdesc = must(8 * 40), mcdraw = must(8 * 1552), mcsrc = must(131072);
  const mc2desc = must(8 * 32), mc2draw = must(8 * 368), mc2src = must(65536);
  const mv3t = must(4096 * 16), mtmd = must(8 * 16), mtmt = must(4096 * 16), mtc = must(4 * 4);
  const okM85 = e.fletch_web_build_m85_scene(
    320, 240, 4,
    mv3.p, 4096, mi3.p, 12288, md3.p, 32, mu3.p, 32,
    mv2.p, 2048, mi2.p, 4096, md2.p, 32, mtd.p, 8, mtp.p, 4096, mhdr.p,
    msd3.p, 32, md3x.p, 32, minst.p, 16, md2x.p, 64, mrtd.p, 8, mpfx.p, 16,
    menv.p, msky.p, mehdr.p,
    mext3.p, mcdesc.p, 8, mcdraw.p, 8, mcsrc.p, 131072,
    mc2desc.p, 8, mc2draw.p, 8, mc2src.p, 65536,
    mv3t.p, 4096 * 4, mtmd.p, 8 * 4, mtmt.p, 4096 * 4, mtc.p, 4,
  ) >>> 0;
  assert.equal(okM85, 1, "fletch_web_build_m85_scene failed");
  const meh = new Uint32Array(e.memory.buffer, mehdr.p, 16);
  const skyF = new Float32Array(e.memory.buffer, msky.p, 48);
  assert.ok(skyF[20] > 0.5 && skyF[21] > 0.5, `expected sky star_density/aurora_strength > 0.5, got ${skyF[20]},${skyF[21]}`);
  let skyPalSum = 0;
  for (let i = 32; i < 48; i++) skyPalSum += Math.abs(skyF[i]);
  assert.ok(skyPalSum > 0.1, `expected non-zero 192B skybox palette floats at skyF[32..47], got sum=${skyPalSum}`);
  const c2dDescC = meh[14] & 0xFFFF;
  const c2dDrawC = meh[14] >>> 16;
  const c2dSrcB = meh[15];
  assert.ok(c2dDescC >= 1 && c2dDrawC >= 1 && c2dSrcB > 100, `expected custom 2D shader export, got ${c2dDescC}/${c2dDrawC}/${c2dSrcB}`);
  const tc = new Uint32Array(e.memory.buffer, mtc.p, 4);
  assert.ok(tc[0] >= 4, `expected v3_tangs floats >= 4, got ${tc[0]}`);
  const c3dDescs = readM15Shader3DDescs(e.memory, mcdesc.p, meh[10]);
  assert.ok(c3dDescs.length >= 1);
  const c3dSrc = new Uint8Array(e.memory.buffer, mcsrc.p, meh[12]);
  const c3dWgsl = new TextDecoder().decode(c3dSrc.subarray(c3dDescs[0].wgslOff, c3dDescs[0].wgslOff + c3dDescs[0].wgslLen));
  assert.ok(c3dWgsl.includes("@location(9)"), "expected tangent @location(9) in M85 Shader3D WGSL");
  const c2dSrc = new Uint8Array(e.memory.buffer, mc2src.p, c2dSrcB);
  const c2dU = new Uint32Array(e.memory.buffer, mc2desc.p, c2dDescC * 8);
  const c2dWgsl = new TextDecoder().decode(c2dSrc.subarray(c2dU[2], c2dU[2] + c2dU[3]));
  const c2dGlsl = new TextDecoder().decode(c2dSrc.subarray(c2dU[4], c2dU[4] + c2dU[5]));
  assert.ok(c2dWgsl.includes("vs_c2d") && c2dWgsl.includes("fs_c2d"), "expected WGSL 2D entry points");
  assert.ok(c2dGlsl.includes("#version 300 es") && c2dGlsl.includes("_depth_tex") && c2dGlsl.includes("_shadow_tex"), "expected GLSL ES 3.00 depth+shadow samplers");
  for (const b of [mv3, mi3, md3, mu3, mv2, mi2, md2, mtd, mtp, mhdr, msd3, md3x, minst, md2x, mrtd, mpfx, menv, msky, mehdr, mext3, mcdesc, mcdraw, mcsrc, mc2desc, mc2draw, mc2src, mv3t, mtmd, mtmt, mtc]) e.blood_free(b.p, b.n);
}

// 10. Verify flagship PBR & Shader Diorama showcase export (Golden Hour & Aurora Night + Colliders).
{
  const sv3 = must(65536 * 36), si3 = must(196608 * 4), sd3 = must(512 * 16), su3 = must(512 * 400);
  const sv2 = must(8192 * 20), si2 = must(24576 * 4), sd2 = must(128 * 16), std = must(64 * 16), stp = must(4194304), shdr = must(64);
  const ssd3 = must(256 * 32), sd3x = must(512 * 32), sinst = must(512 * 80), sd2x = must(128 * 32);
  const srtd = must(16 * 32), spfx = must(24 * 64), senv = must(144), ssky = must(192), sehdr = must(64);
  const sext3 = must(960), scdesc = must(16 * 40), scdraw = must(32 * 1552), scsrc = must(262144);
  const sc2desc = must(8 * 32), sc2draw = must(8 * 368), sc2src = must(65536);
  const sv3t = must(65536 * 16), stmd = must(8 * 16), stmt = must(65536 * 16), stc = must(16);
  for (const flags of [0, 3]) {
    const okShow = e.fletch_web_build_showcase_frame(
      320, 240, 1.5, 0.45, 0.21, 9.4, flags,
      sv3.p, 65536, si3.p, 196608, sd3.p, 512, su3.p, 512,
      sv2.p, 8192, si2.p, 24576, sd2.p, 128, std.p, 64, stp.p, 4194304, shdr.p,
      ssd3.p, 256, sd3x.p, 512, sinst.p, 512, sd2x.p, 128, srtd.p, 16, spfx.p, 24,
      senv.p, ssky.p, sehdr.p,
      sext3.p, scdesc.p, 16, scdraw.p, 32, scsrc.p, 262144,
      sc2desc.p, 8, sc2draw.p, 8, sc2src.p, 65536,
      sv3t.p, 65536 * 4, stmd.p, 8 * 4, stmt.p, 65536 * 4, stc.p, 4,
    ) >>> 0;
    assert.equal(okShow, 1, `fletch_web_build_showcase_frame failed (flags=${flags})`);
    const seh = new Uint32Array(e.memory.buffer, sehdr.p, 16);
    assert.ok(seh[1] >= 12 && seh[4] >= 5 && seh[5] >= 5, `showcase counts low: ${Array.from(seh).slice(0, 8)}`);
    assert.ok((seh[6] & 1) === 1 && (seh[6] >>> 8) >= 1, `expected HDR RT skybox bit in showcase has_skybox=${seh[6]}`);
    assert.ok(seh[10] >= 2 && seh[11] >= 2, `expected water + monolith custom 3D shaders, got ${seh[10]}/${seh[11]}`);
  }
  // Persistent ShowcaseWebSession: cold -> warm (0B tex/c3d) -> Aurora toggle (caches both IBL probes) -> 30f zero heap growth -> context loss -> destroy.
  if (typeof e.fletch_web_showcase_session_create === "function") {
    const sh = BigInt(e.fletch_web_showcase_session_create(320, 240));
    assert.ok(sh !== 0n, "fletch_web_showcase_session_create failed");
    const runShowSess = (t, flags) => e.fletch_web_showcase_session_frame(
      sh, 320, 240, t, 0.45, 0.21, 9.4, flags >>> 0,
      sv3.p, 65536, si3.p, 196608, sd3.p, 512, su3.p, 512,
      sv2.p, 8192, si2.p, 24576, sd2.p, 128, std.p, 64, stp.p, 4194304, shdr.p,
      ssd3.p, 256, sd3x.p, 512, sinst.p, 512, sd2x.p, 128, srtd.p, 16, spfx.p, 24,
      senv.p, ssky.p, sehdr.p,
      sext3.p, scdesc.p, 16, scdraw.p, 32, scsrc.p, 262144,
      sc2desc.p, 8, sc2draw.p, 8, sc2src.p, 65536,
      sv3t.p, 65536 * 4, stmd.p, 8 * 4, stmt.p, 65536 * 4, stc.p, 4,
    ) >>> 0;
    assert.equal(runShowSess(1.0, 0), 1, "showcase session cold frame failed");
    const shCold = new Uint32Array(e.memory.buffer, shdr.p, 16);
    const sehCold = new Uint32Array(e.memory.buffer, sehdr.p, 16);
    assert.ok(shCold[8] > 0 && sehCold[12] > 0, `expected cold showcase upload, got tex=${shCold[8]} c3d=${sehCold[12]}`);
    assert.equal(runShowSess(1.016, 0x80000000), 1, "showcase session warm frame failed");
    const shWarm = new Uint32Array(e.memory.buffer, shdr.p, 16);
    const sehWarm = new Uint32Array(e.memory.buffer, sehdr.p, 16);
    assert.equal(shWarm[8], 0, `expected 0 warm texBytes on showcase session, got ${shWarm[8]}`);
    assert.equal(sehWarm[12], 0, `expected 0 warm c3dSrcBytes on showcase session, got ${sehWarm[12]}`);
    // Both day & aurora IBL probes were exported on cold frame 1, so toggling between Day & Aurora is 0 B.
    assert.equal(runShowSess(1.032, 0x80000001), 1, "showcase session aurora toggle frame failed");
    assert.equal(new Uint32Array(e.memory.buffer, shdr.p, 16)[8], 0, "expected 0 texBytes on first aurora toggle");
    assert.equal(runShowSess(1.048, 0x80000001), 1, "showcase session aurora warm frame failed");
    assert.equal(new Uint32Array(e.memory.buffer, shdr.p, 16)[8], 0, "expected 0 texBytes on repeat aurora frame");
    assert.equal(runShowSess(1.064, 0x80000000), 1, "showcase session day warm toggle failed");
    assert.equal(new Uint32Array(e.memory.buffer, shdr.p, 16)[8], 0, "expected 0 texBytes toggling back to day");
    assert.equal(new Uint32Array(e.memory.buffer, sehdr.p, 16)[12], 0, "expected 0 c3dSrcBytes across mode toggles");
    const memBefore = e.memory.buffer.byteLength;
    for (let i = 0; i < 30; i++) assert.equal(runShowSess(1.1 + i * 0.016, 0x80000000 | (i & 1)), 1);
    assert.equal(e.memory.buffer.byteLength, memBefore, "showcase session Wasm memory grew across 30 frames");
    // Context-loss recovery (KEY_TEX_CACHED cleared) re-emits pixels & shader sources.
    assert.equal(runShowSess(1.6, 0), 1, "showcase session context-loss frame failed");
    assert.ok(new Uint32Array(e.memory.buffer, shdr.p, 16)[8] > 0, "expected tex re-upload after context loss");
    assert.ok(new Uint32Array(e.memory.buffer, sehdr.p, 16)[12] > 0, "expected c3d re-export after context loss");
    assert.equal(runShowSess(1.616, 0x80000000), 1, "showcase session post-recovery warm frame failed");
    assert.equal(new Uint32Array(e.memory.buffer, shdr.p, 16)[8], 0, "expected 0 texBytes after recovery warm");
    e.fletch_web_showcase_session_destroy(sh);
  }
  for (const b of [sv3, si3, sd3, su3, sv2, si2, sd2, std, stp, shdr, ssd3, sd3x, sinst, sd2x, srtd, spfx, senv, ssky, sehdr, sext3, scdesc, scdraw, scsrc, sc2desc, sc2draw, sc2src, sv3t, stmd, stmt, stc]) e.blood_free(b.p, b.n);
}

// 11. Verify hardware GPU skeletal skinning export (rest vs rotated bone pose, shadow + built-in + custom Shader3D).
{
  const kv3 = must(2048 * 36), ki3 = must(4096 * 4), kd3 = must(32 * 16), ku3 = must(32 * 400);
  const kv2 = must(2048 * 20), ki2 = must(4096 * 4), kd2 = must(32 * 16), ktd = must(8 * 16), ktp = must(4096), khdr = must(64);
  const ksd3 = must(32 * 32), kd3x = must(32 * 32), kinst = must(32 * 80), kd2x = must(64 * 32);
  const krtd = must(8 * 32), kpfx = must(8 * 64), kenv = must(144), ksky = must(192), kehdr = must(64);
  const kext3 = must(960), kcdesc = must(8 * 40), kcdraw = must(16 * 1552), kcsrc = must(131072);
  const kmd = must(8 * 32), kmv = must(4096 * 36), kmi = must(12288 * 4), kmc = must(4 * 4);
  const kv3t = must(4096 * 16), ktmd = must(8 * 16), ktmt = must(4096 * 16), ktc = must(4 * 4);
  const ksd = must(8 * 16), ksj = must(4096 * 4), ksw = must(4096 * 16), ksp = must(16 * 4096), ksb = must(32 * 12), ksc = must(4 * 4);
  const runSkin = (pose) => e.fletch_web_build_skin_frame(
    320, 240, pose,
    kv3.p, 2048, ki3.p, 4096, kd3.p, 32, ku3.p, 32,
    kv2.p, 2048, ki2.p, 4096, kd2.p, 32, ktd.p, 8, ktp.p, 4096, khdr.p,
    ksd3.p, 32, kd3x.p, 32, kinst.p, 32, kd2x.p, 64, krtd.p, 8, kpfx.p, 8,
    kenv.p, ksky.p, kehdr.p,
    kext3.p, kcdesc.p, 8, kcdraw.p, 16, kcsrc.p, 131072,
    kmd.p, 8, kmv.p, 4096, kmi.p, 12288, kmc.p, 4,
    kv3t.p, 4096 * 4, ktmd.p, 8 * 4, ktmt.p, 4096 * 4, ktc.p, 4,
    ksd.p, 8 * 4, ksj.p, 4096 * 4, ksw.p, 4096 * 4, ksp.p, 16 * 1024, ksb.p, 32 * 3, ksc.p, 4,
  ) >>> 0;
  assert.equal(runSkin(0), 1, "fletch_web_build_skin_frame(0) failed");
  const sc0 = Array.from(new Uint32Array(e.memory.buffer, ksc.p, 4));
  assert.ok(sc0[0] >= 1 && sc0[1] > 0 && sc0[2] >= 3 && sc0[3] >= 3, `unexpected skin counts (pose=0): ${sc0.join(",")}`);
  const sDescs0 = readM15SkinMeshDescs(e.memory, ksd.p, sc0[0]);
  const sBinds0 = readM15SkinBindings(e.memory, ksb.p, sc0[3]);
  assert.ok(sDescs0[0].slot > 0 && sDescs0[0].vCount === sc0[1], `invalid skin mesh desc: ${JSON.stringify(sDescs0)}`);
  assert.ok(sBinds0.some((b) => b.tag === 1) && sBinds0.some((b) => b.tag === 0), `expected both shadow & color skin bindings: ${JSON.stringify(sBinds0)}`);
  const pal0 = new Float32Array(e.memory.buffer, ksp.p, sc0[2] * 1024).slice();
  assert.equal(runSkin(1), 1, "fletch_web_build_skin_frame(1) failed");
  const sc1 = Array.from(new Uint32Array(e.memory.buffer, ksc.p, 4));
  assert.equal(sc1[2], sc0[2], `expected palette count parity across poses: ${sc0[2]} vs ${sc1[2]}`);
  const pal1 = new Float32Array(e.memory.buffer, ksp.p, sc1[2] * 1024);
  let maxPalDiff = 0;
  for (let i = 0; i < Math.min(pal0.length, pal1.length); i++) maxPalDiff = Math.max(maxPalDiff, Math.abs(pal0[i] - pal1[i]));
  assert.ok(maxPalDiff > 0.25, `expected rotated bone palette diff > 0.25, got ${maxPalDiff}`);
  for (const b of [kv3, ki3, kd3, ku3, kv2, ki2, kd2, ktd, ktp, khdr, ksd3, kd3x, kinst, kd2x, krtd, kpfx, kenv, ksky, kehdr, kext3, kcdesc, kcdraw, kcsrc, kmd, kmv, kmi, kmc, kv3t, ktmd, ktmt, ktc, ksd, ksj, ksw, ksp, ksb, ksc]) e.blood_free(b.p, b.n);
}

// 11. Verify per-draw ext3d palette isolation (clearcoat + extra lights vs matte + empty).
{
  const ev3 = must(2048 * 36), ei3 = must(4096 * 4), ed3 = must(32 * 16), eu3 = must(32 * 400);
  const ev2 = must(2048 * 20), ei2 = must(4096 * 4), ed2 = must(32 * 16), etd = must(8 * 16), etp = must(4096), ehdr = must(64);
  const esd3 = must(16 * 32), ed3x = must(16 * 32), einst = must(16 * 80), ed2x = must(32 * 32);
  const ertd = must(4 * 32), epfx = must(4 * 64), eenv = must(144), esky = must(192), eehdr = must(64);
  const epal = must(8 * 960), eidx = must(16 * 4), ecnt = must(4);
  const okPal = e.fletch_web_ext3d_palette_frame(
    320, 240,
    ev3.p, 2048, ei3.p, 4096, ed3.p, 32, eu3.p, 32,
    ev2.p, 2048, ei2.p, 4096, ed2.p, 32, etd.p, 8, etp.p, 4096, ehdr.p,
    esd3.p, 16, ed3x.p, 16, einst.p, 16, ed2x.p, 32, ertd.p, 4, epfx.p, 4,
    eenv.p, esky.p, eehdr.p,
    epal.p, 8, eidx.p, 16, ecnt.p, 1,
  ) >>> 0;
  assert.equal(okPal, 1, "fletch_web_ext3d_palette_frame failed");
  const pcnt = new Uint32Array(e.memory.buffer, ecnt.p, 1)[0];
  assert.ok(pcnt >= 2, `expected ext3d palette count >= 2, got ${pcnt}`);
  const idxArr = new Uint32Array(e.memory.buffer, eidx.p, 2);
  assert.equal(idxArr[0], 0);
  assert.equal(idxArr[1], 1);
  const pal0 = new Float32Array(e.memory.buffer, epal.p, 240);
  const pal1 = new Float32Array(e.memory.buffer, epal.p + 960, 240);
  assert.ok(pal0[1] > 0.5 && pal0[40] > 0.5, `expected clearcoat+extra_lights in slot 0, got cc=${pal0[1]} ex=${pal0[40]}`);
  assert.equal(pal1[1], 0.0, `expected zero clearcoat bleed in slot 1, got ${pal1[1]}`);
  assert.equal(pal1[40], 0.0, `expected zero extra_lights bleed in slot 1, got ${pal1[40]}`);
  for (const b of [ev3, ei3, ed3, eu3, ev2, ei2, ed2, etd, etp, ehdr, esd3, ed3x, einst, ed2x, ertd, epfx, eenv, esky, eehdr, epal, eidx, ecnt]) e.blood_free(b.p, b.n);
}

{
  const bv3 = must(2048 * 36), bi3 = must(4096 * 4), bd3 = must(32 * 16), bu3 = must(32 * 400);
  const bv2 = must(2048 * 20), bi2 = must(4096 * 4), bd2 = must(32 * 16), btd = must(8 * 16), btp = must(4096), bhdr = must(64);
  const bsd3 = must(16 * 32), bd3x = must(16 * 32), binst = must(16 * 80), bd2x = must(32 * 32);
  const brtd = must(16 * 32), bpfx = must(16 * 64), benv = must(144), bsky = must(192), behdr = must(64);
  const okBloom = e.fletch_web_bloom_chain_frame(
    320, 240,
    bv3.p, 2048, bi3.p, 4096, bd3.p, 32, bu3.p, 32,
    bv2.p, 2048, bi2.p, 4096, bd2.p, 32, btd.p, 8, btp.p, 4096, bhdr.p,
    bsd3.p, 16, bd3x.p, 16, binst.p, 16, bd2x.p, 32, brtd.p, 16, bpfx.p, 16,
    benv.p, bsky.p, behdr.p,
  ) >>> 0;
  assert.equal(okBloom, 1, "fletch_web_bloom_chain_frame failed");
  const beh = new Uint32Array(e.memory.buffer, behdr.p, 16);
  const rtCnt = beh[4], pfxCnt = beh[5];
  assert.equal(rtCnt, 7, `expected 7 RT passes (scene + 3 down + 2 up + composite), got ${rtCnt}`);
  assert.equal(pfxCnt, 7, `expected 7 PostFX cmds (3 down + 2 up + composite + agx), got ${pfxCnt}`);
  const rtWords = new Uint32Array(e.memory.buffer, brtd.p, rtCnt * 8);
  const rtOrder = (i) => rtWords[i * 8 + 6];
  const rtRawSlot = (i) => rtWords[i * 8];
  assert.ok(rtOrder(1) < rtOrder(2) && rtOrder(2) < rtOrder(3), "downsample passOrder must ascend");
  assert.ok(rtOrder(3) < rtOrder(4) && rtOrder(4) < rtOrder(5) && rtOrder(5) < rtOrder(6), "upsample + composite passOrder must follow downsample");
  assert.ok((rtRawSlot(4) & 0x10000) !== 0 && (rtRawSlot(5) & 0x10000) !== 0 && (rtRawSlot(6) & 0x10000) !== 0, "re-entry passes must preserve prior color");
  for (const b of [bv3, bi3, bd3, bu3, bv2, bi2, bd2, btd, btp, bhdr, bsd3, bd3x, binst, bd2x, brtd, bpfx, benv, bsky, behdr]) e.blood_free(b.p, b.n);
}

console.log(`ok: ${wasmPath} (${bytes.length} bytes, 0 imports, fnv1a=${sum1}, peak=${peak.toFixed(3)}, gpu=${v3Count}v3/${i3Count}i3/${c3Count}c3/${v2Count}v2/${c2Count}c2, m15=${sd3C}sh/${d3xC}d3/${instC}inst/${d2xC}d2/${rtC}rt/${pfxC}pfx, gpumesh=ok, hdr_diorama=ok, m57_diorama=ok, m85=ok, showcase=ok, skin=ok, ext3d_palette=ok, bloom_chain=ok, helpers=ok)`);

if (nebulaPath) {
  const nb = fs.readFileSync(nebulaPath);
  const nmod = new WebAssembly.Module(nb);
  const nimp = WebAssembly.Module.imports(nmod);
  assert.equal(nimp.length, 0, `expected 0 Wasm imports in nebula_drift_web, got ${JSON.stringify(nimp)}`);
  const ninst = new WebAssembly.Instance(nmod, {});
  const ne = ninst.exports;
  if (typeof ne.__wasm_call_ctors === "function") ne.__wasm_call_ctors();
  const nm = (n) => {
    const p = ne.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `nebula blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = ne.nebula_web_state_bytes() >>> 0;
  const st = nm(stBytes), inp = nm(32);
  ne.nebula_web_init(42, st.p);
  const nv3 = nm(32768 * 36), ni3 = nm(98304 * 4), nd3 = nm(64 * 16), nu3 = nm(64 * 400);
  const nv2 = nm(8192 * 20), ni2 = nm(24576 * 4), nd2 = nm(128 * 16), ntd = nm(32 * 16), ntp = nm(262144), nhdr = nm(64);
  const nsd3 = nm(32 * 32), nd3x = nm(64 * 32), ninstb = nm(64 * 80), nd2x = nm(128 * 32);
  const nrtd = nm(8 * 32), npfx = nm(16 * 64), nenv = nm(144), nsky = nm(192), nehdr = nm(64);
  const okN = ne.nebula_web_frame(
    st.p, inp.p, 0.016, 320, 240,
    nv3.p, 32768, ni3.p, 98304, nd3.p, 64, nu3.p, 64,
    nv2.p, 8192, ni2.p, 24576, nd2.p, 128, ntd.p, 32, ntp.p, 262144, nhdr.p,
    nsd3.p, 32, nd3x.p, 64, ninstb.p, 64, nd2x.p, 128, nrtd.p, 8, npfx.p, 16,
    nenv.p, nsky.p, nehdr.p,
  ) >>> 0;
  assert.equal(okN, 1, `nebula_web_frame failed: ${okN}`);
  const hu = new Uint32Array(ne.memory.buffer, nhdr.p, 16);
  const ehu = new Uint32Array(ne.memory.buffer, nehdr.p, 16);
  const [nv3C, , nd3C, nu3C, nv2C, , nd2C, ntexC, ntexBytesC] = hu;
  assert.ok(nv3C > 0 && nd3C >= 3 && nu3C >= 3 && nv2C > 0 && nd2C >= 2, `unexpected nebula_web_frame hdr: ${Array.from(hu).join(",")}`);
  assert.equal(ntexC, 2, `expected exactly 2 CPU texture uploads (bg_tex + canyon_tex, no CPU pip_rt), got ${ntexC}`);
  assert.equal(ntexBytesC, 114688, `expected exactly 114688 uploaded texture bytes (128x96x4 + 128x128x4), got ${ntexBytesC}`);
  const [, d3xCount, , d2xCount, rtCount] = ehu;
  assert.equal(rtCount, 1, `expected 1 GPU RenderTexture (pip_rt), got ${rtCount}`);
  assert.ok(d3xCount >= 4 && d2xCount >= 3, `expected d3x >= 4 && d2x >= 3, got ${d3xCount}/${d2xCount}`);
  const rt0 = new Uint32Array(ne.memory.buffer, nrtd.p, 8);
  assert.equal(rt0[0], 1, `expected pip_rt rtSlot == 1, got ${rt0[0]}`);
  assert.ok(rt0[1] !== 0 && rt0[2] === 48 && rt0[3] === 36, `unexpected pip_rt desc: ${Array.from(rt0).join(",")}`);
  assert.ok(rt0[6] >= 1, `expected pip_rt passOrder (pad0) >= 1, got ${rt0[6]}`);
  const nd2xu = new Uint32Array(ne.memory.buffer, nd2x.p, d2xCount * 8);
  let hasRtDraw = false, hasPipOverlay = false;
  for (let i = 0; i < d2xCount; i++) {
    const slot = nd2xu[i * 8 + 2];
    const flags = nd2xu[i * 8 + 3];
    const targetRt = (flags >>> 8) & 255;
    if (targetRt === 1) hasRtDraw = true;
    if (targetRt === 0 && (flags & 1) !== 0 && slot === rt0[1]) hasPipOverlay = true;
  }
  assert.ok(hasRtDraw, "expected at least one d2_ex draw targeting GPU pip_rt (targetRt == 1)");
  assert.ok(hasPipOverlay, `expected main-screen overlay d2_ex draw binding pip_rt texSlot ${rt0[1]}`);
  const apcm = nm(256 * 2 * 4);
  const amixed = ne.nebula_web_mix_audio(st.p, 48000, apcm.p, 256 * 2) >>> 0;
  assert.equal(amixed, 256, `expected 256 nebula audio frames, got ${amixed}`);
  const af = new Float32Array(ne.memory.buffer, apcm.p, 256 * 2);
  let apeak = 0;
  for (let i = 0; i < af.length; i++) apeak = Math.max(apeak, Math.abs(af[i]));
  assert.ok(apeak > 0.01, `nebula audio peak too low: ${apeak}`);
  // Edge case: tiny sample_rate (< 4) and max u32 audio_phase must never trap or emit NaN/Inf.
  new Uint32Array(ne.memory.buffer, st.p, 16)[15] = 0xFFFFFFFF;
  const edgeMixed = ne.nebula_web_mix_audio(st.p, 1, apcm.p, 256 * 2) >>> 0;
  assert.equal(edgeMixed, 256, `expected 256 frames for edge nebula audio, got ${edgeMixed}`);
  const afEdge = new Float32Array(ne.memory.buffer, apcm.p, 256 * 2);
  for (let i = 0; i < afEdge.length; i++) assert.ok(Number.isFinite(afEdge[i]), `non-finite nebula audio at ${i}`);
  const wrappedPhase = new Uint32Array(ne.memory.buffer, st.p, 16)[15];
  assert.ok(wrappedPhase < 32000, `expected wrapped audio_phase < 32000, got ${wrappedPhase}`);
  // Multi-frame stability check (30 frames): Wasm memory & slot counts must stay bounded (A50).
  const memBytesAfter1 = ne.memory.buffer.byteLength;
  for (let fi = 0; fi < 30; fi++) {
    const okF = ne.nebula_web_frame(
      st.p, inp.p, 0.016, 320, 240,
      nv3.p, 32768, ni3.p, 98304, nd3.p, 64, nu3.p, 64,
      nv2.p, 8192, ni2.p, 24576, nd2.p, 128, ntd.p, 32, ntp.p, 262144, nhdr.p,
      nsd3.p, 32, nd3x.p, 64, ninstb.p, 64, nd2x.p, 128, nrtd.p, 8, npfx.p, 16,
      nenv.p, nsky.p, nehdr.p,
    ) >>> 0;
    assert.equal(okF, 1, `nebula_web_frame stability iter ${fi} failed`);
    const fh = new Uint32Array(ne.memory.buffer, nhdr.p, 16);
    const feh = new Uint32Array(ne.memory.buffer, nehdr.p, 16);
    assert.equal(fh[7], 2, `iter ${fi}: expected 2 uploaded textures, got ${fh[7]}`);
    assert.equal(feh[4], 1, `iter ${fi}: expected 1 RT, got ${feh[4]}`);
  }
  const memBytesAfter31 = ne.memory.buffer.byteLength;
  assert.equal(memBytesAfter31, memBytesAfter1, `Wasm memory grew across 30 frames: ${memBytesAfter1} -> ${memBytesAfter31}`);
  // Verify nebula_web_frame_v2 HDR skybox + PBR maps + bloom + AgX + CAS export when present.
  if (typeof ne.nebula_web_frame_v2 === "function") {
    const nv2v3 = nm(65536 * 36), nv2i3 = nm(196608 * 4), nv2d3 = nm(512 * 16), nv2u3 = nm(512 * 400);
    const nv2v2 = nm(8192 * 20), nv2i2 = nm(24576 * 4), nv2d2 = nm(128 * 16), nv2td = nm(64 * 16), nv2tp = nm(4194304);
    const nv2sd3 = nm(256 * 32), nv2d3x = nm(512 * 32), nv2inst = nm(512 * 80), nv2d2x = nm(128 * 32), nv2rt = nm(16 * 32), nv2pfx = nm(24 * 64);
    const next3d = nm(960);
    const okN2 = ne.nebula_web_frame_v2(
      st.p, inp.p, 0.016, 320, 240, 1,
      nv2v3.p, 65536, nv2i3.p, 196608, nv2d3.p, 512, nv2u3.p, 512,
      nv2v2.p, 8192, nv2i2.p, 24576, nv2d2.p, 128, nv2td.p, 64, nv2tp.p, 4194304, nhdr.p,
      nv2sd3.p, 256, nv2d3x.p, 512, nv2inst.p, 512, nv2d2x.p, 128, nv2rt.p, 16, nv2pfx.p, 24,
      nenv.p, nsky.p, nehdr.p, next3d.p,
    ) >>> 0;
    assert.equal(okN2, 1, "nebula_web_frame_v2 failed");
    const neh2 = new Uint32Array(ne.memory.buffer, nehdr.p, 16);
    assert.ok(neh2[4] >= 6 && neh2[5] >= 6 && (neh2[6] & 1) === 1, `unexpected nebula_v2 hdr: ${Array.from(neh2).slice(0, 8)}`);
    const nextF = new Float32Array(ne.memory.buffer, next3d.p, 4);
    assert.ok(nextF[0] > 0.5, `expected nebula v2 GGX PBR active (pbr_ext[0]=${nextF[0]})`);
    // Warm v2 frame with KEY_TEX_CACHED (bit 31) must emit zero texture upload bytes.
    new Uint32Array(ne.memory.buffer, inp.p, 1)[0] = 0x80000000;
    const okN2W = ne.nebula_web_frame_v2(
      st.p, inp.p, 0.016, 320, 240, 1,
      nv2v3.p, 65536, nv2i3.p, 196608, nv2d3.p, 512, nv2u3.p, 512,
      nv2v2.p, 8192, nv2i2.p, 24576, nv2d2.p, 128, nv2td.p, 64, nv2tp.p, 4194304, nhdr.p,
      nv2sd3.p, 256, nv2d3x.p, 512, nv2inst.p, 512, nv2d2x.p, 128, nv2rt.p, 16, nv2pfx.p, 24,
      nenv.p, nsky.p, nehdr.p, next3d.p,
    ) >>> 0;
    assert.equal(okN2W, 1, "nebula_web_frame_v2 warm KEY_TEX_CACHED failed");
    const nh2w = new Uint32Array(ne.memory.buffer, nhdr.p, 16);
    assert.equal(nh2w[8], 0, `expected nebula v2 warm tex_bytes == 0, got ${nh2w[8]}`);
    new Uint32Array(ne.memory.buffer, inp.p, 1)[0] = 0;
    for (const b of [nv2v3, nv2i3, nv2d3, nv2u3, nv2v2, nv2i2, nv2d2, nv2td, nv2tp, nv2sd3, nv2d3x, nv2inst, nv2d2x, nv2rt, nv2pfx, next3d]) ne.blood_free(b.p, b.n);
  }
  for (const b of [st, inp, nv3, ni3, nd3, nu3, nv2, ni2, nd2, ntd, ntp, nhdr, nsd3, nd3x, ninstb, nd2x, nrtd, npfx, nenv, nsky, nehdr, apcm]) ne.blood_free(b.p, b.n);
  console.log(`ok: ${nebulaPath} (${nb.length} bytes, 0 imports, st=${stBytes}B, gpu=${nv3C}v3/${nd3C}d3/${nu3C}u3/${nv2C}v2/${nd2C}d2/${ntexC}tex/${rtCount}rt/${d3xCount}d3x/${d2xCount}d2x, audio_peak=${apeak.toFixed(3)}, stable30=ok)`);
}

if (terraPath) {
  const tb = fs.readFileSync(terraPath);
  const tmod = new WebAssembly.Module(tb);
  const timp = WebAssembly.Module.imports(tmod);
  assert.equal(timp.length, 0, `expected 0 Wasm imports in terra_bot_web, got ${JSON.stringify(timp)}`);
  const tinst = new WebAssembly.Instance(tmod, {});
  const te = tinst.exports;
  if (typeof te.__wasm_call_ctors === "function") te.__wasm_call_ctors();
  const tm = (n) => {
    const p = te.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `terra blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = te.terra_web_state_bytes() >>> 0;
  assert.equal(stBytes, 800, `expected terra_web_state_bytes == 800, got ${stBytes}`);
  const st = tm(stBytes), inp = tm(32);
  te.terra_web_init(42, st.p);
  const tv3 = tm(16384 * 36), ti3 = tm(49152 * 4), td3 = tm(64 * 16), tu3 = tm(64 * 400);
  const tv2 = tm(8192 * 20), ti2 = tm(24576 * 4), td2 = tm(128 * 16), ttd = tm(32 * 16), ttp = tm(262144), thdr = tm(64);
  const tsd3 = tm(32 * 32), td3x = tm(64 * 32), tinstb = tm(64 * 80), td2x = tm(128 * 32);
  const trtd = tm(8 * 32), tpfx = tm(16 * 64), tenv = tm(144), tsky = tm(192), tehdr = tm(64);
  const apcm = tm(512 * 2 * 4);
  const runTerra = () => te.terra_web_frame(
    st.p, inp.p, 0.016, 640, 480,
    tv3.p, 16384, ti3.p, 49152, td3.p, 64, tu3.p, 64,
    tv2.p, 8192, ti2.p, 24576, td2.p, 128, ttd.p, 32, ttp.p, 262144, thdr.p,
    tsd3.p, 32, td3x.p, 64, tinstb.p, 64, td2x.p, 128, trtd.p, 8, tpfx.p, 16,
    tenv.p, tsky.p, tehdr.p,
  ) >>> 0;
  assert.equal(runTerra(), 1, "terra_web_frame failed");
  const checkPhysFinite = (label) => {
    const f = new Float32Array(te.memory.buffer, st.p, 200);
    for (let i = 120; i < 198; i++) assert.ok(Number.isFinite(f[i]), `${label}: non-finite phys[${i}]=${f[i]}`);
    for (let pi = 0; pi < 6; pi++) {
      const px = f[120 + pi * 3], py = f[120 + pi * 3 + 1], pz = f[120 + pi * 3 + 2];
      assert.ok(px >= -10.25 && px <= 10.25 && pz >= -10.25 && pz <= 10.25, `${label}: phys_pos[${pi}] XZ OOB (${px}, ${pz})`);
      assert.ok(py >= -6.0 && py <= 18.0, `${label}: phys_pos[${pi}].y OOB (${py})`);
      const qx = f[138 + pi * 4], qy = f[138 + pi * 4 + 1], qz = f[138 + pi * 4 + 2], qw = f[138 + pi * 4 + 3];
      const qlen = Math.hypot(qx, qy, qz, qw);
      assert.ok(Math.abs(qlen - 1.0) < 1e-2, `${label}: phys_rot[${pi}] norm=${qlen}`);
    }
    const d13 = Math.hypot(f[129] - f[123], f[130] - f[124], f[131] - f[125]);
    assert.ok(Math.abs(d13 - 1.35) < 0.15, `${label}: link_joint dist=${d13}`);
    return Float32Array.from(f.subarray(120, 198));
  };
  const physAfter1 = checkPhysFinite("after1");
  const hu = new Uint32Array(te.memory.buffer, thdr.p, 16);
  const ehu = new Uint32Array(te.memory.buffer, tehdr.p, 16);
  const tv3C = hu[0], ti3C = hu[1], ttexC = hu[7];
  const tsd3C = ehu[0], td3xC = ehu[1], tinstC = ehu[2], td2xC = ehu[3];
  assert.ok(tv3C > 1000 && ti3C > 3000, `unexpected terra v3/i3: ${tv3C}/${ti3C}`);
  assert.equal(ttexC, 2, `expected 2 uploaded textures (terrain_tex + dust_tex), got ${ttexC}`);
  assert.ok(tsd3C >= 6 && td3xC >= 13 && td2xC >= 1, `unexpected terra ext counts: ${Array.from(ehu).join(",")}`);
  assert.ok(tinstC >= 18 && tinstC <= 64, `expected 18 <= inst_count <= 64, got ${tinstC}`);
  const tsd3u = new Uint32Array(te.memory.buffer, tsd3.p, tsd3C * 8);
  const td3xu = new Uint32Array(te.memory.buffer, td3x.p, td3xC * 8);
  let shInst = 0, mnInst = 0;
  for (let i = 0; i < tsd3C; i++) {
    const fi = tsd3u[i * 8 + 4], ic = tsd3u[i * 8 + 5];
    if (ic > 0) { assert.ok(fi + ic <= tinstC, `sd3 inst OOB: ${fi}+${ic}>${tinstC}`); shInst++; }
  }
  for (let i = 0; i < td3xC; i++) {
    const fi = td3xu[i * 8 + 4], ic = td3xu[i * 8 + 5];
    if (ic > 0) { assert.ok(fi + ic <= tinstC, `d3x inst OOB: ${fi}+${ic}>${tinstC}`); mnInst++; }
  }
  assert.ok(shInst >= 4 && mnInst >= 4, `expected instanced shadow/main draws >= 4, got ${shInst}/${mnInst}`);
  assert.equal(ehu[6], 1, "expected has_skybox == 1");
  assert.equal(ehu[7], 1, "expected has_shadow == 1");
  assert.equal(ehu[8], 512, `expected shadow_map_size == 512, got ${ehu[8]}`);
  // Test KeyC (0 -> 1 -> 2 Overview peak v3/i3), KeyH (has_shadow 1 -> 0 -> 1), pause, KeyR reset, and phys_* integrity (B10/W03/T04).
  const writePressed = (mask) => { new Uint32Array(te.memory.buffer, inp.p, 8)[1] = mask; };
  const runTerraDt = (dt) => te.terra_web_frame(
    st.p, inp.p, dt, 640, 480,
    tv3.p, 16384, ti3.p, 49152, td3.p, 64, tu3.p, 64,
    tv2.p, 8192, ti2.p, 24576, td2.p, 128, ttd.p, 32, ttp.p, 262144, thdr.p,
    tsd3.p, 32, td3x.p, 64, tinstb.p, 64, td2x.p, 128, trtd.p, 8, tpfx.p, 16,
    tenv.p, tsky.p, tehdr.p,
  ) >>> 0;
  writePressed(64);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, thdr.p, 16)[14], 1, "expected cam_mode == 1 (Orbital)");
  writePressed(64);
  assert.equal(runTerra(), 1);
  const ovHdr = new Uint32Array(te.memory.buffer, thdr.p, 16);
  assert.equal(ovHdr[14], 2, "expected cam_mode == 2 (Overview)");
  assert.ok(ovHdr[0] >= tv3C && ovHdr[0] <= 16384 && ovHdr[1] >= ti3C && ovHdr[1] <= 49152, `unexpected Overview v3/i3: ${ovHdr[0]}/${ovHdr[1]}`);
  writePressed(128);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 0, "expected has_shadow == 0 after KeyH");
  writePressed(128);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 1, "expected has_shadow == 1 after second KeyH");
  writePressed(0);
  const physAfterSteps = checkPhysFinite("afterSteps");
  let physDisp = 0;
  for (let i = 0; i < 18; i++) physDisp += Math.abs(physAfterSteps[i] - physAfter1[i]);
  assert.ok(physDisp > 1e-3, `expected non-zero phys_pos displacement across steps, got ${physDisp}`);
  // Pause (dt == 0.0) must leave phys_* unchanged.
  assert.equal(runTerraDt(0.0), 1);
  const physAfterPause = checkPhysFinite("afterPause");
  for (let i = 0; i < physAfterSteps.length; i++) {
    assert.equal(physAfterPause[i], physAfterSteps[i], `pause mutated phys[${i}]: ${physAfterSteps[i]} -> ${physAfterPause[i]}`);
  }
  // KeyR resets phys_* back near initial spawn.
  writePressed(256);
  assert.equal(runTerra(), 1);
  assert.equal(new Uint32Array(te.memory.buffer, thdr.p, 16)[14], 0, "expected cam_mode == 0 after KeyR");
  assert.equal(new Uint32Array(te.memory.buffer, tehdr.p, 16)[7], 1, "expected has_shadow == 1 after KeyR");
  const physAfterReset = checkPhysFinite("afterReset");
  let resetDiff = 0;
  for (let i = 0; i < 18; i++) resetDiff += Math.abs(physAfterReset[i] - physAfterPause[i]);
  assert.ok(resetDiff > 1e-2, `expected KeyR to reset phys_pos, diff=${resetDiff}`);
  writePressed(0);
  // NaN/Inf/zero-quat poisoning must recover cleanly without corrupting state (T04).
  {
    const pf = new Float32Array(te.memory.buffer, st.p, 200);
    const savedPhys = Float32Array.from(pf.subarray(120, 198));
    pf[120] = Number.NaN; pf[121] = Number.POSITIVE_INFINITY; pf[122] = Number.NEGATIVE_INFINITY;
    pf[138] = 0; pf[139] = 0; pf[140] = 0; pf[141] = 0;
    pf[162] = Number.NaN; pf[180] = Number.POSITIVE_INFINITY;
    assert.equal(runTerraDt(0.0), 1);
    const recovered = checkPhysFinite("recoveredPoison");
    assert.ok(Math.abs(recovered[18 + 3] - 1.0) < 1e-3, `expected zero quat to recover to identity w=1, got ${recovered[21]}`);
    assert.equal(recovered[42], 0, "expected NaN phys_vel[0] to recover to 0");
    assert.equal(recovered[60], 0, "expected Inf phys_ang[0] to recover to 0");
    new Float32Array(te.memory.buffer, st.p, 200).set(savedPhys, 120);
  }
  // Test audio continuity across 1.0s boundary and mid-stream shadows_enabled toggle (W01/B10).
  let apeak = 0, amaxJump = 0, aprevL = 0, aprevR = 0, ahasPrev = false;
  for (let bi = 0; bi < 102; bi++) {
    if (bi === 94) new Uint32Array(te.memory.buffer, st.p, 20)[14] = 0;
    const mixed = te.terra_web_mix_audio(st.p, 48000, apcm.p, 512 * 2) >>> 0;
    assert.equal(mixed, 512, `expected 512 terra audio frames, got ${mixed}`);
    const af = new Float32Array(te.memory.buffer, apcm.p, 512 * 2);
    for (let i = 0; i < 512; i++) {
      const l = af[i * 2], r = af[i * 2 + 1];
      assert.ok(Number.isFinite(l) && Number.isFinite(r), `non-finite terra audio at ${bi}:${i}`);
      apeak = Math.max(apeak, Math.abs(l), Math.abs(r));
      if (ahasPrev) amaxJump = Math.max(amaxJump, Math.abs(l - aprevL), Math.abs(r - aprevR));
      aprevL = l; aprevR = r; ahasPrev = true;
    }
  }
  assert.ok(apeak > 0.05, `terra audio peak too low: ${apeak}`);
  assert.ok(amaxJump < 0.02, `terra audio discontinuity detected: maxJump=${amaxJump}`);
  // NaN audio phases must recover cleanly into [0, TAU).
  const sf = new Float32Array(te.memory.buffer, st.p, 20);
  sf[15] = Number.NaN; sf[16] = Number.POSITIVE_INFINITY; sf[17] = -999;
  assert.equal(te.terra_web_mix_audio(st.p, 1, apcm.p, 256 * 2) >>> 0, 256);
  const sfAfter = new Float32Array(te.memory.buffer, st.p, 20);
  for (let pi = 15; pi <= 17; pi++) {
    assert.ok(Number.isFinite(sfAfter[pi]) && sfAfter[pi] >= 0 && sfAfter[pi] < 6.29, `bad recovered audio phase[${pi}]=${sfAfter[pi]}`);
  }
  assert.equal(runTerra(), 1, "terra_web_frame warmup iter failed");
  const memBytesAfter1 = te.memory.buffer.byteLength;
  for (let fi = 0; fi < 30; fi++) {
    assert.equal(runTerra(), 1, `terra_web_frame stability iter ${fi} failed`);
    const fh = new Uint32Array(te.memory.buffer, thdr.p, 16);
    assert.equal(fh[7], 2, `terra iter ${fi}: expected 2 uploaded textures, got ${fh[7]}`);
  }
  assert.equal(te.memory.buffer.byteLength, memBytesAfter1, `terra Wasm memory grew across 30 frames`);
  let terraV2Tag = "";
  if (typeof te.terra_web_frame_v2 === "function") {
    const v2v3 = tm(65536 * 36), v2i3 = tm(196608 * 4), v2d3 = tm(512 * 16), v2u3 = tm(512 * 400);
    const v2v2 = tm(8192 * 20), v2i2 = tm(24576 * 4), v2d2 = tm(128 * 16), v2td = tm(64 * 16), v2tp = tm(4194304);
    const v2sd3 = tm(256 * 32), v2d3x = tm(512 * 32), v2inst = tm(512 * 80), v2d2x = tm(128 * 32), v2rt = tm(16 * 32), v2pfx = tm(24 * 64);
    const v2ext3d = tm(960);
    const runTerraV2 = (extraFlags) => te.terra_web_frame_v2(
      st.p, inp.p, 0.016, 640, 480, 0.0, 0.0, 1.0, extraFlags,
      v2v3.p, 65536, v2i3.p, 196608, v2d3.p, 512, v2u3.p, 512,
      v2v2.p, 8192, v2i2.p, 24576, v2d2.p, 128, v2td.p, 64, v2tp.p, 4194304, thdr.p,
      v2sd3.p, 256, v2d3x.p, 512, v2inst.p, 512, v2d2x.p, 128, v2rt.p, 16, v2pfx.p, 24,
      tenv.p, tsky.p, tehdr.p, v2ext3d.p,
    ) >>> 0;
    assert.equal(runTerraV2(0), 1, "terra_web_frame_v2 base failed");
    const v2eh = new Uint32Array(te.memory.buffer, tehdr.p, 16);
    const v2RtC = v2eh[4], v2PfxC = v2eh[5];
    assert.ok((v2eh[6] & 1) === 1, `expected terra v2 skybox enabled, got ${v2eh[6]}`);
    assert.ok(v2RtC >= 6 && v2PfxC >= 6, `expected terra v2 HDR RT + PostFX, got rts=${v2RtC} pfxs=${v2PfxC}`);
    const t2extF = new Float32Array(te.memory.buffer, v2ext3d.p, 4);
    assert.ok(t2extF[0] > 0.5, `expected terra v2 GGX PBR active (pbr_ext[0]=${t2extF[0]})`);
    assert.equal(runTerraV2(1), 1, "terra_web_frame_v2 inspector failed");
    assert.equal(runTerraV2(2), 1, "terra_web_frame_v2 shockwave failed");
    new Uint32Array(te.memory.buffer, inp.p, 8)[0] = 0x80000000 >>> 0;
    assert.equal(runTerraV2(0), 1, "terra_web_frame_v2 warm failed");
    const v2WarmHdr = new Uint32Array(te.memory.buffer, thdr.p, 16);
    assert.equal(v2WarmHdr[8], 0, `expected 0 warmTexBytes on terra_bot_web v2 warm frame, got ${v2WarmHdr[8]}`);
    if (typeof te.terra_web_session_create === "function") {
      const th = BigInt(te.terra_web_session_create(42, 640, 480));
      assert.ok(th !== 0n, "terra_web_session_create failed");
      const runTerraSess = (flags) => te.terra_web_session_frame_v2(
        th, st.p, inp.p, 0.016, 640, 480, 0.0, 0.0, 1.0, flags,
        v2v3.p, 65536, v2i3.p, 196608, v2d3.p, 512, v2u3.p, 512,
        v2v2.p, 8192, v2i2.p, 24576, v2d2.p, 128, v2td.p, 64, v2tp.p, 4194304, thdr.p,
        v2sd3.p, 256, v2d3x.p, 512, v2inst.p, 512, v2d2x.p, 128, v2rt.p, 16, v2pfx.p, 24,
        tenv.p, tsky.p, tehdr.p, v2ext3d.p,
      ) >>> 0;
      new Uint32Array(te.memory.buffer, inp.p, 8)[0] = 0;
      assert.equal(runTerraSess(0), 1, "terra session cold frame failed");
      assert.ok(new Uint32Array(te.memory.buffer, thdr.p, 16)[8] > 0, "expected terra session cold tex upload");
      new Uint32Array(te.memory.buffer, inp.p, 8)[0] = 0x80000000 >>> 0;
      assert.equal(runTerraSess(0), 1, "terra session warm frame failed");
      assert.equal(new Uint32Array(te.memory.buffer, thdr.p, 16)[8], 0, "expected 0 texBytes on terra session warm frame");
      const tMemBefore = te.memory.buffer.byteLength;
      for (let i = 0; i < 30; i++) assert.equal(runTerraSess(0), 1);
      assert.equal(te.memory.buffer.byteLength, tMemBefore, "terra session Wasm memory grew across 30 frames");
      new Uint32Array(te.memory.buffer, inp.p, 8)[0] = 0;
      assert.equal(runTerraSess(0), 1, "terra session context-loss frame failed");
      assert.ok(new Uint32Array(te.memory.buffer, thdr.p, 16)[8] > 0, "expected terra session tex re-upload after context loss");
      te.terra_web_session_destroy(th);
    }
    terraV2Tag = `, v2=${v2RtC}rt/${v2PfxC}pfx, warmTexBytes=0`;
    for (const b of [v2v3, v2i3, v2d3, v2u3, v2v2, v2i2, v2d2, v2td, v2tp, v2sd3, v2d3x, v2inst, v2d2x, v2rt, v2pfx, v2ext3d]) te.blood_free(b.p, b.n);
  }
  for (const b of [st, inp, tv3, ti3, td3, tu3, tv2, ti2, td2, ttd, ttp, thdr, tsd3, td3x, tinstb, td2x, trtd, tpfx, tenv, tsky, tehdr, apcm]) te.blood_free(b.p, b.n);
  console.log(`ok: ${terraPath} (${tb.length} bytes, 0 imports, st=${stBytes}B, gpu=${tv3C}v3/${ti3C}i3/${tsd3C}sd3/${td3xC}d3x/${td2xC}d2x/${ttexC}tex, audio_peak=${apeak.toFixed(3)}, max_jump=${amaxJump.toFixed(4)}${terraV2Tag}, stable30=ok)`);
}

// M61 host helper checks: 82-key DOM mapping, CSS cursor shapes, and backingScale clamp.
{
  const h = createWebHostHelpers();
  assert.equal(h.domCodeToKeyIndex("Home"), 66);
  assert.equal(h.domCodeToKeyIndex("End"), 67);
  assert.equal(h.domCodeToKeyIndex("PageUp"), 68);
  assert.equal(h.domCodeToKeyIndex("Backquote"), 81);
  assert.equal(h.domCodeToKeyIndex("UnknownKey"), -1);
  const el = { style: { cursor: "" } };
  assert.equal(h.setMouseCursor(el, 1), true);
  assert.equal(el.style.cursor, "pointer");
  assert.equal(h.setMouseCursor(el, 7), true);
  assert.equal(el.style.cursor, "nwse-resize");
  assert.equal(h.setMouseCursor(el, 10), true);
  assert.equal(el.style.cursor, "not-allowed");
  const sc = h.backingScale();
  assert.ok(Number.isFinite(sc) && sc >= 0.25 && sc <= 8);
  assert.equal(typeof createAudioStreamer, "function");
  assert.equal(typeof h.openFilePicker, "function");
}

if (arenaPath) {
  const ab = fs.readFileSync(arenaPath);
  const amod = new WebAssembly.Module(ab);
  const aimp = WebAssembly.Module.imports(amod);
  assert.equal(aimp.length, 0, `expected 0 Wasm imports in collision_arena_web, got ${JSON.stringify(aimp)}`);
  const ainst = new WebAssembly.Instance(amod, {});
  const ae = ainst.exports;
  if (typeof ae.__wasm_call_ctors === "function") ae.__wasm_call_ctors();
  const am = (n) => {
    const p = ae.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `arena blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = ae.arena_web_state_bytes() >>> 0;
  const st = am(stBytes), inp = am(32);
  ae.arena_web_init(42, st.p);
  const av3 = am(65536 * 36), ai3 = am(196608 * 4), ad3 = am(512 * 16), au3 = am(512 * 400);
  const av2 = am(8192 * 20), ai2 = am(24576 * 4), ad2 = am(128 * 16), atd = am(64 * 16), atp = am(4194304), ahdr = am(64);
  const asd3 = am(256 * 32), ad3x = am(512 * 32), ainstb = am(512 * 80), ad2x = am(128 * 32);
  const artd = am(16 * 32), apfx = am(24 * 64), aenv = am(144), asky = am(192), aehdr = am(64), aext3d = am(960);
  const runArena = () => ae.arena_web_frame(
    st.p, inp.p, 0.016, 320, 240, 0.48, 0.20, 0.0,
    av3.p, 65536, ai3.p, 196608, ad3.p, 512, au3.p, 512,
    av2.p, 8192, ai2.p, 24576, ad2.p, 128, atd.p, 64, atp.p, 4194304, ahdr.p,
    asd3.p, 256, ad3x.p, 512, ainstb.p, 512, ad2x.p, 128, artd.p, 16, apfx.p, 24,
    aenv.p, asky.p, aehdr.p, aext3d.p,
  ) >>> 0;
  // Warm up past initial CCD bullet impact cascade (frames ~8-11) before asserting zero Wasm heap growth over 30 frames.
  for (let i = 0; i < 12; i++) {
    assert.equal(runArena(), 1, `arena_web_frame warmup iter ${i} failed`);
  }
  const memBefore = ae.memory.buffer.byteLength;
  for (let i = 0; i < 30; i++) {
    assert.equal(runArena(), 1, `arena_web_frame iter ${i} failed`);
  }
  const memAfter = ae.memory.buffer.byteLength;
  assert.equal(memAfter, memBefore, `arena Wasm memory grew across 30 frames: ${memBefore} -> ${memAfter}`);
  const stU = new Uint32Array(ae.memory.buffer, st.p, 16);
  const sleepAfter30 = stU[6];
  assert.ok(sleepAfter30 >= 2 && sleepAfter30 < 21, `expected CCD bullet to wake center blocks while flanking piers sleep (sleep=${sleepAfter30})`);
  const aextF = new Float32Array(ae.memory.buffer, aext3d.p, 4);
  assert.ok(aextF[0] > 0.5, `expected arena GGX PBR active (pbr_ext[0]=${aextF[0]})`);
  const aeh = new Uint32Array(ae.memory.buffer, aehdr.p, 16);
  assert.ok(aeh[1] > 10 && aeh[4] >= 5 && aeh[5] >= 5 && (aeh[6] & 1) === 1, `unexpected arena hdr: ${Array.from(aeh).slice(0, 8)}`);
  // Cached-texture steady-state frame (key_mask bit 31 = 0x80000000): zero pixel uploads, bit-30 reuse descriptors.
  new Uint32Array(ae.memory.buffer, inp.p, 8)[0] = 0x80000000 >>> 0;
  new Uint32Array(ae.memory.buffer, inp.p, 8)[1] = 0;
  assert.equal(runArena(), 1, "arena cached-texture frame failed");
  const chdr = new Uint32Array(ae.memory.buffer, ahdr.p, 16);
  assert.equal(chdr[8], 0, `expected 0 texBytes on cached arena frame, got ${chdr[8]}`);
  assert.ok(chdr[7] >= 11, `expected cached arena tex descriptors >= 11 (10 PBR + env), got ${chdr[7]}`);
  const ceh = new Uint32Array(ae.memory.buffer, aehdr.p, 16);
  assert.ok(ceh[13] > 0, `expected non-zero env_slot (eh[13]) on cached arena frame, got ${ceh[13]}`);
  for (let ti = 0; ti < chdr[7]; ti++) {
    const tdU = new Uint32Array(ae.memory.buffer, atd.p + ti * 16, 4);
    assert.equal((tdU[0] >>> 30) & 1, 1, `expected bit-30 reuse flag on arena tex ${ti}`);
    assert.equal(tdU[1], 0, `expected width=0 on cached arena tex ${ti}`);
    assert.equal(tdU[2], 0, `expected height=0 on cached arena tex ${ti}`);
  }
  new Uint32Array(ae.memory.buffer, inp.p, 8)[0] = 0;
  for (const bit of [2, 4, 8]) {
    new Uint32Array(ae.memory.buffer, inp.p, 8)[1] = bit | 32;
    assert.equal(runArena(), 1, `arena scenario bit ${bit} failed`);
  }
  const apcm = am(256 * 2 * 4);
  assert.equal(ae.arena_web_mix_audio(st.p, 48000, apcm.p, 256 * 2) >>> 0, 256);
  const af = new Float32Array(ae.memory.buffer, apcm.p, 256 * 2);
  let apeak = 0;
  for (let i = 0; i < af.length; i++) {
    assert.ok(Number.isFinite(af[i]), `non-finite arena audio at ${i}`);
    apeak = Math.max(apeak, Math.abs(af[i]));
  }
  assert.ok(apeak > 0.01, `arena audio peak too low: ${apeak}`);
  for (const b of [st, inp, av3, ai3, ad3, au3, av2, ai2, ad2, atd, atp, ahdr, asd3, ad3x, ainstb, ad2x, artd, apfx, aenv, asky, aehdr, aext3d, apcm]) ae.blood_free(b.p, b.n);
  console.log(`ok: ${arenaPath} (${ab.length} bytes, 0 imports, st=${stBytes}B, sleepAfter30=${sleepAfter30}/21, audio_peak=${apeak.toFixed(3)}, stable30=ok)`);
}

if (lanternPath) {
  const lb = fs.readFileSync(lanternPath);
  const lmod = new WebAssembly.Module(lb);
  const limp = WebAssembly.Module.imports(lmod);
  assert.equal(limp.length, 0, `expected 0 Wasm imports in lantern_hollow_web, got ${JSON.stringify(limp)}`);
  const linst = new WebAssembly.Instance(lmod, {});
  const le = linst.exports;
  if (typeof le.__wasm_call_ctors === "function") le.__wasm_call_ctors();
  const lm = (n) => {
    const p = le.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `lantern blood_alloc(${n}) failed`);
    return { p, n };
  };
  const stBytes = le.lantern_web_state_bytes() >>> 0;
  assert.ok(stBytes > 0, "expected lantern_web_state_bytes > 0");
  const st = lm(stBytes), inp = lm(32);
  le.lantern_web_init(42, st.p);
  const lv3 = lm(65536 * 36), li3 = lm(196608 * 4), ld3 = lm(512 * 16), lu3 = lm(512 * 400);
  const lv2 = lm(8192 * 20), li2 = lm(24576 * 4), ld2 = lm(128 * 16), ltd = lm(64 * 16), ltp = lm(4194304), lhdr = lm(64);
  const lsd3 = lm(256 * 32), ld3x = lm(512 * 32), linstb = lm(512 * 80), ld2x = lm(128 * 32);
  const lrtd = lm(16 * 32), lpfx = lm(24 * 64), lenv = lm(144), lsky = lm(192), lehdr = lm(64);
  const lc2desc = lm(16 * 32), lc2draw = lm(32 * 368), lc2src = lm(131072);
  const runLantern = () => le.lantern_web_frame(
    st.p, inp.p, 1 / 60, 800, 600,
    lv3.p, 65536, li3.p, 196608, ld3.p, 512, lu3.p, 512,
    lv2.p, 8192, li2.p, 24576, ld2.p, 128, ltd.p, 64, ltp.p, 4194304, lhdr.p,
    lsd3.p, 256, ld3x.p, 512, linstb.p, 512, ld2x.p, 128, lrtd.p, 16, lpfx.p, 24,
    lenv.p, lsky.p, lehdr.p,
    lc2desc.p, 16, lc2draw.p, 32, lc2src.p, 131072,
  ) >>> 0;

  // Cold frame: builds and uploads procedural SDF font atlas + exports c2d/rt/pfx.
  new Uint32Array(le.memory.buffer, inp.p, 8).fill(0);
  assert.equal(runLantern(), 1, "lantern cold frame failed");
  const hdrCold = new Uint32Array(le.memory.buffer, lhdr.p, 16);
  const ehCold = new Uint32Array(le.memory.buffer, lehdr.p, 16);
  const c2dDescCold = ehCold[14] & 0xFFFF;
  const c2dDrawCold = ehCold[14] >>> 16;
  const c2dSrcCold = ehCold[15];
  const rtdCold = ehCold[4];
  const pfxCold = ehCold[5];
  assert.ok(ehCold[3] > 0, `expected d2_ex > 0 on lantern cold frame, got ${ehCold[3]}`);
  assert.ok(ehCold[4] >= 3, `expected rtd >= 3 on lantern cold frame, got ${ehCold[4]}`);
  assert.ok(ehCold[5] >= 3, `expected pfx >= 3 on lantern cold frame, got ${ehCold[5]}`);
  assert.ok(c2dDescCold >= 3 && c2dDrawCold >= 5 && c2dSrcCold > 100, `expected c2d >= 3/5 (sprites+water+pulse+HUD) on lantern cold frame, got ${c2dDescCold}/${c2dDrawCold}/${c2dSrcCold}`);
  assert.ok(hdrCold[8] >= 256 * 96 * 4, `expected SDF atlas upload on lantern cold frame, got texBytes=${hdrCold[8]}`);

  // Warm frame (key_mask bit 31): zero texture pixel uploads, bit-30 reuse flag on SDF atlas.
  const inpU = new Uint32Array(le.memory.buffer, inp.p, 8);
  inpU[0] = 0x80000000 >>> 0;
  inpU[1] = 0;
  assert.equal(runLantern(), 1, "lantern warm frame failed");
  const hdrWarm = new Uint32Array(le.memory.buffer, lhdr.p, 16);
  assert.equal(hdrWarm[8], 0, `expected 0 texBytes on warm lantern frame, got ${hdrWarm[8]}`);
  assert.ok(hdrWarm[7] >= 1, `expected cached SDF tex descriptor on warm lantern frame, got ${hdrWarm[7]}`);
  const td0 = new Uint32Array(le.memory.buffer, ltd.p, 4);
  assert.equal((td0[0] >>> 30) & 1, 1, "expected bit-30 reuse flag on warm lantern SDF atlas");
  const ehWarm = new Uint32Array(le.memory.buffer, lehdr.p, 16);
  const c2dDescWarm = ehWarm[14] & 0xFFFF;
  assert.ok(c2dDescWarm >= 3, `expected >= 3 c2d descs on warm lantern frame, got ${c2dDescWarm}`);
  const c2dDU = new Uint32Array(le.memory.buffer, lc2desc.p, c2dDescWarm * 8);
  let warmSrcTotal = 0;
  for (let di = 0; di < c2dDescWarm; di++) {
    warmSrcTotal += c2dDU[di * 8 + 3] + c2dDU[di * 8 + 5];
  }
  assert.equal(warmSrcTotal, 0, `expected 0 warm WGSL/GLSL bytes on lantern_hollow_web, got ${warmSrcTotal}`);

  // Interactive input: move right + trigger pulse + swing and confirm player position moves.
  const pxBefore = new Float32Array(le.memory.buffer, st.p, 2)[0];
  inpU[0] = (0x80000000 | 2) >>> 0;
  inpU[1] = 16 | 32;
  assert.equal(runLantern(), 1, "lantern input pulse/swing frame failed");
  for (let i = 0; i < 6; i++) {
    inpU[0] = (0x80000000 | 2) >>> 0;
    inpU[1] = 0;
    assert.equal(runLantern(), 1, `lantern move iter ${i} failed`);
  }
  const pxAfter = new Float32Array(le.memory.buffer, st.p, 2)[0];
  assert.ok(pxAfter > pxBefore + 0.1, `expected player x to advance right (${pxBefore} -> ${pxAfter})`);

  // Phase-continuous stereo audio check.
  const lpcm = lm(1024 * 2 * 4);
  assert.equal(le.lantern_web_mix_audio(st.p, 48000, lpcm.p, 1024 * 2) >>> 0, 1024);
  const lf = new Float32Array(le.memory.buffer, lpcm.p, 1024 * 2);
  let lpeak = 0, lmaxDelta = 0;
  for (let i = 0; i < lf.length; i++) {
    assert.ok(Number.isFinite(lf[i]), `non-finite lantern audio at ${i}`);
    lpeak = Math.max(lpeak, Math.abs(lf[i]));
    if (i >= 2) lmaxDelta = Math.max(lmaxDelta, Math.abs(lf[i] - lf[i - 2]));
  }
  assert.ok(lpeak > 0.01, `lantern audio peak too low: ${lpeak}`);
  assert.ok(lmaxDelta < 0.12, `lantern audio discontinuity too large: ${lmaxDelta}`);
  if (typeof le.lantern_web_session_create === "function") {
    const lh = BigInt(le.lantern_web_session_create(42, 800, 600));
    assert.ok(lh !== 0n, "lantern_web_session_create failed");
    const runLanternSess = () => le.lantern_web_session_frame(
      lh, st.p, inp.p, 1 / 60, 800, 600,
      lv3.p, 65536, li3.p, 196608, ld3.p, 512, lu3.p, 512,
      lv2.p, 8192, li2.p, 24576, ld2.p, 128, ltd.p, 64, ltp.p, 4194304, lhdr.p,
      lsd3.p, 256, ld3x.p, 512, linstb.p, 512, ld2x.p, 128, lrtd.p, 16, lpfx.p, 24,
      lenv.p, lsky.p, lehdr.p,
      lc2desc.p, 16, lc2draw.p, 32, lc2src.p, 131072,
    ) >>> 0;
    const sumLanternSrc = () => {
      const n = new Uint32Array(le.memory.buffer, lehdr.p, 16)[14] & 0xFFFF;
      const du = new Uint32Array(le.memory.buffer, lc2desc.p, n * 8);
      let tot = 0;
      for (let di = 0; di < n; di++) tot += du[di * 8 + 3] + du[di * 8 + 5];
      return tot;
    };
    new Uint32Array(le.memory.buffer, inp.p, 8).fill(0);
    assert.equal(runLanternSess(), 1, "lantern session cold frame failed");
    assert.ok(new Uint32Array(le.memory.buffer, lhdr.p, 16)[8] >= 256 * 96 * 4, "expected lantern session cold SDF upload");
    assert.ok(sumLanternSrc() > 100, "expected lantern session cold c2d src");
    new Uint32Array(le.memory.buffer, inp.p, 8)[0] = 0x80000000 >>> 0;
    assert.equal(runLanternSess(), 1, "lantern session warm frame failed");
    assert.equal(new Uint32Array(le.memory.buffer, lhdr.p, 16)[8], 0, "expected 0 texBytes on lantern session warm frame");
    assert.equal(sumLanternSrc(), 0, "expected 0 c2d shader src bytes on lantern session warm frame");
    const lMemBefore = le.memory.buffer.byteLength;
    for (let i = 0; i < 30; i++) assert.equal(runLanternSess(), 1);
    assert.equal(le.memory.buffer.byteLength, lMemBefore, "lantern session Wasm memory grew across 30 frames");
    new Uint32Array(le.memory.buffer, inp.p, 8)[0] = 0;
    assert.equal(runLanternSess(), 1, "lantern session context-loss frame failed");
    assert.ok(new Uint32Array(le.memory.buffer, lhdr.p, 16)[8] >= 256 * 96 * 4, "expected lantern session SDF re-upload after context loss");
    assert.ok(sumLanternSrc() > 100, "expected lantern session c2d src re-export after context loss");
    le.lantern_web_session_destroy(lh);
  }
  for (const b of [st, inp, lv3, li3, ld3, lu3, lv2, li2, ld2, ltd, ltp, lhdr, lsd3, ld3x, linstb, ld2x, lrtd, lpfx, lenv, lsky, lehdr, lc2desc, lc2draw, lc2src, lpcm]) le.blood_free(b.p, b.n);
  console.log(`ok: ${lanternPath} (${lb.length} bytes, 0 imports, st=${stBytes}B, c2d=${c2dDescCold}/${c2dDrawCold}, rtd=${rtdCold}, pfx=${pfxCold}, warmTexBytes=0, warmC2dSrcBytes=0, audio_peak=${lpeak.toFixed(3)}, maxDelta=${lmaxDelta.toFixed(4)})`);
}

// M72 host helper, touch, 4-gamepad, keyboard/modifier, and rumble checks.
{
  assert.equal(WEB_INPUT_PACKET_EX_BYTES, 308);
  const h = createWebHostHelpers();
  const prevLoc = Object.getOwnPropertyDescriptor(globalThis, "location");
  const prevHist = Object.getOwnPropertyDescriptor(globalThis, "history");
  const prevNav = Object.getOwnPropertyDescriptor(globalThis, "navigator");
  const prevWin = Object.getOwnPropertyDescriptor(globalThis, "window");
  const replaced = [];
  const rumbleCalls = [];
  const makeTarget = () => {
    const map = new Map();
    return {
      addEventListener(t, fn) { if (!map.has(t)) map.set(t, []); map.get(t).push(fn); },
      removeEventListener(t, fn) {
        const arr = map.get(t);
        if (arr) map.set(t, arr.filter((f) => f !== fn));
      },
      dispatch(t, ev) { for (const fn of (map.get(t) || [])) fn(ev); },
      getBoundingClientRect() { return { left: 10, top: 20, width: 320, height: 240 }; },
    };
  };
  try {
    const mockLoc = { href: "https://example.com/fletch/?a=search&c=1#stage=2&a=hash", origin: "https://example.com", search: "?a=search&c=1", hash: "#stage=2&a=hash" };
    Object.defineProperty(globalThis, "location", { value: mockLoc, configurable: true, writable: true });
    Object.defineProperty(globalThis, "history", { value: { replaceState(_s, _t, u) { replaced.push(u); } }, configurable: true, writable: true });
    const params = h.urlParams();
    assert.equal(params.get("stage"), "2");
    assert.equal(params.get("a"), "search", "search must override hash");
    assert.equal(params.get("c"), "1");
    assert.equal(h.urlHash(), "#stage=2&a=hash");
    assert.equal(h.setUrlHash("level=4"), true);
    assert.equal(mockLoc.hash, "#level=4");
    assert.equal(h.replaceUrl("/fletch/?ok=1"), true);
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("/bad\nurl"), false);
    assert.deepEqual(replaced, ["/fletch/?ok=1"]);
    // A4-09: duplicate keys preserved and hash routes ignored.
    mockLoc.search = "?tag=a&tag=b";
    mockLoc.hash = "#/route/k=v";
    const dupSearch = h.urlParams();
    assert.deepEqual(dupSearch.getAll("tag"), ["a", "b"]);
    assert.equal(dupSearch.has("/route/k"), false);
    mockLoc.search = "";
    mockLoc.hash = "#tag=h1&tag=h2";
    assert.deepEqual(h.urlParams().getAll("tag"), ["h1", "h2"]);
    // A4-01: null/missing origin must still reject cross-origin, protocol-relative, and javascript: URLs.
    mockLoc.href = "file:///app/index.html";
    mockLoc.origin = "null";
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("//evil.example/x"), false);
    assert.equal(h.replaceUrl("/\\evil.example/x"), false);
    assert.equal(h.replaceUrl("\\/evil.example/x"), false);
    assert.equal(h.replaceUrl("\\\\evil.example/x"), false);
    assert.equal(h.replaceUrl("javascript:alert(1)"), false);
    assert.equal(h.replaceUrl("relative/page.html"), true);
    mockLoc.href = "https://example.com/";
    delete mockLoc.origin;
    assert.equal(h.replaceUrl("https://evil.example/x"), false);
    assert.equal(h.replaceUrl("javascript:alert(1)"), false);

    const pads = [
      { connected: true, buttons: [{ pressed: true }], axes: [0.5, -0.25], vibrationActuator: { playEffect(kind, opts) { rumbleCalls.push({ kind, opts }); return Promise.resolve(); }, reset() { rumbleCalls.push({ reset: true }); return Promise.resolve(); } } },
      { connected: true, buttons: [{ pressed: false }, { pressed: true }], axes: [-0.5, 0.75] },
      { connected: false, buttons: [], axes: [], vibrationActuator: { playEffect(kind, opts) { rumbleCalls.push({ kind, opts }); return Promise.resolve(); }, reset() { rumbleCalls.push({ reset: true }); return Promise.resolve(); } } },
      { connected: true, buttons: [{ pressed: false }, { pressed: false }, { pressed: true }], axes: [0.0, 0.0, 0.9], vibrationActuator: { playEffect() { return Promise.resolve(); } } },
    ];
    Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => pads }, configurable: true, writable: true });
    assert.equal(h.playGamepadRumble(0, 1.5, -0.2, 0.4), true);
    assert.equal(h.playGamepadRumble(0, 0, 0, 0), true);
    assert.equal(h.playGamepadRumble(0, 0.5, 0.5, 0.0004), true);
    assert.equal(h.playGamepadRumble(1, 0.5, 0.5, 0.2), false);
    assert.equal(h.playGamepadRumble(2, 0.5, 0.5, 0.2), false, "disconnected pad must reject");
    assert.equal(h.playGamepadRumble(3, 0, 0, 0), false, "stop without reset() must return false");
    assert.equal(h.playGamepadRumble(NaN, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(Infinity, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(0.9, 1, 1, 0.5), false);
    assert.equal(h.playGamepadRumble(4, 0.5, 0.5, 0.2), false);
    assert.equal(rumbleCalls.length, 3);
    assert.equal(rumbleCalls[0].kind, "dual-rumble");
    assert.equal(rumbleCalls[0].opts.strongMagnitude, 1);
    assert.equal(rumbleCalls[0].opts.weakMagnitude, 0);
    assert.equal(rumbleCalls[0].opts.duration, 400);
    assert.equal(rumbleCalls[1].reset, true);
    assert.equal(rumbleCalls[2].opts.duration, 1, "sub-ms positive duration clamps to 1ms");

    const mockWin = makeTarget();
    const mockCanvas = makeTarget();
    Object.defineProperty(globalThis, "window", { value: mockWin, configurable: true, writable: true });
    const listener = attachWebInputListeners(mockCanvas);
    mockWin.dispatch("keydown", { code: "Home", shiftKey: true, ctrlKey: false, altKey: true, metaKey: false, repeat: false });
    mockWin.dispatch("keydown", { code: "Home", shiftKey: true, ctrlKey: false, altKey: true, metaKey: false, repeat: true });
    mockCanvas.dispatch("mousedown", { buttons: 0b00110, button: 1 });
    const touches = [];
    for (let i = 0; i < 10; i++) touches.push({ identifier: 100 + i, clientX: 10 + i * 5, clientY: 20 + i * 3 });
    mockCanvas.dispatch("touchstart", { cancelable: true, preventDefault() {}, changedTouches: touches });
    mockCanvas.dispatch("touchmove", { cancelable: true, preventDefault() {}, changedTouches: [{ identifier: 100, clientX: 50, clientY: 60 }] });
    const mem = new WebAssembly.Memory({ initial: 1 });
    listener.writePacketEx(mem, 0, 1, 2.0);
    const u32 = new Uint32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    const i32 = new Int32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    const f32 = new Float32Array(mem.buffer, 0, WEB_INPUT_PACKET_EX_BYTES >>> 2);
    assert.equal((u32[2] >>> 2) & 1, 1, "keys_down Home");
    assert.equal((u32[5] >>> 2) & 1, 1, "keys_pressed Home");
    assert.equal((u32[8] >>> 2) & 1, 1, "keys_repeat Home");
    assert.equal(u32[9], 0b00111, "mouse buttons preserved with touch bit 0");
    assert.equal(u32[14], 1 | 4, "modifiers Shift|Alt");
    assert.equal(f32[15], 2.0, "backingScale");
    assert.equal(u32[16], 1 | 8, "flags resized|gp0");
    assert.equal(u32[17], 0b1011, "gp_connected_mask pads 0,1,3");
    assert.equal(u32[18], 1, "pad0 btn0");
    assert.equal(u32[19], 2, "pad1 btn1");
    assert.equal(u32[21], 4, "pad3 btn2");
    assert.equal(f32[22], 0.5, "pad0 axis0");
    assert.equal(f32[28], -0.5, "pad1 axis0");
    assert.ok(Math.abs(f32[42] - 0.9) < 1e-6, "pad3 axis2");
    assert.equal(u32[46], 10, "touch_count");
    assert.equal(i32[47], 100, "touch0 id");
    assert.equal(f32[57], 40, "touch0 moved x");
    assert.equal(f32[58], 40, "touch0 moved y");
    assert.equal(i32[56], 109, "touch9 id");
    mockCanvas.dispatch("touchend", { changedTouches: [{ identifier: 109, clientX: 0, clientY: 0 }] });
    mockWin.dispatch("keydown", { code: "End", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false, repeat: true });
    mockWin.dispatch("keyup", { code: "End", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false });
    mockWin.dispatch("keyup", { code: "Home", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false });
    listener.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[2], 0, "keys_down cleared");
    assert.equal(u32[5], 8, "keys_pressed has End (same-frame press)");
    assert.equal((u32[8] >>> 3) & 1, 1, "A4-10 same-frame repeat preserved across keyup");
    assert.equal(u32[9], 0b00111, "A4-04 mouse buttons intact after touchend");
    assert.equal(u32[46], 9, "touch_count decremented");
    listener.dispose();

    // R5-01, R5-02, and touchEmulatesMouse=false regression checks.
    const stdButtons = Array.from({ length: 18 }, (_, i) => ({
      pressed: i === 6 || i === 7 || i === 8 || i === 9 || i === 12 || i === 15 || i === 16 || i === 17,
      value: i === 6 ? 0.75 : (i === 7 ? 1.0 : 0.0),
    }));
    const rawButtons = Array.from({ length: 10 }, (_, i) => ({ pressed: i === 6 || i === 7, value: 0.0 }));
    const r5Pads = [
      { connected: true, mapping: "standard", buttons: stdButtons, axes: [0.25, -0.5, 0.0, 0.0] },
      { connected: true, mapping: "", buttons: rawButtons, axes: [0.0, 0.0, 0.0, 0.0, 0.4, -0.8] },
      null,
      null,
    ];
    Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => r5Pads }, configurable: true, writable: true });
    const l2 = attachWebInputListeners(mockCanvas, null, { touchEmulatesMouse: false });
    // R5-02: fallback ev.button without ev.buttons must map Right=2 -> bit1 (2), Middle=1 -> bit2 (4).
    mockCanvas.dispatch("mousedown", { button: 2 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 2, "R5-02 fallback Right button (ev.button=2) -> bit 1 (2)");
    mockWin.dispatch("mouseup", { button: 2 });
    mockCanvas.dispatch("mousedown", { button: 1 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 4, "R5-02 fallback Middle button (ev.button=1) -> bit 2 (4)");
    mockWin.dispatch("mouseup", { button: 1 });
    mockCanvas.dispatch("touchstart", { cancelable: true, preventDefault() {}, changedTouches: [{ identifier: 7, clientX: 88, clientY: 99 }] });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 0, "touchEmulatesMouse=false must not OR mouse Left bit 0");
    assert.equal(u32[46], 1, "touch_count still recorded when touchEmulatesMouse=false");
    // R5-01: W3C Standard Gamepad button remap + analog triggers.
    const gp0Btn = u32[18];
    assert.equal(gp0Btn, (1 << 6) | (1 << 7) | (1 << 8) | (1 << 11) | (1 << 12) | (1 << 15), `R5-01 exact gp0Btn mask mismatch: 0x${gp0Btn.toString(16)}`);
    assert.ok(Math.abs(f32[22] - 0.25) < 1e-6, "R5-01 gp0 axis0");
    assert.ok(Math.abs(f32[23] - (-0.5)) < 1e-6, "R5-01 gp0 axis1");
    assert.ok(Math.abs(f32[22 + 4] - 0.75) < 1e-6, `R5-01 LT trigger value expected 0.75, got ${f32[26]}`);
    assert.ok(Math.abs(f32[22 + 5] - 1.0) < 1e-6, `R5-01 RT trigger value expected 1.0, got ${f32[27]}`);
    // Non-standard gamepad (mapping: "") falls back to raw buttons & axes[4..5], without double-binding buttons[6..7] to triggers.
    assert.equal(u32[19], (1 << 6) | (1 << 7), "non-standard raw buttons preserved");
    assert.ok(Math.abs(f32[28 + 4] - 0.4) < 1e-6, "non-standard axis4 fallback");
    assert.ok(Math.abs(f32[28 + 5] - (-0.8)) < 1e-6, "non-standard axis5 fallback");
    assert.equal(f32[10], 0, "touchEmulatesMouse=false must not overwrite mouseX");
    assert.equal(f32[11], 0, "touchEmulatesMouse=false must not overwrite mouseY");
    // Extra edge cases: mapping undefined / "xr-standard" / mapping "" with 4 axes must stay non-standard and never double-bind triggers.
    const edgePads = [
      { connected: true, buttons: Array.from({ length: 16 }, (_, i) => ({ pressed: i === 6 || i === 7, value: 1.0 })), axes: [0, 0, 0, 0, 0.2, 0.3] },
      { connected: true, mapping: "xr-standard", buttons: Array.from({ length: 16 }, (_, i) => ({ pressed: i === 6, value: 1.0 })), axes: [0, 0, 0, 0, -0.2, -0.3] },
      { connected: true, mapping: "", buttons: Array.from({ length: 10 }, (_, i) => ({ pressed: i === 6 || i === 7, value: 1.0 })), axes: [0, 0, 0, 0] },
      null,
    ];
    Object.defineProperty(globalThis, "navigator", { value: { getGamepads: () => edgePads }, configurable: true, writable: true });
    mockCanvas.dispatch("mousedown", { button: 0 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 1, "DOM_BTN_TO_MASK ev.button=0 -> bit 0");
    mockWin.dispatch("mouseup", { button: 0 });
    mockCanvas.dispatch("mousedown", { button: 3 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 8, "DOM_BTN_TO_MASK ev.button=3 -> bit 3");
    mockWin.dispatch("mouseup", { button: 3 });
    mockCanvas.dispatch("mousedown", { button: 4 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 16, "DOM_BTN_TO_MASK ev.button=4 -> bit 4");
    mockWin.dispatch("mouseup", { button: 4 });
    mockCanvas.dispatch("mousedown", { button: 99 });
    l2.writePacketEx(mem, 0, 0, 1.0);
    assert.equal(u32[9], 0, "invalid ev.button ignored");
    assert.equal(u32[18], (1 << 6) | (1 << 7), "undefined mapping stays non-standard");
    assert.ok(Math.abs(f32[22 + 4] - 0.2) < 1e-6, "undefined mapping keeps axis4");
    assert.equal(u32[19], 1 << 6, "xr-standard stays non-standard");
    assert.ok(Math.abs(f32[28 + 4] - (-0.2)) < 1e-6, "xr-standard keeps axis4");
    assert.equal(u32[20], (1 << 6) | (1 << 7), "mapping '' raw buttons 6/7 preserved");
    assert.equal(f32[34 + 4], 0, "mapping '' 4-axis must NOT double-bind btn6 to LT");
    assert.equal(f32[34 + 5], 0, "mapping '' 4-axis must NOT double-bind btn7 to RT");
    l2.dispose();
    // A4-08: Verify raised M15_DEFAULT_LIMITS allocate and free cleanly on Wasm32.
    const bigScratch = allocM15Scratch(e);
    assert.equal(bigScratch.tp.bytes, 4194304, "M15_DEFAULT_LIMITS maxTp=4MB");
    assert.equal(bigScratch.inst.bytes, 512 * 80, "M15_DEFAULT_LIMITS maxInst=512");
    assert.equal(bigScratch.d3x.bytes, 256 * 32, "M15_DEFAULT_LIMITS maxD3x=256");
    assert.equal(bigScratch.u3.bytes, 256 * 400, "M15_DEFAULT_LIMITS maxU3=256");
    freeM15Scratch(e, bigScratch);

    // PR 3C-2a: bridge.mjs diet, lazy wgsl/webgl2/demos splits, DOM key table, and visibilitychange.
    const bridgeBytes = fs.statSync(new URL("./bridge.mjs", import.meta.url)).size;
    assert.ok(bridgeBytes <= 130000, `bridge.mjs must stay <= 130000 B raw, got ${bridgeBytes}`);
    const hostBytes = fs.statSync(new URL("./host.mjs", import.meta.url)).size;
    assert.ok(hostBytes <= 35000, `host.mjs must stay <= 35000 B raw, got ${hostBytes}`);
    const wgslBytes = fs.statSync(new URL("./wgsl.mjs", import.meta.url)).size;
    const workletBytes = fs.statSync(new URL("./audio_worklet.js", import.meta.url)).size;
    const initHostGz = zlib.gzipSync(fs.readFileSync(new URL("./bridge.mjs", import.meta.url)), { level: 9 }).length
      + zlib.gzipSync(fs.readFileSync(new URL("./host.mjs", import.meta.url)), { level: 9 }).length
      + zlib.gzipSync(fs.readFileSync(new URL("./wgsl.mjs", import.meta.url)), { level: 9 }).length
      + zlib.gzipSync(fs.readFileSync(new URL("./audio_worklet.js", import.meta.url)), { level: 9 }).length;
    assert.ok(initHostGz <= 60000 && wgslBytes > 0 && workletBytes > 0, `initial WebGPU JS host gz must stay <= 60000 B, got ${initHostGz}`);
    const bridgeSrc = fs.readFileSync(new URL("./bridge.mjs", import.meta.url), "utf8");
    assert.ok(!/^\s*import\s+[^(\n]*['"]\.\/(wgsl|webgl2|demos)\.mjs['"]/m.test(bridgeSrc), "bridge.mjs must not statically import wgsl.mjs, webgl2.mjs, or demos.mjs");
    for (const leaf of ["./host.mjs", "./wgsl.mjs", "./webgl2.mjs"]) {
      const leafSrc = fs.readFileSync(new URL(leaf, import.meta.url), "utf8");
      assert.ok(!/^\s*import\s+/m.test(leafSrc), `${leaf} must have zero static imports`);
    }
    const wgslMod = await import("./wgsl.mjs");
    for (const sym of ["WGSL_2D", "WGSL_M15_SHADOW", "WGSL_M15_SHADOW_SKIN", "WGSL_M15_3D", "WGSL_M15_SKYBOX", "WGSL_M15_POSTFX"]) {
      assert.ok(typeof wgslMod[sym] === "string" && wgslMod[sym].length > 0, `wgsl.mjs missing ${sym}`);
    }
    const gl2Mod = await import("./webgl2.mjs");
    assert.equal(typeof gl2Mod.createM15WebGl2Backend, "function", "webgl2.mjs missing createM15WebGl2Backend");
    const demosMod = await import("./demos.mjs");
    for (const sym of ["mountNebulaWeb", "mountTerraWeb", "mountCollisionArenaWeb", "mountShowcaseWeb", "mountLanternHollowWeb"]) {
      assert.equal(typeof demosMod[sym], "function", `demos.mjs missing ${sym}`);
    }
    for (const [code, expected] of [
      ["KeyA", 0], ["KeyZ", 25], ["Digit0", 26], ["Digit9", 35],
      ["ArrowUp", 36], ["Space", 40], ["ShiftLeft", 46], ["F1", 54],
      ["F12", 65], ["Home", 66], ["Backquote", 81], ["Unknown", -1],
    ]) {
      assert.equal(h.domCodeToKeyIndex(code), expected, `domCodeToKeyIndex(${code}) mismatch`);
    }
    const prevDoc = Object.getOwnPropertyDescriptor(globalThis, "document");
    const docListeners = new Map();
    const mockDoc = {
      hidden: false,
      addEventListener(type, fn) { if (!docListeners.has(type)) docListeners.set(type, new Set()); docListeners.get(type).add(fn); },
      removeEventListener(type, fn) { docListeners.get(type)?.delete(fn); },
    };
    try {
      Object.defineProperty(globalThis, "document", { value: mockDoc, configurable: true, writable: true });
      const l3 = attachWebInputListeners(mockCanvas, null);
      mockWin.dispatch("keydown", { code: "KeyA", shiftKey: false, ctrlKey: false, altKey: false, metaKey: false, repeat: false });
      mockDoc.hidden = true;
      for (const fn of docListeners.get("visibilitychange") || []) fn({});
      l3.writePacketEx(mem, 0, 0, 1.0);
      assert.equal(u32[0], 0, "visibilitychange with document.hidden=true must clear held keys");
      l3.dispose();
    } finally {
      if (prevDoc) Object.defineProperty(globalThis, "document", prevDoc); else delete globalThis.document;
    }

    // B17P1: rebindCanvas moves canvas listeners to replacement canvas and disposes cleanly.
    const mkCanvas = () => {
      const evs = new Map();
      return {
        evs,
        getBoundingClientRect: () => ({ left: 10, top: 20 }),
        addEventListener(t, fn) { if (!evs.has(t)) evs.set(t, new Set()); evs.get(t).add(fn); },
        removeEventListener(t, fn) { evs.get(t)?.delete(fn); },
        fire(t, ev) { for (const fn of evs.get(t) || []) fn(ev); },
      };
    };
    const cA = mkCanvas(), cB = mkCanvas();
    const rc = attachWebInputListeners(cA, null);
    assert.equal(cA.evs.get("mousemove")?.size, 1);
    rc.rebindCanvas(cB);
    assert.equal(cA.evs.get("mousemove")?.size, 0, "old canvas must have mousemove detached");
    assert.equal(cB.evs.get("mousemove")?.size, 1, "new canvas must receive mousemove");
    cA.fire("mousemove", { clientX: 50, clientY: 60, buttons: 0 });
    cB.fire("mousemove", { clientX: 30, clientY: 45, buttons: 1 });
    assert.equal(rc.state.mouseX, 20);
    assert.equal(rc.state.mouseY, 25);
    assert.equal(rc.state.mouseButtons, 1);
    rc.dispose();
    assert.equal(cB.evs.get("mousemove")?.size, 0, "dispose must detach rebound canvas");

    // B17P1: WebGL2 compileGlProgram cleanup, init failure listener cleanup, bad custom shader isolation, HDR fallback non-thrash, and truncated compressed mips.
    {
      const glStats = { shadersCreated: 0, shadersDeleted: 0, progsCreated: 0, progsDeleted: 0, fbosCreated: 0, maxLevel: -1, minFilter: -1, failCompile: false, failLink: false, failHdrFbo: false, texDeleted: 0 };
      const mkGl = () => ({
        VERTEX_SHADER: 1, FRAGMENT_SHADER: 2, COMPILE_STATUS: 3, LINK_STATUS: 4, INVALID_INDEX: 0xffffffff,
        TEXTURE_2D: 10, TEXTURE_MIN_FILTER: 11, TEXTURE_MAX_LEVEL: 12, TEXTURE_MAG_FILTER: 13, TEXTURE_WRAP_S: 14, TEXTURE_WRAP_T: 15,
        LINEAR: 16, LINEAR_MIPMAP_LINEAR: 17, CLAMP_TO_EDGE: 18, RGBA: 19, RGBA8: 20, UNSIGNED_BYTE: 21, FRAMEBUFFER: 22,
        COLOR_ATTACHMENT0: 23, DEPTH_ATTACHMENT: 24, STENCIL_ATTACHMENT: 25, RENDERBUFFER: 26, STENCIL_INDEX8: 27,
        FRAMEBUFFER_COMPLETE: 28, FRAMEBUFFER_INCOMPLETE_ATTACHMENT: 29, ARRAY_BUFFER: 30, ELEMENT_ARRAY_BUFFER: 31,
        DYNAMIC_DRAW: 32, STATIC_DRAW: 33, FLOAT: 34, UNSIGNED_SHORT: 35, UNSIGNED_INT: 36, DEPTH_COMPONENT24: 37,
        TEXTURE_WRAP_R: 38, DEPTH_COMPONENT: 39, COLOR_BUFFER_BIT: 40, DEPTH_BUFFER_BIT: 41, STENCIL_BUFFER_BIT: 42,
        UNIFORM_BUFFER: 43, UNIFORM_BUFFER_OFFSET_ALIGNMENT: 44, MAX_TEXTURE_IMAGE_UNITS: 45, TEXTURE0: 46,
        RGBA16F: 47, HALF_FLOAT: 48, NEAREST: 49, SRGB8_ALPHA8: 50,
        getExtension: () => ({}),
        getParameter: (p) => (p === 44 ? 256 : p === 45 ? 16 : 0),
        isContextLost: () => false,
        createShader: () => ({ _id: ++glStats.shadersCreated }),
        shaderSource: (sh, src) => { sh._src = src; },
        compileShader: (sh) => { sh._bad = glStats.failCompile || (sh._src && sh._src.includes("BAD_SHADER")); },
        getShaderParameter: (sh) => !sh._bad,
        getShaderInfoLog: () => "mock compile fail",
        deleteShader: () => { glStats.shadersDeleted += 1; },
        createProgram: () => ({ _id: ++glStats.progsCreated, _sh: [] }),
        attachShader: (p, sh) => { p._sh.push(sh); },
        linkProgram: (p) => { p._bad = glStats.failLink; },
        getProgramParameter: (p) => !p._bad,
        getProgramInfoLog: () => "mock link fail",
        deleteProgram: () => { glStats.progsDeleted += 1; },
        getUniformBlockIndex: () => 0xffffffff,
        uniformBlockBinding: () => {},
        getUniformLocation: () => ({}),
        createBuffer: () => ({}), bindBuffer: () => {}, bufferData: () => {}, bufferSubData: () => {}, deleteBuffer: () => {},
        createVertexArray: () => ({}), bindVertexArray: () => {}, enableVertexAttribArray: () => {}, vertexAttribPointer: () => {}, vertexAttribDivisor: () => {}, deleteVertexArray: () => {},
        createTexture: () => ({}), bindTexture: () => {}, texImage2D: () => {}, texSubImage2D: () => {}, compressedTexImage2D: () => {}, generateMipmap: () => {},
        texParameteri: (t, p, v) => { if (p === 12) glStats.maxLevel = v; if (p === 11) glStats.minFilter = v; },
        deleteTexture: () => { glStats.texDeleted += 1; },
        createSampler: () => ({}), samplerParameteri: () => {}, bindSampler: () => {}, deleteSampler: () => {},
        createFramebuffer: () => ({ _id: ++glStats.fbosCreated }),
        bindFramebuffer: () => {}, deleteFramebuffer: () => {},
        framebufferTexture2D: () => {},
        createRenderbuffer: () => ({}), bindRenderbuffer: () => {}, renderbufferStorage: () => {}, framebufferRenderbuffer: () => {}, deleteRenderbuffer: () => {},
        checkFramebufferStatus: () => (glStats.failHdrFbo ? 29 : 28),
        viewport: () => {}, scissor: () => {}, enable: () => {}, disable: () => {}, colorMask: () => {}, depthMask: () => {},
        clearColor: () => {}, clearDepth: () => {}, clear: () => {}, useProgram: () => {}, activeTexture: () => {},
        uniform1i: () => {}, uniform1f: () => {}, uniform4f: () => {}, uniform4fv: () => {}, uniformMatrix4fv: () => {},
        blendFunc: () => {}, blendFuncSeparate: () => {}, blendEquation: () => {}, cullFace: () => {}, frontFace: () => {}, depthFunc: () => {},
        stencilFunc: () => {}, stencilOp: () => {}, stencilMask: () => {}, pixelStorei: () => {}, drawArrays: () => {}, drawElements: () => {}, drawElementsInstanced: () => {},
        drawBuffers: () => {}, readBuffer: () => {}, samplerParameterf: () => {}, bindBufferBase: () => {}, blitFramebuffer: () => {},
      });
      const mockShared = {
        M15_BONES_BYTES: 4096, M15_C2D_DRAW_BYTES: 368, M15_C3D_DRAW_BYTES: 1552,
        M15_C3D_HEADER_BYTES: 48, M15_C3D_SCENE_BYTES: 480, M15_DEFAULT_LIMITS: {},
        M15_EXT3D_BYTES: 960, M15_MAX_I2: 64, M15_MAX_I3: 64, M15_MAX_INST: 16, M15_MAX_PFX: 8,
        M15_MAX_RTD: 8, M15_MAX_V2: 64, M15_MAX_V3: 64, UNIFORMS_3D_BYTES: 400,
        callM15Scene: () => 0, clampScissor: (x, y, w, h) => ({ x, y, w, h }),
        hashRgbaWords: (b, o, l) => [l >>> 0, (o + (b[o] || 0)) >>> 0],
        inRange: () => true, makeIdentitySkinPalette: () => new Float32Array(16),
        makeMemViews: () => () => ({}), packSkinVertBytes: () => new Uint8Array(0),
        readM15D2Ex: () => [], readM15D3Ex: () => [], readM15ExtHdr: () => ({}),
        readM15PostFx: () => [], readM15RtDescs: () => [], readSceneHdr: () => ({}),
        spliceGlslSkinned: (s) => s, unpackClear: () => [0, 0, 0, 1], validTexDims: () => true,
      };
      // Init failure leaks zero listeners and deletes already-created shaders/programs.
      const failCanvas = mkCanvas();
      glStats.failCompile = true;
      failCanvas.getContext = () => mkGl();
      let initThrew = false;
      try { gl2Mod.createM15WebGl2Backend(failCanvas, 64, 64, {}, mockShared); } catch { initThrew = true; }
      assert.equal(initThrew, true, "init must throw when built-in shader compilation fails");
      assert.equal(failCanvas.evs.get("webglcontextlost")?.size || 0, 0, "failed init must not leak webglcontextlost listener");
      assert.equal(glStats.shadersCreated, glStats.shadersDeleted, "failed init must delete compiled shaders");
      glStats.failCompile = false;

      // Link failure deletes program and shaders.
      const linkCanvas = mkCanvas();
      glStats.failLink = true;
      linkCanvas.getContext = () => mkGl();
      let linkThrew = false;
      try { gl2Mod.createM15WebGl2Backend(linkCanvas, 64, 64, {}, mockShared); } catch { linkThrew = true; }
      assert.equal(linkThrew, true);
      assert.equal(glStats.progsCreated, glStats.progsDeleted, "link failure must delete program");
      glStats.failLink = false;

      // Bad custom shader is isolated so siblings still compile; truncated compressed mip clamps TEXTURE_MAX_LEVEL.
      const okCanvas = mkCanvas();
      const glOk = mkGl();
      okCanvas.getContext = () => glOk;
      const glB = gl2Mod.createM15WebGl2Backend(okCanvas, 64, 64, {}, mockShared);
      const bad2d = new TextEncoder().encode("BAD_SHADER");
      const good2d = new TextEncoder().encode("void main() {}");
      const srcBuf = new Uint8Array(bad2d.length + good2d.length);
      srcBuf.set(bad2d, 0); srcBuf.set(good2d, bad2d.length);
      const prevWarn = console.warn;
      console.warn = () => {};
      try {
        glB.syncShaders2D([
          { slot: 1, gen: 1, flags: 0, glslOff: 0, glslLen: bad2d.length },
          { slot: 2, gen: 1, flags: 0, glslOff: bad2d.length, glslLen: good2d.length },
        ], srcBuf, new Uint8Array(0));
        assert.equal(glStats.progsCreated - glStats.progsDeleted, 10, "sibling good 2D shader must compile (9 builtin + 1 custom)");
        // 4x4 RGBA8 claiming 3 mips (64+16+4=84B), payload only 80B -> validMips=2 -> MAX_LEVEL=1, minFilter=LINEAR_MIPMAP_LINEAR.
        const texBytes = new Uint8Array(80);
        glB.syncCompressedTextures([{ slot: 7, width: 4, height: 4, fmt: 0, mipCount: 3, byteOffset: 0, byteLen: 80, pad: 0 }], texBytes);
        assert.equal(glStats.maxLevel, 1, "truncated mip chain must clamp TEXTURE_MAX_LEVEL");
        assert.equal(glStats.minFilter, 17, "2 valid mips should keep LINEAR_MIPMAP_LINEAR");
        // Payload too short even for mip 0 -> validMips=0 deletes stale cached slot 7.
        const delBefore = glStats.texDeleted;
        glB.syncCompressedTextures([{ slot: 7, width: 4, height: 4, fmt: 0, mipCount: 1, byteOffset: 0, byteLen: 8, pad: 0 }], texBytes);
        assert.ok(glStats.texDeleted > delBefore, "validMips===0 must delete stale cached texture");
      } finally {
        console.warn = prevWarn;
        glB.dispose();
      }
      assert.equal(okCanvas.evs.get("webglcontextlost")?.size || 0, 0, "dispose must remove contextlost listener");
    }

    // Verify webgl2.mjs HDR RT fallback compares wantHdr instead of resolved hdr.
    const gl2Src = fs.readFileSync(new URL("./webgl2.mjs", import.meta.url), "utf8");
    assert.ok(gl2Src.includes("cached.wantHdr !== wantHdr") && gl2Src.includes("hdr: actualHdr, wantHdr"), "webgl2.mjs must cache wantHdr to prevent HDR fallback FBO thrashing");
    assert.ok(gl2Src.includes("screenGrabGlMap") && gl2Src.includes("dropSg(rt.physSlot)") && gl2Src.includes("dropSg(rtSlot)") && gl2Src.includes("screenGrabGlMap.delete(0)"), "webgl2.mjs must evict screenGrabGlMap on RT recreate, RT eviction, and resize");
    assert.ok(gl2Src.includes("clamp(u_data[24].z, 0.0, 1.0)") && gl2Src.includes("u_ext[59].xyz * (1.0 - metal)") && gl2Src.includes("applyFog3d(litPbr, v_wpos, u_data[4].xyz, hdrMaxP, linCol)"), "webgl2.mjs must clamp AO, attenuate metal sheen, and pass linCol to applyFog3d");
    assert.ok(gl2Src.includes("sampleClamped(v_uv + perp)") && gl2Src.includes("if (entry.tbuf && entry.tVertCount !== nextVc) { gl.deleteBuffer(entry.tbuf)") && gl2Src.includes("if (entry.sbuf && entry.sVertCount !== nextVc) { gl.deleteBuffer(entry.sbuf)"), "webgl2.mjs must use 2-tap FXAA and guard tbuf/sbuf invalidation on vertCount change in syncMeshes");
    const wgslSrc = fs.readFileSync(new URL("./wgsl.mjs", import.meta.url), "utf8");
    assert.ok(wgslSrc.includes("clamp(u3.l3_cone.z, 0.0, 1.0)") && wgslSrc.includes("ext.sheen_color_rough.xyz * (1.0 - metal)") && wgslSrc.includes("apply_fog_3d(lit_pbr, in.wpos, u3.camera_pos.xyz, hdr_max_p, lin_col)") && wgslSrc.includes("sample_clamped(in.uv + perp)"), "wgsl.mjs must clamp AO, attenuate metal sheen, pass lin_col to apply_fog_3d, and use 2-tap FXAA");
    assert.ok(bridgeBytes <= 130000, `bridge.mjs must stay <= 130000 B raw, got ${bridgeBytes}`);
    assert.ok(bridgeSrc.includes("c2dBgCache.clear()") && bridgeSrc.includes("c3dDynPipeCache.clear()") && bridgeSrc.includes("dropRtAux(rt.physSlot)") && bridgeSrc.includes("if (entry.tbuf && entry.tVertCount !== nextVc) { entry.tbuf.destroy()") && bridgeSrc.includes("if (entry.sbuf && entry.sVertCount !== nextVc) { entry.sbuf.destroy()"), "bridge.mjs must clear c2dBgCache/c3dDynPipeCache, drop RT aux caches on recreate, and guard tbuf/sbuf invalidation on vertCount change in syncMeshes");
    assert.ok(bridgeSrc.includes("mipLevelCount: validMips"), "bridge.mjs must pass validMips to createTexture");
    const demosSrc = fs.readFileSync(new URL("./demos.mjs", import.meta.url), "utf8");
    assert.ok(demosSrc.includes("rebindCanvas(ev.canvas)"), "demos.mjs mountFletchWeb must rebind input listeners on fallback canvas replacement");

    // B20PR2: AudioWorklet + createAudioStreamer transferred buffer recycling (zero steady-state allocations).
    {
      const workletSrc = fs.readFileSync(new URL("./audio_worklet.js", import.meta.url), "utf8");
      let ProcCtor = null;
      const workletPosts = [];
      class MockAudioWorkletProcessor {
        constructor() {
          this.port = {
            onmessage: null,
            close() {},
            postMessage(msg, xfer) { workletPosts.push({ msg, xfer }); },
          };
        }
      }
      new Function("AudioWorkletProcessor", "registerProcessor", workletSrc)(
        MockAudioWorkletProcessor,
        (_name, ctor) => { ProcCtor = ctor; },
      );
      assert.ok(typeof ProcCtor === "function", "audio_worklet.js must register FletchAudioProcessor");
      const proc = new ProcCtor();
      const nonRecL = new Float32Array(1024), nonRecR = new Float32Array(1024);
      proc.port.onmessage({ data: { type: "push", left: nonRecL, right: nonRecR } });
      assert.equal(proc.recycleQueue.length, 0, "non-recycling push must leave recycleQueue empty");
      const recL = new Float32Array(1024), recR = new Float32Array(1024);
      proc.port.onmessage({ data: { type: "push", left: recL, right: recR, recycle: true } });
      assert.equal(proc.recycleQueue.length, 1, "recycling push must enqueue pair");
      proc.queued = 512;
      proc.needPending = false;
      proc.process([], [[new Float32Array(128), new Float32Array(128)]]);
      assert.equal(workletPosts.length, 1);
      assert.equal(workletPosts[0].msg.type, "need");
      assert.equal(workletPosts[0].msg.recycle.length, 1);
      assert.equal(workletPosts[0].msg.recycle[0][0].buffer, recL.buffer);
      assert.equal(workletPosts[0].msg.recycle[0][1].buffer, recR.buffer);
      assert.equal(workletPosts[0].xfer.length, 2);
      assert.equal(proc.recycleQueue.length, 0);

      // Pair with createAudioStreamer and confirm steady-state pushes reuse exact ArrayBuffer instances.
      const prevAwn = Object.getOwnPropertyDescriptor(globalThis, "AudioWorkletNode");
      const sentMsgs = [];
      let streamerProc = null;
      const mockCtx = {
        state: "running",
        sampleRate: 48000,
        destination: {},
        audioWorklet: { addModule: () => Promise.resolve() },
        resume: () => Promise.resolve(),
        addEventListener() {},
        removeEventListener() {},
      };
      class MockAudioWorkletNode {
        constructor() {
          streamerProc = new ProcCtor();
          this.port = {
            onmessage: null,
            postMessage: (msg, xfer) => {
              sentMsgs.push({ msg, xfer });
              if (msg.type === "push") streamerProc.port.onmessage({ data: msg });
            },
          };
          streamerProc.port.postMessage = (msg) => {
            if (this.port.onmessage) this.port.onmessage({ data: msg });
          };
        }
        connect() {}
        disconnect() {}
      }
      const pcmOut = new Float32Array(2048);
      Object.defineProperty(globalThis, "AudioWorkletNode", { value: MockAudioWorkletNode, configurable: true, writable: true });
      const streamer = createAudioStreamer(() => mockCtx, () => pcmOut, () => {});
      try {
        const ok = await streamer.start(48000);
        assert.equal(ok, true);
        assert.equal(sentMsgs.length, 2);
        const bufSet = new Set([sentMsgs[0].msg.left.buffer, sentMsgs[0].msg.right.buffer, sentMsgs[1].msg.left.buffer, sentMsgs[1].msg.right.buffer]);
        assert.equal(sentMsgs[0].msg.recycle, true);
        assert.equal(sentMsgs[1].msg.recycle, true);
        for (let i = 0; i < 6; i++) {
          streamerProc.queued = 512;
          streamerProc.needPending = false;
          streamerProc.process([], [[new Float32Array(128), new Float32Array(128)]]);
        }
        assert.equal(sentMsgs.length, 8);
        for (let i = 2; i < 8; i++) {
          assert.ok(bufSet.has(sentMsgs[i].msg.left.buffer), `steady-state push ${i} must reuse left buffer`);
          assert.ok(bufSet.has(sentMsgs[i].msg.right.buffer), `steady-state push ${i} must reuse right buffer`);
        }
      } finally {
        streamer.stop(true);
        if (prevAwn) Object.defineProperty(globalThis, "AudioWorkletNode", prevAwn); else delete globalThis.AudioWorkletNode;
      }

      // NaN/Infinity clamping, mono downmix, and automatic overrun ack in FletchAudioProcessor.
      {
        workletPosts.length = 0;
        const p2 = new ProcCtor();
        const badL = new Float32Array([NaN, Infinity, -Infinity, 2.5, -2.5, 0.25]);
        const badR = new Float32Array([0.5, -0.5, 3.0, -3.0, NaN, -0.25]);
        p2.port.onmessage({ data: { type: "push", left: badL, right: badR } });
        const monoOut = new Float32Array(6);
        p2.process([], [[monoOut]]);
        for (let i = 0; i < monoOut.length; i++) {
          assert.ok(Number.isFinite(monoOut[i]) && monoOut[i] >= -1 && monoOut[i] <= 1, `monoOut[${i}]=${monoOut[i]} must be finite in [-1,1]`);
        }
        assert.equal(monoOut[0], 0.25);
        assert.equal(monoOut[1], -0.25);
        assert.equal(monoOut[2], 0.5);
        assert.equal(monoOut[3], 0.0);
        assert.equal(monoOut[4], -0.5);
        assert.equal(monoOut[5], 0.0);
        // Overrun without msg.ack must still post { type: "ack", dropped > 0 }.
        workletPosts.length = 0;
        const fullL = new Float32Array(16384), fullR = new Float32Array(16384);
        p2.port.onmessage({ data: { type: "push", left: fullL, right: fullR } });
        assert.equal(p2.droppedFrames, 0);
        const overL = new Float32Array(32), overR = new Float32Array(32);
        p2.port.onmessage({ data: { type: "push", left: overL, right: overR } });
        assert.equal(p2.droppedFrames, 32);
        const ackMsg = workletPosts.find((p) => p.msg.type === "ack");
        assert.ok(ackMsg && ackMsg.msg.dropped === 32, `overrun must emit ack with dropped=32, got ${JSON.stringify(workletPosts)}`);
      }

      // createAudioStreamer stops cleanly after 3 failed resume() retries on statechange.
      {
        const listeners = new Map();
        let stopCalls = 0;
        let resumeCalls = 0;
        const prevAwn2 = Object.getOwnPropertyDescriptor(globalThis, "AudioWorkletNode");
        const badCtx = {
          state: "running",
          sampleRate: 48000,
          destination: {},
          audioWorklet: { addModule: () => Promise.resolve() },
          resume: () => { resumeCalls += 1; return Promise.reject(new Error("blocked")); },
          addEventListener(ev, fn) { listeners.set(ev, fn); },
          removeEventListener(ev, fn) { if (listeners.get(ev) === fn) listeners.delete(ev); },
        };
        class DummyNode {
          constructor() { this.port = { onmessage: null, postMessage() {} }; }
          connect() {}
          disconnect() {}
        }
        Object.defineProperty(globalThis, "AudioWorkletNode", { value: DummyNode, configurable: true, writable: true });
        const s2 = createAudioStreamer(() => badCtx, () => new Float32Array(2048), () => {}, () => { stopCalls += 1; });
        try {
          assert.equal(await s2.start(48000), true);
          badCtx.state = "suspended";
          for (let i = 0; i < 3; i++) {
            listeners.get("statechange")?.();
            await new Promise((r) => setTimeout(r, 0));
          }
          assert.equal(resumeCalls, 3);
          assert.equal(s2.isStreaming(), false, "streamer must deactivate after 3 failed resume() retries");
          assert.equal(stopCalls, 1, "onAudioStop must fire when streamer gives up after 3 failed resumes");
        } finally {
          s2.stop(true);
          if (prevAwn2) Object.defineProperty(globalThis, "AudioWorkletNode", prevAwn2); else delete globalThis.AudioWorkletNode;
        }
      }

      // writePacketEx rejects unaligned and out-of-bounds pointers without mutating memory.
      {
        const mem = new WebAssembly.Memory({ initial: 1 });
        const u8 = new Uint8Array(mem.buffer);
        u8.fill(0x5a);
        const inp = attachWebInputListeners(null);
        try {
          assert.equal(inp.writePacketEx(mem, 1, 0, 1), false, "unaligned ptr must be rejected");
          assert.equal(inp.writePacketEx(mem, -4, 0, 1), false, "negative ptr must be rejected");
          assert.equal(inp.writePacketEx(mem, mem.buffer.byteLength - WEB_INPUT_PACKET_EX_BYTES + 4, 0, 1), false, "OOB ptr must be rejected");
          assert.equal(u8[0], 0x5a);
          assert.equal(inp.writePacketEx(mem, 16, 0, 1), true, "aligned in-bounds ptr must succeed");
        } finally {
          inp.dispose();
        }
      }
    }

    // B20PR2: Mock WebGPU device verifying single main pass, coalesced ubExt3d write, fs_3d_vlit vs fs_3d, and state-shadow dedup.
    {
      const prevGpu = Object.getOwnPropertyDescriptor(globalThis, "navigator");
      const prevSh = Object.getOwnPropertyDescriptor(globalThis, "GPUShaderStage");
      const prevBu = Object.getOwnPropertyDescriptor(globalThis, "GPUBufferUsage");
      const prevTu = Object.getOwnPropertyDescriptor(globalThis, "GPUTextureUsage");
      const stats = {
        passes: [], writes: new Map(), fragEps: new Set(),
        setPipe: 0, skipPipe: 0, setVb: 0, setIb: 0, setBg: 0, setSc: 0,
        recordBufs: false, createdBufs: [], bufWrites: [],
        shaderModuleCalls: 0, compileErrorMatch: null,
        trackFeedback: false, createdTexs: [], feedbackHits: [], boundPassViews: [],
      };
      const mkBuf = (desc) => {
        const b = { size: desc.size, usage: desc.usage, destroyed: 0, destroy() { this.destroyed += 1; } };
        if (stats.recordBufs) stats.createdBufs.push(b);
        return b;
      };
      const mkTex = (desc) => {
        const t = { size: desc.size, format: desc.format, views: [], createView() { const v = { _tex: this }; this.views.push(v); return v; }, destroy() {} };
        if (stats.trackFeedback) stats.createdTexs.push(t);
        return t;
      };
      const makeMockDevice = () => {
        const bglLayouts = [];
        return {
          lost: new Promise(() => {}),
          addEventListener() {},
          queue: {
            writeBuffer(buf, _dstOff, data, srcOff, len) {
              stats.writes.set(buf, (stats.writes.get(buf) || 0) + 1);
              if (stats.recordBufs) {
                let bytes = null;
                if (data instanceof ArrayBuffer) {
                  bytes = new Uint8Array(data, srcOff || 0, len ?? (data.byteLength - (srcOff || 0))).slice();
                } else if (ArrayBuffer.isView(data)) {
                  bytes = new Uint8Array(data.buffer, data.byteOffset + (srcOff || 0), len ?? (data.byteLength - (srcOff || 0))).slice();
                }
                stats.bufWrites.push({ buf, bytes });
              }
            },
            writeTexture() {},
            submit() {},
          },
          createShaderModule: (d) => {
            stats.shaderModuleCalls += 1;
            const bad = Boolean(stats.compileErrorMatch && typeof d.code === "string" && d.code.includes(stats.compileErrorMatch));
            return {
              code: d.code,
              getCompilationInfo: () => Promise.resolve({
                messages: bad ? [{ type: "error", lineNum: 1, linePos: 1, message: "mock compile error" }] : [],
              }),
            };
          },
          createBindGroupLayout: (d) => { bglLayouts.push(d); return { _id: bglLayouts.length }; },
          createPipelineLayout: (d) => d,
          createBindGroup: (d) => d,
          createSampler: (d) => d,
          createBuffer: mkBuf,
          createTexture: mkTex,
          createRenderPipeline: (d) => {
            if (d.fragment?.entryPoint) stats.fragEps.add(d.fragment.entryPoint);
            return { _ep: d.fragment?.entryPoint || "", _vs: d.vertex?.entryPoint || "" };
          },
          createCommandEncoder: () => ({
            copyTextureToTexture() {},
            beginRenderPass: (desc) => {
              stats.passes.push(desc);
              const activeCV = desc.colorAttachments?.[0]?.view || null;
              const activeDV = desc.depthStencilAttachment?.view || null;
              return {
                setViewport() {},
                setPipeline(p) { stats.setPipe += 1; this._p = p; },
                setVertexBuffer() { stats.setVb += 1; },
                setIndexBuffer() { stats.setIb += 1; },
                setScissorRect() { stats.setSc += 1; },
                setStencilReference() {},
                setBindGroup(_idx, bg) {
                  stats.setBg += 1;
                  if (stats.trackFeedback && Array.isArray(bg?.entries)) {
                    for (const en of bg.entries) {
                      const res = en?.resource;
                      if (res && res._tex) {
                        stats.boundPassViews.push({ passCv: activeCV, res });
                        if (res === activeCV || res === activeDV) stats.feedbackHits.push(res);
                      }
                    }
                  }
                },
                draw() {},
                drawIndexed() {},
                end() {},
              };
            },
            finish: () => ({}),
          }),
          destroy() {},
        };
      };
      const mainTex = mkTex({ size: [800, 600], format: "bgra8unorm" });
      const mockCanvas = {
        width: 800, height: 600,
        getContext: (kind) => kind === "webgpu" ? { configure() {}, getCurrentTexture: () => mainTex } : null,
      };
      const runMockWebGpu = async (wasmModExports, limits, drawFn) => {
        stats.passes.length = 0; stats.writes.clear(); stats.fragEps.clear();
        stats.setPipe = 0; stats.setVb = 0; stats.setIb = 0; stats.setBg = 0; stats.setSc = 0;
        const dev = makeMockDevice();
        const mockGpu = {
          requestAdapter: async () => ({ features: new Set(), isFallbackAdapter: false, info: {}, requestDevice: async () => dev }),
          getPreferredCanvasFormat: () => "bgra8unorm",
        };
        Object.defineProperty(globalThis, "navigator", { value: { gpu: mockGpu }, configurable: true, writable: true });
        Object.defineProperty(globalThis, "GPUShaderStage", { value: { VERTEX: 1, FRAGMENT: 2 }, configurable: true, writable: true });
        Object.defineProperty(globalThis, "GPUBufferUsage", { value: { VERTEX: 1, INDEX: 2, UNIFORM: 4, COPY_DST: 8 }, configurable: true, writable: true });
        Object.defineProperty(globalThis, "GPUTextureUsage", { value: { TEXTURE_BINDING: 1, COPY_DST: 2, RENDER_ATTACHMENT: 4, COPY_SRC: 8 }, configurable: true, writable: true });
        const renderer = await createM15WebRenderer({ canvas: mockCanvas, width: 800, height: 600, preferredBackend: "webgpu" });
        const sc = allocM15Scratch(wasmModExports, limits);
        try {
          await drawFn(wasmModExports, sc, renderer);
          return {
            passCount: stats.passes.length,
            extWrites: [...stats.writes.entries()].filter(([b]) => b.usage === 12 && b.size >= 1024 && b.size % 1024 === 0),
            maxWritesPerBuf: Math.max(0, ...stats.writes.values()),
            fragEps: new Set(stats.fragEps),
            setPipe: stats.setPipe, setVb: stats.setVb, setIb: stats.setIb, setBg: stats.setBg, setSc: stats.setSc,
          };
        } finally {
          freeM15Scratch(wasmModExports, sc);
          renderer.dispose();
        }
      };
      try {
        // 1. fletch_web.wasm (vertex-lit main scene + shadow pass, single main pass).
        const m15Res = await runMockWebGpu(e, null, (ex, sc, r) => {
          assert.ok(r.render(ex, sc, 0));
        });
        assert.ok(m15Res.fragEps.has("fs_3d_vlit"), `m15 vertex-lit draws must use fs_3d_vlit, got ${[...m15Res.fragEps]}`);
        assert.equal(m15Res.maxWritesPerBuf, 1, `every GPU buffer must be written at most once per frame, got ${m15Res.maxWritesPerBuf}`);
        const m15MainPasses = stats.passes.filter((p) => p.colorAttachments?.some((a) => a.view._tex === mainTex));
        assert.equal(m15MainPasses.length, 1, `fletch_web main canvas must use 1 render pass, got ${m15MainPasses.length}`);

        // Offscreen RT overlay-only 2D draw with stencilMode=1 must enter overlayMode=true and clear stencil.
        const ovRes = await runMockWebGpu(e, null, (ex, sc, r) => {
          const hdr = new Uint32Array(ex.memory.buffer, sc.hdr.p, 16);
          hdr.fill(0); hdr[4] = 4; hdr[5] = 6; hdr[9] = 0xff000000; hdr[10] = 800; hdr[11] = 600;
          const ehdr = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
          ehdr.fill(0); ehdr[3] = 1; ehdr[4] = 1;
          new Uint32Array(ex.memory.buffer, sc.i2.p, 6).set([0, 1, 2, 0, 2, 3]);
          new Uint32Array(ex.memory.buffer, sc.rtd.p, 8).set([1, 1, 64, 64, 0xff000000, 1, 1, 0]);
          new Uint32Array(ex.memory.buffer, sc.d2x.p, 8).set([0, 6, (1 << 16), 1 | (1 << 8), 0, 0, 64, 64]);
          assert.ok(r.renderPrepared(ex, sc));
        });
        assert.ok(ovRes, "offscreen RT overlay stencil mock run must complete");
        const offOvPasses = stats.passes.filter((p) => p.colorAttachments?.some((a) => a.view._tex !== mainTex));
        assert.ok(
          offOvPasses.some((p) => p.depthStencilAttachment?.stencilLoadOp === "clear"),
          `offscreen RT overlay 2D stencil draw must set stencilLoadOp="clear", got ${JSON.stringify(offOvPasses.map((p) => p.depthStencilAttachment?.stencilLoadOp ?? null))}`,
        );

        const bigLim = { maxV3: 65536, maxI3: 196608, maxD3: 512, maxU3: 512, maxV2: 8192, maxI2: 24576, maxD2: 128, maxTd: 64, maxTp: 4194304, maxSd3: 256, maxD3x: 512, maxInst: 512, maxD2x: 128, maxRtd: 16, maxPfx: 24 };
        // 2. terra_bot_web.wasm (Ext3D/PBR scene with offscreen RTs, single main pass, single ubExt3d write).
        if (terraPath) {
          const te = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(terraPath)), {}).exports;
          if (typeof te.__wasm_call_ctors === "function") te.__wasm_call_ctors();
          const tRes = await runMockWebGpu(te, bigLim, (ex, sc, r) => {
            const stBytes = ex.terra_web_state_bytes() >>> 0;
            const pSt = ex.blood_alloc(stBytes, 16) >>> 0;
            const pInp = ex.blood_alloc(32, 16) >>> 0;
            const pExt = ex.blood_alloc(960, 16) >>> 0;
            ex.terra_web_init(42, pSt);
            new Uint32Array(ex.memory.buffer, pInp, 8).fill(0);
            const ok = ex.terra_web_frame_v2(
              pSt, pInp, 0.016, 800, 600, 0.0, 0.0, 1.0, 0,
              sc.v3.p, sc.lim.maxV3, sc.i3.p, sc.lim.maxI3, sc.d3.p, sc.lim.maxD3, sc.u3.p, sc.lim.maxU3,
              sc.v2.p, sc.lim.maxV2, sc.i2.p, sc.lim.maxI2, sc.d2.p, sc.lim.maxD2, sc.td.p, sc.lim.maxTd, sc.tp.p, sc.lim.maxTp, sc.hdr.p,
              sc.sd3.p, sc.lim.maxSd3, sc.d3x.p, sc.lim.maxD3x, sc.inst.p, sc.lim.maxInst, sc.d2x.p, sc.lim.maxD2x, sc.rtd.p, sc.lim.maxRtd, sc.pfx.p, sc.lim.maxPfx,
              sc.env.p, sc.sky.p, sc.ehdr.p, pExt,
            );
            assert.equal(ok >>> 0, 1);
            r.setExt3D(new Uint8Array(ex.memory.buffer, pExt, 960));
            assert.ok(r.renderPrepared(ex, sc));
            ex.blood_free(pExt, 960);
            ex.blood_free(pInp, 32);
            ex.blood_free(pSt, stBytes);
          });
          assert.ok(tRes.fragEps.has("fs_3d"), `terra PBR/Ext3D draws must use fs_3d, got ${[...tRes.fragEps]}`);
          const ubExtWrites = [...stats.writes.entries()].filter(([b, c]) => (b.usage & 4) !== 0 && b.size >= 9 * 1024 && c > 0);
          assert.ok(ubExtWrites.length >= 1 && ubExtWrites.every(([, c]) => c === 1), `ubExt3d must coalesce to 1 writeBuffer/frame, got ${JSON.stringify(ubExtWrites.map(([b, c]) => [b.size, c]))}`);
          const terraMainPasses = stats.passes.filter((p) => p.colorAttachments?.some((a) => a.view._tex === mainTex));
          assert.equal(terraMainPasses.length, 1, `terra_bot main canvas must use 1 render pass, got ${terraMainPasses.length}`);
        }

        // 3. lantern_hollow_web.wasm (2D + custom shader + stencil/screen-grab).
        if (lanternPath) {
          const le = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(lanternPath)), {}).exports;
          if (typeof le.__wasm_call_ctors === "function") le.__wasm_call_ctors();
          const lRes = await runMockWebGpu(le, bigLim, (ex, sc, r) => {
            const stBytes = ex.lantern_web_state_bytes() >>> 0;
            const pSt = ex.blood_alloc(stBytes, 16) >>> 0;
            const pInp = ex.blood_alloc(32, 16) >>> 0;
            const pC2dDesc = ex.blood_alloc(16 * 32, 16) >>> 0;
            const pC2dDraw = ex.blood_alloc(32 * 368, 16) >>> 0;
            const pC2dSrc = ex.blood_alloc(131072, 16) >>> 0;
            ex.lantern_web_init(42, pSt);
            new Uint32Array(ex.memory.buffer, pInp, 8).fill(0);
            const ok = ex.lantern_web_frame(
              pSt, pInp, 1 / 60, 800, 600,
              sc.v3.p, sc.lim.maxV3, sc.i3.p, sc.lim.maxI3, sc.d3.p, sc.lim.maxD3, sc.u3.p, sc.lim.maxU3,
              sc.v2.p, sc.lim.maxV2, sc.i2.p, sc.lim.maxI2, sc.d2.p, sc.lim.maxD2, sc.td.p, sc.lim.maxTd, sc.tp.p, sc.lim.maxTp, sc.hdr.p,
              sc.sd3.p, sc.lim.maxSd3, sc.d3x.p, sc.lim.maxD3x, sc.inst.p, sc.lim.maxInst, sc.d2x.p, sc.lim.maxD2x, sc.rtd.p, sc.lim.maxRtd, sc.pfx.p, sc.lim.maxPfx,
              sc.env.p, sc.sky.p, sc.ehdr.p,
              pC2dDesc, 16, pC2dDraw, 32, pC2dSrc, 131072,
            );
            assert.equal(ok >>> 0, 1);
            const eh = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
            const nDesc = eh[14] & 0xFFFF, nDraw = eh[14] >>> 16, nSrc = eh[15];
            const descs = readM15Shader2DDescs(ex.memory, pC2dDesc, nDesc);
            r.syncShaders2D(descs, new Uint8Array(ex.memory.buffer, pC2dSrc, nSrc), new Uint8Array(ex.memory.buffer, pC2dDraw, nDraw * 368));
            assert.ok(r.renderPrepared(ex, sc));
            ex.blood_free(pC2dSrc, 131072);
            ex.blood_free(pC2dDraw, 32 * 368);
            ex.blood_free(pC2dDesc, 16 * 32);
            ex.blood_free(pInp, 32);
            ex.blood_free(pSt, stBytes);
          });
          assert.ok(lRes.passCount >= 1 && lRes.maxWritesPerBuf === 1, `lantern mock WebGPU failed: passes=${lRes.passCount} maxWrites=${lRes.maxWritesPerBuf}`);
          assert.ok(lRes.setPipe > 0 && lRes.setBg > 0);
        }

        // B21: WebGPU syncMeshes preserves tbuf/sbuf across same-vertCount in-place & index-only recreate,
        // overwrites tbuf on reuse=0, and destroys on vertCount or gen change.
        await runMockWebGpu(e, null, (_ex, _sc, r) => {
          const v3 = new Uint8Array(3 * 36);
          const i3 = new Uint8Array(3 * 4);
          const i6 = new Uint8Array(6 * 4);
          const tang1 = new Float32Array([1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1]);
          const tang2 = new Float32Array([2, 0, 0, 1, 0, 2, 0, 1, 0, 0, 2, 1]);
          const tangSmall = new Float32Array([3, 0, 0, 1, 0, 3, 0, 1]);
          const skinJ = new Uint8Array(3 * 4);
          const skinW = new Float32Array([1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]);
          const skinJ2 = new Uint8Array(2 * 4);
          const skinW2 = new Float32Array([1, 0, 0, 0, 1, 0, 0, 0]);
          const pal = new Float32Array(1024);
          const emptyF = new Float32Array(0), emptyU = new Uint8Array(0);
          stats.recordBufs = true;
          try {
            stats.createdBufs.length = 0; stats.bufWrites.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(stats.createdBufs.length, 2, "initial syncMeshes must create vbuf+ibuf");
            const [vbuf1, ibuf1] = stats.createdBufs;
            stats.createdBufs.length = 0;
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 12, gen: 1 }], tang1);
            assert.equal(stats.createdBufs.length, 1, "initial syncTangents3D must create tbuf");
            const tbuf1 = stats.createdBufs[0];
            stats.createdBufs.length = 0;
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 3, gen: 1 }], skinJ, skinW, pal, []);
            assert.equal(stats.createdBufs.length, 1, "initial syncSkins3D must create sbuf");
            const sbuf1 = stats.createdBufs[0];
            const tw0 = stats.writes.get(tbuf1) || 0;
            const sw0 = stats.writes.get(sbuf1) || 0;
            // (a) Same-vertCount in-place + reuse=1 preserves tbuf/sbuf with 0 destroys and 0 re-uploads.
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyF);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.destroyed, 0, "WebGPU in-place same-vertCount must preserve tbuf");
            assert.equal(sbuf1.destroyed, 0, "WebGPU in-place same-vertCount must preserve sbuf");
            assert.equal(stats.writes.get(tbuf1) || 0, tw0, "WebGPU reuse=1 must not re-upload tbuf");
            assert.equal(stats.writes.get(sbuf1) || 0, sw0, "WebGPU reuse=1 must not re-upload sbuf");
            // (b) Same-vertCount in-place + reuse=0 overwrites tbuf in-place with updated tangent floats.
            stats.bufWrites.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 12, gen: 1 }], tang2);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.destroyed, 0, "WebGPU reuse=0 same-vertCount must update tbuf in-place");
            assert.equal(sbuf1.destroyed, 0, "WebGPU tangent update must preserve sbuf");
            assert.equal(stats.writes.get(tbuf1) || 0, tw0 + 1, "WebGPU reuse=0 must write fresh tangents");
            const tWrite = stats.bufWrites.find((w) => w.buf === tbuf1);
            assert.ok(tWrite && new Float32Array(tWrite.bytes.buffer)[0] === 2.0, "WebGPU tbuf write must contain new tangent data");
            assert.equal(stats.writes.get(sbuf1) || 0, sw0, "WebGPU reuse=1 must still skip sbuf upload");
            // (c) Index-only growth (same gen & vertCount) preserves tbuf/sbuf across recreate.
            stats.createdBufs.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 6, flags: 3 }], v3, i6);
            assert.equal(vbuf1.destroyed, 1, "WebGPU index-only recreate must destroy old vbuf");
            assert.equal(ibuf1.destroyed, 1, "WebGPU index-only recreate must destroy old ibuf");
            assert.equal(tbuf1.destroyed, 0, "WebGPU index-only recreate must preserve tbuf");
            assert.equal(sbuf1.destroyed, 0, "WebGPU index-only recreate must preserve sbuf");
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyF);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.destroyed, 0, "WebGPU post-recreate reuse=1 must keep tbuf alive");
            assert.equal(sbuf1.destroyed, 0, "WebGPU post-recreate reuse=1 must keep sbuf alive");
            // (d) Changed vertCount in-place (3 -> 2) immediately destroys tbuf & sbuf.
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 2, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(tbuf1.destroyed, 1, "WebGPU changed vertCount must destroy tbuf");
            assert.equal(sbuf1.destroyed, 1, "WebGPU changed vertCount must destroy sbuf");
            // (e) Generation change (gen 1 -> 2, same vertCount) destroys new tbuf & sbuf.
            stats.createdBufs.length = 0;
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 8, gen: 1 }], tangSmall);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 2, gen: 1 }], skinJ2, skinW2, pal, []);
            assert.equal(stats.createdBufs.length, 2, "WebGPU must recreate tbuf+sbuf for 2-vert mesh");
            const [tbuf2, sbuf2] = stats.createdBufs;
            r.syncMeshes([{ meshSlot: 1, gen: 2, vertOff: 0, vertCount: 2, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(tbuf2.destroyed, 1, "WebGPU gen change must destroy tbuf");
            assert.equal(sbuf2.destroyed, 1, "WebGPU gen change must destroy sbuf");
          } finally {
            stats.recordBufs = false;
            stats.createdBufs.length = 0;
            stats.bufWrites.length = 0;
          }
        });

        // PR E: Broken custom WGSL shaders are tombstoned after getCompilationInfo error (no per-frame recompile loop).
        await runMockWebGpu(e, null, async (_ex, _sc, r) => {
          stats.compileErrorMatch = "BROKEN_WGSL_TOMBSTONE";
          const badBytes = new TextEncoder().encode("fn BROKEN_WGSL_TOMBSTONE() {}");
          const prevErr = console.error;
          console.error = () => {};
          try {
            stats.shaderModuleCalls = 0;
            r.syncShaders3D([{ slot: 1, gen: 7, wgslOff: 0, wgslLen: badBytes.byteLength, flags: 0 }], badBytes, new Uint8Array(0));
            r.syncShaders2D([{ slot: 2, gen: 9, wgslOff: 0, wgslLen: badBytes.byteLength, flags: 0 }], badBytes, new Uint8Array(0));
            assert.equal(stats.shaderModuleCalls, 2, "frame 1 must compile bad 3D and 2D shaders once");
            await new Promise((res) => setTimeout(res, 0));
            r.syncShaders3D([{ slot: 1, gen: 7, wgslOff: 0, wgslLen: badBytes.byteLength, flags: 0 }], badBytes, new Uint8Array(0));
            r.syncShaders2D([{ slot: 2, gen: 9, wgslOff: 0, wgslLen: badBytes.byteLength, flags: 0 }], badBytes, new Uint8Array(0));
            assert.equal(stats.shaderModuleCalls, 2, "frame 2 must hit null tombstone and not recompile bad WGSL shaders");
          } finally {
            console.error = prevErr;
            stats.compileErrorMatch = null;
          }
        });

        // PR E: WebGPU aliased physSlot self-feedback guard checks physical view identity, not only logical slot ints.
        await runMockWebGpu(e, null, (ex, sc, r) => {
          stats.trackFeedback = true;
          stats.createdTexs.length = 0;
          stats.feedbackHits.length = 0;
          stats.boundPassViews.length = 0;
          try {
            const hdr = new Uint32Array(ex.memory.buffer, sc.hdr.p, 16);
            hdr.fill(0);
            hdr[4] = 4; hdr[5] = 6; hdr[9] = 0xff000000; hdr[10] = 800; hdr[11] = 600;
            const i2 = new Uint32Array(ex.memory.buffer, sc.i2.p, 6);
            i2.set([0, 1, 2, 0, 2, 3]);
            const ehdr = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
            ehdr.fill(0); ehdr[3] = 1; ehdr[4] = 2; ehdr[5] = 1;
            const rtd = new Uint32Array(ex.memory.buffer, sc.rtd.p, 16);
            rtd.set([
              1, 5, 64, 64, 0xff000000, 1, 1, 6,
              (17 | (1 << 8) | 0x30000) >>> 0, 7, 64, 64, 0xff000000, 1, 2, 8,
            ]);
            const d2x = new Uint32Array(ex.memory.buffer, sc.d2x.p, 8);
            d2x.set([0, 6, 5, 17 << 8, 0, 0, 64, 64]);
            const pfx = new Uint32Array(ex.memory.buffer, sc.pfx.p, 16);
            pfx.fill(0);
            pfx[0] = 0; pfx[1] = 5; pfx[2] = (17 | (6 << 16)) >>> 0; pfx[3] = 1 << 16;
            new Float32Array(ex.memory.buffer, sc.pfx.p, 16)[6] = 64;
            new Float32Array(ex.memory.buffer, sc.pfx.p, 16)[7] = 64;
            assert.ok(r.renderPrepared(ex, sc));
            const rtColorTex = stats.createdTexs.find((t) => t.size[0] === 64 && t.format === "rgba8unorm");
            const rtDepthTex = stats.createdTexs.find((t) => t.size[0] === 64 && t.format === "depth32float");
            assert.ok(rtColorTex && rtDepthTex, "aliased physSlot test must allocate 64x64 RT color+depth textures");
            assert.equal(stats.feedbackHits.length, 0, "WebGPU must never bind active color/depth attachment view");
            const leaked = stats.boundPassViews.filter((b) => b.passCv?._tex === rtColorTex && (b.res._tex === rtColorTex || b.res._tex === rtDepthTex));
            assert.equal(leaked.length, 0, "WebGPU aliased physSlot pass 2 must not bind physSlot=1 colorView or depthView");
          } finally {
            stats.trackFeedback = false;
            stats.createdTexs.length = 0;
            stats.feedbackHits.length = 0;
            stats.boundPassViews.length = 0;
          }
        });
      } finally {
        if (prevGpu) Object.defineProperty(globalThis, "navigator", prevGpu); else delete globalThis.navigator;
        if (prevSh) Object.defineProperty(globalThis, "GPUShaderStage", prevSh); else delete globalThis.GPUShaderStage;
        if (prevBu) Object.defineProperty(globalThis, "GPUBufferUsage", prevBu); else delete globalThis.GPUBufferUsage;
        if (prevTu) Object.defineProperty(globalThis, "GPUTextureUsage", prevTu); else delete globalThis.GPUTextureUsage;
      }
    }

    // B20PR3: Mock WebGL2 render test verifying UBO bindings (3/4/5), 0 per-draw uniform1i, 0 built-in 3D uniform4fv, and invalidateFramebuffer.
    {
      const glCounts = { uniform1i: 0, uniform4fv: 0, bindFbo: 0, invalidate: 0, uboSlots: new Set(), useProg: 0, blendEqs: [], recordBufs: false, createdBufs: [], bufWrites: [], boundArrayBuf: null, trackFeedback: false, activeTexUnit: 0x84c0, boundTex: new Map(), curFbo: null, fboColor: new Map(), fboDepth: new Map(), createdTexs: [], pass2Texs: [] };
      const fboList = [];
      const mkGl2 = () => {
        const base = {
          INVALID_INDEX: 0xffffffff, FRAMEBUFFER_COMPLETE: 28,
          ARRAY_BUFFER: 0x8892,
          TEXTURE_2D: 0x0de1, TEXTURE0: 0x84c0,
          FUNC_ADD: 0x8006, FUNC_REVERSE_SUBTRACT: 0x800b,
          DEPTH_ATTACHMENT: 0x8d00, COLOR_ATTACHMENT0: 0x8ce0, STENCIL_ATTACHMENT: 0x8d20,
          FRAMEBUFFER: 0x8d40, READ_FRAMEBUFFER: 0x8ca8, DRAW_FRAMEBUFFER: 0x8ca9,
          UNIFORM_BUFFER_OFFSET_ALIGNMENT: 0x8a34, MAX_TEXTURE_IMAGE_UNITS: 0x8872,
          getExtension: () => ({}),
          getParameter: (p) => (p === 0x8a34 ? 256 : p === 0x8872 ? 16 : 0),
          isContextLost: () => false,
          createShader: () => ({}), shaderSource() {}, compileShader() {},
          getShaderParameter: () => true, getShaderInfoLog: () => "", deleteShader() {},
          createProgram: () => ({}), attachShader() {}, linkProgram() {},
          getProgramParameter: () => true, getProgramInfoLog: () => "", deleteProgram() {},
          getUniformBlockIndex: () => 1, uniformBlockBinding() {},
          getUniformLocation: () => ({}),
          createBuffer: () => { const b = { deleted: 0 }; if (glCounts.recordBufs) glCounts.createdBufs.push(b); return b; },
          deleteBuffer: (b) => { if (b) b.deleted = (b.deleted || 0) + 1; },
          bindBuffer: (t, b) => { if (t === 0x8892) glCounts.boundArrayBuf = b; },
          bufferData: (t, d) => { if (glCounts.recordBufs && t === 0x8892 && glCounts.boundArrayBuf && ArrayBuffer.isView(d)) glCounts.bufWrites.push({ buf: glCounts.boundArrayBuf, bytes: new Uint8Array(d.buffer, d.byteOffset, d.byteLength).slice() }); },
          bufferSubData: (t, _o, d) => { if (glCounts.recordBufs && t === 0x8892 && glCounts.boundArrayBuf && ArrayBuffer.isView(d)) glCounts.bufWrites.push({ buf: glCounts.boundArrayBuf, bytes: new Uint8Array(d.buffer, d.byteOffset, d.byteLength).slice() }); },
          createVertexArray: () => ({}),
          createTexture: () => { const t = { _id: glCounts.createdTexs.length + 1 }; if (glCounts.trackFeedback) glCounts.createdTexs.push(t); return t; },
          activeTexture(u) { glCounts.activeTexUnit = u; },
          bindTexture(t, tex) { if (t === 0x0de1) glCounts.boundTex.set(glCounts.activeTexUnit, tex); },
          framebufferTexture2D(t, att, _tt, tex) {
            if (t === 0x8d40 && glCounts.curFbo) {
              if (att === 0x8ce0) glCounts.fboColor.set(glCounts.curFbo, tex);
              else if (att === 0x8d00) glCounts.fboDepth.set(glCounts.curFbo, tex);
            }
          },
          drawElements() { if (glCounts.trackFeedback && glCounts.curFbo) { for (const tx of glCounts.boundTex.values()) if (tx) glCounts.pass2Texs.push({ fbo: glCounts.curFbo, tex: tx }); } },
          drawArrays() { if (glCounts.trackFeedback && glCounts.curFbo) { for (const tx of glCounts.boundTex.values()) if (tx) glCounts.pass2Texs.push({ fbo: glCounts.curFbo, tex: tx }); } },
          createSampler: () => ({}),
          createFramebuffer: () => { const f = { _id: fboList.length + 1 }; fboList.push(f); return f; },
          createRenderbuffer: () => ({}),
          checkFramebufferStatus: () => 28,
          useProgram() { glCounts.useProg += 1; },
          uniform1i() { glCounts.uniform1i += 1; },
          uniform4fv() { glCounts.uniform4fv += 1; },
          blendEquationSeparate(rgb) { glCounts.blendEqs.push(rgb); },
          bindFramebuffer(t, f) { if (t === 0x8d40) { glCounts.bindFbo += 1; glCounts.curFbo = f; } },
          bindBufferRange(_t, slot) { glCounts.uboSlots.add(slot); },
          invalidateFramebuffer(_t, atts) { if (Array.isArray(atts) && atts.includes(0x8d00)) glCounts.invalidate += 1; },
        };
        let nextEnum = 100;
        const enums = new Map();
        return new Proxy(base, {
          get(target, prop) {
            if (prop in target) return target[prop];
            if (typeof prop === "string" && /^[A-Z0-9_]+$/.test(prop)) {
              if (!enums.has(prop)) enums.set(prop, nextEnum++);
              return enums.get(prop);
            }
            return () => {};
          },
        });
      };
      const glCanvas = { width: 800, height: 600, addEventListener() {}, removeEventListener() {}, getContext: (k) => (k === "webgl2" ? mkGl2() : null) };
      const bigLim = { maxV3: 65536, maxI3: 196608, maxD3: 512, maxU3: 512, maxV2: 8192, maxI2: 24576, maxD2: 128, maxTd: 64, maxTp: 4194304, maxSd3: 256, maxD3x: 512, maxInst: 512, maxD2x: 128, maxRtd: 16, maxPfx: 24 };
      const runGl = async (ex, lim, fn) => {
        fboList.length = 0;
        const r = await createM15WebRenderer({ canvas: glCanvas, width: 800, height: 600, preferredBackend: "webgl2" });
        const sc = allocM15Scratch(ex, lim);
        const ctx = fn.init?.(ex, sc, r);
        await fn.frame(ex, sc, r, ctx);
        glCounts.uniform1i = 0; glCounts.uniform4fv = 0; glCounts.bindFbo = 0; glCounts.invalidate = 0; glCounts.uboSlots.clear(); glCounts.useProg = 0;
        await fn.frame(ex, sc, r, ctx);
        const out = { uniform1i: glCounts.uniform1i, uniform4fv: glCounts.uniform4fv, bindFbo: glCounts.bindFbo, invalidate: glCounts.invalidate, uboSlots: new Set(glCounts.uboSlots), useProg: glCounts.useProg };
        fn.cleanup?.(ex, ctx);
        freeM15Scratch(ex, sc);
        r.dispose();
        return out;
      };
      const m15Gl = await runGl(e, null, { frame: (ex, sc, r) => assert.ok(r.render(ex, sc, 1)) });
      assert.equal(m15Gl.uniform1i, 0, `m15 WebGL2 steady frame must emit 0 uniform1i, got ${m15Gl.uniform1i}`);
      assert.equal(m15Gl.uniform4fv, 1, `m15 WebGL2 built-in 3D must emit only 1 uniform4fv (sky), got ${m15Gl.uniform4fv}`);
      for (const slot of [3, 4, 5]) assert.ok(m15Gl.uboSlots.has(slot), `m15 WebGL2 must bind UBO slot ${slot}, got ${[...m15Gl.uboSlots]}`);
      if (terraPath) {
        const te = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(terraPath)), {}).exports;
        if (typeof te.__wasm_call_ctors === "function") te.__wasm_call_ctors();
        const tGl = await runGl(te, bigLim, {
          init: (ex) => { const sz = ex.terra_web_state_bytes() >>> 0; const st = ex.blood_alloc(sz, 16) >>> 0; const inp = ex.blood_alloc(32, 16) >>> 0; const ext = ex.blood_alloc(960, 16) >>> 0; ex.terra_web_init(42, st); return { sz, st, inp, ext }; },
          frame: (ex, sc, r, c) => { new Uint32Array(ex.memory.buffer, c.inp, 8).fill(0); ex.terra_web_frame_v2(c.st, c.inp, 0.016, 800, 600, 0, 0, 1, 0, sc.v3.p, sc.lim.maxV3, sc.i3.p, sc.lim.maxI3, sc.d3.p, sc.lim.maxD3, sc.u3.p, sc.lim.maxU3, sc.v2.p, sc.lim.maxV2, sc.i2.p, sc.lim.maxI2, sc.d2.p, sc.lim.maxD2, sc.td.p, sc.lim.maxTd, sc.tp.p, sc.lim.maxTp, sc.hdr.p, sc.sd3.p, sc.lim.maxSd3, sc.d3x.p, sc.lim.maxD3x, sc.inst.p, sc.lim.maxInst, sc.d2x.p, sc.lim.maxD2x, sc.rtd.p, sc.lim.maxRtd, sc.pfx.p, sc.lim.maxPfx, sc.env.p, sc.sky.p, sc.ehdr.p, c.ext); r.setExt3D(new Uint8Array(ex.memory.buffer, c.ext, 960)); assert.ok(r.renderPrepared(ex, sc)); },
          cleanup: (ex, c) => { ex.blood_free(c.ext, 960); ex.blood_free(c.inp, 32); ex.blood_free(c.st, c.sz); },
        });
        assert.equal(tGl.uniform1i, 0, `terra WebGL2 steady frame must emit 0 uniform1i, got ${tGl.uniform1i}`);
        assert.equal(tGl.uniform4fv, 1, `terra WebGL2 steady frame must emit only 1 uniform4fv (sky), got ${tGl.uniform4fv}`);
        for (const slot of [3, 4, 5]) assert.ok(tGl.uboSlots.has(slot), `terra WebGL2 must bind UBO slot ${slot}`);
        assert.ok(tGl.bindFbo < 15, `terra WebGL2 pure-PostFX RTs must skip wasted fbo binds, got ${tGl.bindFbo}`);
        // Verify invalidateFramebuffer fires on an offscreen 3D RT whose depthTexSlot is 0 and unused downstream.
        const invGl = await runGl(te, bigLim, {
          init: (ex) => { const sz = ex.terra_web_state_bytes() >>> 0; const st = ex.blood_alloc(sz, 16) >>> 0; const inp = ex.blood_alloc(32, 16) >>> 0; const ext = ex.blood_alloc(960, 16) >>> 0; ex.terra_web_init(42, st); return { sz, st, inp, ext }; },
          frame: (ex, sc, r, c) => {
            new Uint32Array(ex.memory.buffer, c.inp, 8).fill(0);
            ex.terra_web_frame_v2(c.st, c.inp, 0.016, 800, 600, 0, 0, 1, 0, sc.v3.p, sc.lim.maxV3, sc.i3.p, sc.lim.maxI3, sc.d3.p, sc.lim.maxD3, sc.u3.p, sc.lim.maxU3, sc.v2.p, sc.lim.maxV2, sc.i2.p, sc.lim.maxI2, sc.d2.p, sc.lim.maxD2, sc.td.p, sc.lim.maxTd, sc.tp.p, sc.lim.maxTp, sc.hdr.p, sc.sd3.p, sc.lim.maxSd3, sc.d3x.p, sc.lim.maxD3x, sc.inst.p, sc.lim.maxInst, sc.d2x.p, sc.lim.maxD2x, sc.rtd.p, sc.lim.maxRtd, sc.pfx.p, sc.lim.maxPfx, sc.env.p, sc.sky.p, sc.ehdr.p, c.ext);
            const eh = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
            const rtCnt = eh[4];
            const ru = new Uint32Array(ex.memory.buffer, sc.rtd.p, rtCnt * 8);
            for (let i = 0; i < rtCnt; i++) ru[i * 8 + 7] &= ~(0xFFFF | (0xFF << 17));
            r.setExt3D(new Uint8Array(ex.memory.buffer, c.ext, 960));
            assert.ok(r.renderPrepared(ex, sc));
          },
          cleanup: (ex, c) => { ex.blood_free(c.ext, 960); ex.blood_free(c.inp, 32); ex.blood_free(c.st, c.sz); },
        });
        assert.ok(invGl.invalidate >= 1, `terra offscreen 3D RT with unused depth must call invalidateFramebuffer, got ${invGl.invalidate}`);
      }
      if (lanternPath) {
        const le = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(lanternPath)), {}).exports;
        if (typeof le.__wasm_call_ctors === "function") le.__wasm_call_ctors();
        const lGl = await runGl(le, bigLim, {
          init: (ex) => { const sz = ex.lantern_web_state_bytes() >>> 0; const st = ex.blood_alloc(sz, 16) >>> 0; const inp = ex.blood_alloc(32, 16) >>> 0; const cd = ex.blood_alloc(16 * 32, 16) >>> 0; const cdr = ex.blood_alloc(32 * 368, 16) >>> 0; const cs = ex.blood_alloc(131072, 16) >>> 0; ex.lantern_web_init(42, st); return { sz, st, inp, cd, cdr, cs }; },
          frame: (ex, sc, r, c) => { new Uint32Array(ex.memory.buffer, c.inp, 8).fill(0); ex.lantern_web_frame(c.st, c.inp, 1 / 60, 800, 600, sc.v3.p, sc.lim.maxV3, sc.i3.p, sc.lim.maxI3, sc.d3.p, sc.lim.maxD3, sc.u3.p, sc.lim.maxU3, sc.v2.p, sc.lim.maxV2, sc.i2.p, sc.lim.maxI2, sc.d2.p, sc.lim.maxD2, sc.td.p, sc.lim.maxTd, sc.tp.p, sc.lim.maxTp, sc.hdr.p, sc.sd3.p, sc.lim.maxSd3, sc.d3x.p, sc.lim.maxD3x, sc.inst.p, sc.lim.maxInst, sc.d2x.p, sc.lim.maxD2x, sc.rtd.p, sc.lim.maxRtd, sc.pfx.p, sc.lim.maxPfx, sc.env.p, sc.sky.p, sc.ehdr.p, c.cd, 16, c.cdr, 32, c.cs, 131072); const eh = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16); const nd = eh[14] & 0xFFFF, ndr = eh[14] >>> 16, ns = eh[15]; const ds = readM15Shader2DDescs(ex.memory, c.cd, nd); r.syncShaders2D(ds, new Uint8Array(ex.memory.buffer, c.cs, ns), new Uint8Array(ex.memory.buffer, c.cdr, ndr * 368)); assert.ok(r.renderPrepared(ex, sc)); },
          cleanup: (ex, c) => { ex.blood_free(c.cs, 131072); ex.blood_free(c.cdr, 32 * 368); ex.blood_free(c.cd, 16 * 32); ex.blood_free(c.inp, 32); ex.blood_free(c.st, c.sz); },
        });
        assert.equal(lGl.uniform1i, 0, `lantern WebGL2 steady frame must emit 0 uniform1i, got ${lGl.uniform1i}`);
      }
      // Verify WebGL2 blendEquationSeparate resets from FUNC_REVERSE_SUBTRACT (6) -> disabled (4) -> FUNC_ADD (0).
      {
        glCounts.blendEqs = [];
        const bGl = await runGl(e, null, {
          frame: (ex, sc, r) => {
            const hdr = new Uint32Array(ex.memory.buffer, sc.hdr.p, 16);
            hdr.fill(0);
            hdr[4] = 12; hdr[5] = 18; hdr[6] = 0; hdr[9] = 0xff000000; hdr[10] = 800; hdr[11] = 600;
            const ehdr = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
            ehdr.fill(0); ehdr[3] = 3;
            const i2 = new Uint32Array(ex.memory.buffer, sc.i2.p, 18);
            i2.set([0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7, 8, 9, 10, 8, 10, 11]);
            const d2x = new Uint32Array(ex.memory.buffer, sc.d2x.p, 24);
            d2x.fill(0);
            // 3 quads: mode 6 (flags=80), mode 4 (flags=64), mode 0 (flags=0).
            const modes = [80, 64, 0];
            for (let q = 0; q < 3; q++) {
              d2x[q * 8] = q * 6; d2x[q * 8 + 1] = 6; d2x[q * 8 + 2] = 0; d2x[q * 8 + 3] = modes[q];
              d2x[q * 8 + 6] = 800; d2x[q * 8 + 7] = 600;
            }
            assert.ok(r.renderPrepared(ex, sc));
          },
        });
        assert.ok(bGl, "blend 6->4->0 mock run must complete");
        const eqs = glCounts.blendEqs;
        const revIdx = eqs.indexOf(0x800b);
        assert.ok(revIdx >= 0 && eqs.slice(revIdx + 1).includes(0x8006), `WebGL2 blendEquationSeparate must restore FUNC_ADD after 6->4->0, got ${eqs.map((x) => x.toString(16)).join(",")}`);
      }
      // B21: WebGL2 syncMeshes preserves tbuf/sbuf across same-vertCount in-place & index-only recreate,
      // overwrites tbuf on reuse=0, and deletes on vertCount or gen change.
      await runGl(e, null, {
        frame: () => {},
        init: (_ex, _sc, r) => {
          const v3 = new Uint8Array(3 * 36);
          const i3 = new Uint8Array(3 * 4);
          const i6 = new Uint8Array(6 * 4);
          const tang1 = new Float32Array([1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1]);
          const tang2 = new Float32Array([2, 0, 0, 1, 0, 2, 0, 1, 0, 0, 2, 1]);
          const tangSmall = new Float32Array([3, 0, 0, 1, 0, 3, 0, 1]);
          const skinJ = new Uint8Array(3 * 4);
          const skinW = new Float32Array([1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0]);
          const skinJ2 = new Uint8Array(2 * 4);
          const skinW2 = new Float32Array([1, 0, 0, 0, 1, 0, 0, 0]);
          const pal = new Float32Array(1024);
          const emptyF = new Float32Array(0), emptyU = new Uint8Array(0);
          glCounts.recordBufs = true;
          try {
            glCounts.createdBufs.length = 0; glCounts.bufWrites.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(glCounts.createdBufs.length, 2, "initial GL syncMeshes must create vbuf+ibuf");
            const [vbuf1, ibuf1] = glCounts.createdBufs;
            glCounts.createdBufs.length = 0;
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 12, gen: 1 }], tang1);
            assert.equal(glCounts.createdBufs.length, 1, "initial GL syncTangents3D must create tbuf");
            const tbuf1 = glCounts.createdBufs[0];
            glCounts.createdBufs.length = 0;
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 3, gen: 1 }], skinJ, skinW, pal, []);
            assert.equal(glCounts.createdBufs.length, 1, "initial GL syncSkins3D must create sbuf");
            const sbuf1 = glCounts.createdBufs[0];
            // (a) Same-vertCount in-place + reuse=1 preserves tbuf/sbuf with 0 deletes and 0 re-uploads.
            glCounts.bufWrites.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyF);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.deleted, 0, "WebGL2 in-place same-vertCount must preserve tbuf");
            assert.equal(sbuf1.deleted, 0, "WebGL2 in-place same-vertCount must preserve sbuf");
            assert.equal(glCounts.bufWrites.filter((w) => w.buf === tbuf1).length, 0, "WebGL2 reuse=1 must not re-upload tbuf");
            assert.equal(glCounts.bufWrites.filter((w) => w.buf === sbuf1).length, 0, "WebGL2 reuse=1 must not re-upload sbuf");
            // (b) Same-vertCount in-place + reuse=0 overwrites tbuf in-place with updated tangent floats.
            glCounts.bufWrites.length = 0;
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 12, gen: 1 }], tang2);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.deleted, 0, "WebGL2 reuse=0 same-vertCount must update tbuf in-place");
            assert.equal(sbuf1.deleted, 0, "WebGL2 tangent update must preserve sbuf");
            const glTWrites = glCounts.bufWrites.filter((w) => w.buf === tbuf1);
            assert.equal(glTWrites.length, 1, "WebGL2 reuse=0 must write fresh tangents");
            assert.equal(new Float32Array(glTWrites[0].bytes.buffer)[0], 2.0, "WebGL2 tbuf write must contain new tangent data");
            assert.equal(glCounts.bufWrites.filter((w) => w.buf === sbuf1).length, 0, "WebGL2 reuse=1 must still skip sbuf upload");
            // (c) Index-only growth (same gen & vertCount) preserves tbuf/sbuf across recreate.
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 3, idxOff: 0, idxCount: 6, flags: 3 }], v3, i6);
            assert.equal(vbuf1.deleted, 1, "WebGL2 index-only recreate must delete old vbuf");
            assert.equal(ibuf1.deleted, 1, "WebGL2 index-only recreate must delete old ibuf");
            assert.equal(tbuf1.deleted, 0, "WebGL2 index-only recreate must preserve tbuf");
            assert.equal(sbuf1.deleted, 0, "WebGL2 index-only recreate must preserve sbuf");
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyF);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 0, gen: (1 | 0x80000000) >>> 0 }], emptyU, emptyF, pal, []);
            assert.equal(tbuf1.deleted, 0, "WebGL2 post-recreate reuse=1 must keep tbuf alive");
            assert.equal(sbuf1.deleted, 0, "WebGL2 post-recreate reuse=1 must keep sbuf alive");
            // (d) Changed vertCount in-place (3 -> 2) immediately deletes tbuf & sbuf.
            r.syncMeshes([{ meshSlot: 1, gen: 1, vertOff: 0, vertCount: 2, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(tbuf1.deleted, 1, "WebGL2 changed vertCount must delete tbuf");
            assert.equal(sbuf1.deleted, 1, "WebGL2 changed vertCount must delete sbuf");
            // (e) Generation change (gen 1 -> 2, same vertCount) deletes new tbuf & sbuf.
            glCounts.createdBufs.length = 0;
            r.syncTangents3D(emptyF, [{ slot: 1, fOff: 0, fCount: 8, gen: 1 }], tangSmall);
            r.syncSkins3D([{ slot: 1, vOff: 0, vCount: 2, gen: 1 }], skinJ2, skinW2, pal, []);
            assert.equal(glCounts.createdBufs.length, 2, "WebGL2 must recreate tbuf+sbuf for 2-vert mesh");
            const [tbuf2, sbuf2] = glCounts.createdBufs;
            r.syncMeshes([{ meshSlot: 1, gen: 2, vertOff: 0, vertCount: 2, idxOff: 0, idxCount: 3, flags: 3 }], v3, i3);
            assert.equal(tbuf2.deleted, 1, "WebGL2 gen change must delete tbuf");
            assert.equal(sbuf2.deleted, 1, "WebGL2 gen change must delete sbuf");
          } finally {
            glCounts.recordBufs = false;
            glCounts.createdBufs.length = 0;
            glCounts.bufWrites.length = 0;
          }
        },
      });
      // PR E: WebGL2 aliased physSlot self-feedback guard blocks binding physSlot=1 color/depth textures during pass 2.
      {
        let rtPair = null;
        await runGl(e, null, {
          frame: (ex, sc, r) => {
            glCounts.trackFeedback = true;
            if (!rtPair) glCounts.createdTexs.length = 0;
            glCounts.pass2Texs.length = 0;
            glCounts.boundTex.clear();
            if (!rtPair) { glCounts.fboColor.clear(); glCounts.fboDepth.clear(); }
            try {
              const hdr = new Uint32Array(ex.memory.buffer, sc.hdr.p, 16);
              hdr.fill(0);
              hdr[4] = 4; hdr[5] = 6; hdr[9] = 0xff000000; hdr[10] = 800; hdr[11] = 600;
              const i2 = new Uint32Array(ex.memory.buffer, sc.i2.p, 6);
              i2.set([0, 1, 2, 0, 2, 3]);
              const ehdr = new Uint32Array(ex.memory.buffer, sc.ehdr.p, 16);
              ehdr.fill(0); ehdr[3] = 1; ehdr[4] = 2; ehdr[5] = 1;
              const rtd = new Uint32Array(ex.memory.buffer, sc.rtd.p, 16);
              rtd.set([
                1, 5, 64, 64, 0xff000000, 1, 1, 6,
                (17 | (1 << 8) | 0x30000) >>> 0, 7, 64, 64, 0xff000000, 1, 2, 8,
              ]);
              const d2x = new Uint32Array(ex.memory.buffer, sc.d2x.p, 8);
              d2x.set([0, 6, 5, 17 << 8, 0, 0, 64, 64]);
              const pfx = new Uint32Array(ex.memory.buffer, sc.pfx.p, 16);
              pfx.fill(0);
              pfx[0] = 0; pfx[1] = 5; pfx[2] = (17 | (6 << 16)) >>> 0; pfx[3] = 1 << 16;
              new Float32Array(ex.memory.buffer, sc.pfx.p, 16)[6] = 64;
              new Float32Array(ex.memory.buffer, sc.pfx.p, 16)[7] = 64;
              assert.ok(r.renderPrepared(ex, sc));
              if (!rtPair) {
                assert.equal(glCounts.createdTexs.length, 2, "GL aliased physSlot test must allocate 2 RT textures");
                rtPair = [glCounts.createdTexs[0], glCounts.createdTexs[1]];
              }
              const [rtColor, rtDepth] = rtPair;
              const leaked = glCounts.pass2Texs.filter((b) => glCounts.fboColor.get(b.fbo) === rtColor && (b.tex === rtColor || b.tex === rtDepth));
              assert.equal(leaked.length, 0, "WebGL2 aliased physSlot pass 2 must not bind physSlot=1 colorTex or depthTex");
            } finally {
              glCounts.trackFeedback = false;
              glCounts.pass2Texs.length = 0;
            }
          },
        });
      }
    }
  } finally {
    if (prevLoc) Object.defineProperty(globalThis, "location", prevLoc); else delete globalThis.location;
    if (prevHist) Object.defineProperty(globalThis, "history", prevHist); else delete globalThis.history;
    if (prevNav) Object.defineProperty(globalThis, "navigator", prevNav); else delete globalThis.navigator;
    if (prevWin) Object.defineProperty(globalThis, "window", prevWin); else delete globalThis.window;
  }
}
