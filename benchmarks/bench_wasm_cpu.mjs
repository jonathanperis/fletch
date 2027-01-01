// Zero-dependency Node V8 steady-state Wasm32 CPU frame timer for all 5 Fletch freestanding modules.
import fs from "node:fs";
import path from "node:path";
import assert from "node:assert/strict";
import { performance } from "node:perf_hooks";

const args = process.argv.slice(2);
let wasmDir = ".";
let frames = 50;
let warmup = 10;
for (let i = 0; i < args.length; i++) {
  if (args[i] === "--frames" && args[i + 1]) {
    const v = Number.parseInt(args[++i], 10);
    frames = Number.isInteger(v) && v >= 1 ? v : 50;
  }
  else if (args[i] === "--warmup" && args[i + 1]) {
    const v = Number.parseInt(args[++i], 10);
    warmup = Number.isInteger(v) && v >= 0 ? v : 10;
  }
  else if (!args[i].startsWith("-")) wasmDir = args[i];
}

const W = 1280;
const H = 720;

function instantiateZeroImport(filePath) {
  const bytes = fs.readFileSync(filePath);
  const mod = new WebAssembly.Module(bytes);
  const imports = WebAssembly.Module.imports(mod);
  assert.equal(imports.length, 0, `${path.basename(filePath)}: expected 0 imports, got ${imports.length}`);
  const inst = new WebAssembly.Instance(mod, {});
  const e = inst.exports;
  if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
  const must = (n) => {
    const p = e.blood_alloc(n, 16) >>> 0;
    assert.ok(p, `${path.basename(filePath)}: blood_alloc(${n}) failed`);
    return { p, n };
  };
  const freeAll = (bufs) => {
    for (const b of bufs) e.blood_free(b.p, b.n);
  };
  return { e, bytes: bytes.length, must, freeAll };
}

function summarize(name, bytes, cold0Ms, samplesMs, warmTexBytes) {
  if (samplesMs.length === 0) {
    console.log(`${name.padEnd(22)} raw=${String(bytes).padStart(9)} B  cold0=${cold0Ms.toFixed(2).padStart(6)}ms  samples=0  warmTexBytes=${warmTexBytes}`);
    return;
  }
  const sorted = samplesMs.slice().sort((a, b) => a - b);
  const mid = Math.floor(sorted.length * 0.5);
  const med = sorted.length % 2 === 1 ? sorted[mid] : (sorted[mid - 1] + sorted[mid]) * 0.5;
  const p95 = sorted[Math.floor((sorted.length - 1) * 0.95)];
  const avg = samplesMs.reduce((s, x) => s + x, 0) / samplesMs.length;
  const fps = med > 0 ? 1000 / med : 0;
  console.log(
    `${name.padEnd(22)} raw=${String(bytes).padStart(9)} B  cold0=${cold0Ms.toFixed(2).padStart(6)}ms  med=${med.toFixed(3).padStart(7)}ms  avg=${avg.toFixed(3).padStart(7)}ms  p95=${p95.toFixed(3).padStart(7)}ms  cpu_fps=${fps.toFixed(0).padStart(5)}  warmTexBytes=${warmTexBytes}`,
  );
}

function measure(name, bytes, runFn, hdrPtr, memory, warmupCount, frameCount, beforeWarmFn) {
  const tCold0 = performance.now();
  assert.equal(runFn(0) >>> 0, 1, `${name}: cold frame 0 failed`);
  const cold0Ms = performance.now() - tCold0;
  if (beforeWarmFn) beforeWarmFn();
  for (let i = 0; i < warmupCount; i++) {
    assert.equal(runFn(i + 1) >>> 0, 1, `${name}: warmup frame ${i} failed`);
  }
  const warmTexBytes = hdrPtr ? new Uint32Array(memory.buffer, hdrPtr, 16)[8] : 0;
  const samples = [];
  for (let i = 0; i < frameCount; i++) {
    const t0 = performance.now();
    assert.equal(runFn(warmupCount + 1 + i) >>> 0, 1, `${name}: frame ${i} failed`);
    samples.push(performance.now() - t0);
  }
  summarize(name, bytes, cold0Ms, samples, warmTexBytes);
}

// 1. nebula_drift_web
{
  const p = path.join(wasmDir, "nebula_drift_web.wasm");
  if (fs.existsSync(p)) {
    const { e, bytes, must, freeAll } = instantiateZeroImport(p);
    const st = must(e.nebula_web_state_bytes() >>> 0), inp = must(32);
    e.nebula_web_init(42, st.p);
    const bufs = [st, inp];
    const m = (n) => { const b = must(n); bufs.push(b); return b; };
    const v3 = m(65536 * 36), i3 = m(196608 * 4), d3 = m(512 * 16), u3 = m(512 * 400);
    const v2 = m(8192 * 20), i2 = m(24576 * 4), d2 = m(128 * 16), td = m(64 * 16), tp = m(4194304), hdr = m(64);
    const sd3 = m(256 * 32), d3x = m(512 * 32), inst = m(512 * 80), d2x = m(128 * 32);
    const rtd = m(16 * 32), pfx = m(24 * 64), env = m(144), sky = m(192), ehdr = m(64);
    if (typeof e.nebula_web_frame_v2 === "function") {
      const ext3d = m(960);
      measure(
        "nebula_drift_web_v2", bytes,
        () => e.nebula_web_frame_v2(
          st.p, inp.p, 0.016, W, H, 1,
          v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
          v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
          sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
          env.p, sky.p, ehdr.p, ext3d.p,
        ),
        hdr.p, e.memory, warmup, frames,
        () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
      );
    } else {
      measure(
        "nebula_drift_web", bytes,
        () => e.nebula_web_frame(
          st.p, inp.p, 0.016, W, H,
          v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
          v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
          sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
          env.p, sky.p, ehdr.p,
        ),
        hdr.p, e.memory, warmup, frames, null,
      );
    }
    freeAll(bufs);
  }
}

// 2. collision_arena_web
{
  const p = path.join(wasmDir, "collision_arena_web.wasm");
  if (fs.existsSync(p)) {
    const { e, bytes, must, freeAll } = instantiateZeroImport(p);
    const st = must(e.arena_web_state_bytes() >>> 0), inp = must(32);
    e.arena_web_init(42, st.p);
    const bufs = [st, inp];
    const m = (n) => { const b = must(n); bufs.push(b); return b; };
    const v3 = m(65536 * 36), i3 = m(196608 * 4), d3 = m(512 * 16), u3 = m(512 * 400);
    const v2 = m(8192 * 20), i2 = m(24576 * 4), d2 = m(128 * 16), td = m(64 * 16), tp = m(4194304), hdr = m(64);
    const sd3 = m(256 * 32), d3x = m(512 * 32), inst = m(512 * 80), d2x = m(128 * 32);
    const rtd = m(16 * 32), pfx = m(24 * 64), env = m(144), sky = m(192), ehdr = m(64), ext3d = m(960);
    measure(
      "collision_arena_web", bytes,
      () => e.arena_web_frame(
        st.p, inp.p, 0.016, W, H, 0.48, 0.20, 0.0,
        v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
        v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
        sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
        env.p, sky.p, ehdr.p, ext3d.p,
      ),
      hdr.p, e.memory, Math.max(warmup, 12), frames,
      () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
    );
    freeAll(bufs);
  }
}

// 3. terra_bot_web (v2 HDR diorama)
{
  const p = path.join(wasmDir, "terra_bot_web.wasm");
  if (fs.existsSync(p)) {
    const { e, bytes, must, freeAll } = instantiateZeroImport(p);
    const st = must(e.terra_web_state_bytes() >>> 0), inp = must(32);
    e.terra_web_init(42, st.p);
    const bufs = [st, inp];
    const m = (n) => { const b = must(n); bufs.push(b); return b; };
    const v3 = m(65536 * 36), i3 = m(196608 * 4), d3 = m(512 * 16), u3 = m(512 * 400);
    const v2 = m(8192 * 20), i2 = m(24576 * 4), d2 = m(128 * 16), td = m(64 * 16), tp = m(4194304), hdr = m(64);
    const sd3 = m(256 * 32), d3x = m(512 * 32), inst = m(512 * 80), d2x = m(128 * 32);
    const rtd = m(16 * 32), pfx = m(24 * 64), env = m(144), sky = m(192), ehdr = m(64), ext3d = m(960);
    measure(
      "terra_bot_web_v2", bytes,
      () => e.terra_web_frame_v2(
        st.p, inp.p, 0.016, W, H, 0.0, 0.0, 1.0, 0,
        v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
        v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
        sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
        env.p, sky.p, ehdr.p, ext3d.p,
      ),
      hdr.p, e.memory, warmup, frames,
      () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
    );
    if (typeof e.terra_web_session_create === "function" && typeof e.terra_web_session_frame_v2 === "function") {
      new Uint32Array(e.memory.buffer, inp.p, 8).fill(0);
      e.terra_web_init(42, st.p);
      const sess = e.terra_web_session_create(42, W, H);
      assert.ok(sess !== 0n && sess !== 0, "terra_bot_session_v2: create failed");
      measure(
        "terra_bot_session_v2", bytes,
        () => e.terra_web_session_frame_v2(
          sess, st.p, inp.p, 0.016, W, H, 0.0, 0.0, 1.0, 0,
          v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
          v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
          sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
          env.p, sky.p, ehdr.p, ext3d.p,
        ),
        hdr.p, e.memory, warmup, frames,
        () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
      );
      if (typeof e.terra_web_session_destroy === "function") e.terra_web_session_destroy(sess);
    }
    freeAll(bufs);
  }
}

// 4. fletch_web diorama showcase
{
  const p = path.join(wasmDir, "fletch_web.wasm");
  if (fs.existsSync(p)) {
    const { e, bytes, must, freeAll } = instantiateZeroImport(p);
    const bufs = [];
    const m = (n) => { const b = must(n); bufs.push(b); return b; };
    const v3 = m(65536 * 36), i3 = m(196608 * 4), d3 = m(512 * 16), u3 = m(512 * 400);
    const v2 = m(8192 * 20), i2 = m(24576 * 4), d2 = m(128 * 16), td = m(64 * 16), tp = m(4194304), hdr = m(64);
    const sd3 = m(256 * 32), d3x = m(512 * 32), inst = m(512 * 80), d2x = m(128 * 32);
    const rtd = m(16 * 32), pfx = m(24 * 64), env = m(144), sky = m(192), ehdr = m(64);
    const ext3 = m(960), cdesc = m(16 * 40), cdraw = m(32 * 1552), csrc = m(262144);
    const c2desc = m(8 * 32), c2draw = m(8 * 368), c2src = m(65536);
    const v3t = m(65536 * 16), tmd = m(8 * 16), tmt = m(65536 * 16), tc = m(16);
    measure(
      "fletch_web_diorama", bytes,
      (fi) => e.fletch_web_build_showcase_frame(
        W, H, 1.5 + fi * 0.016, 0.45, 0.21, 9.4, fi === 0 ? 0 : (0x80000000 >>> 0),
        v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
        v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
        sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
        env.p, sky.p, ehdr.p,
        ext3.p, cdesc.p, 16, cdraw.p, 32, csrc.p, 262144,
        c2desc.p, 8, c2draw.p, 8, c2src.p, 65536,
        v3t.p, 65536 * 4, tmd.p, 8 * 4, tmt.p, 65536 * 4, tc.p, 4,
      ),
      hdr.p, e.memory, warmup, frames, null,
    );
    freeAll(bufs);
  }
}

// 5. lantern_hollow_web
{
  const p = path.join(wasmDir, "lantern_hollow_web.wasm");
  if (fs.existsSync(p)) {
    const { e, bytes, must, freeAll } = instantiateZeroImport(p);
    const st = must(e.lantern_web_state_bytes() >>> 0), inp = must(32);
    e.lantern_web_init(42, st.p);
    const bufs = [st, inp];
    const m = (n) => { const b = must(n); bufs.push(b); return b; };
    const v3 = m(65536 * 36), i3 = m(196608 * 4), d3 = m(512 * 16), u3 = m(512 * 400);
    const v2 = m(8192 * 20), i2 = m(24576 * 4), d2 = m(128 * 16), td = m(64 * 16), tp = m(4194304), hdr = m(64);
    const sd3 = m(256 * 32), d3x = m(512 * 32), inst = m(512 * 80), d2x = m(128 * 32);
    const rtd = m(16 * 32), pfx = m(24 * 64), env = m(144), sky = m(192), ehdr = m(64);
    const c2desc = m(16 * 32), c2draw = m(32 * 368), c2src = m(131072);
    measure(
      "lantern_hollow_web", bytes,
      () => e.lantern_web_frame(
        st.p, inp.p, 1 / 60, W, H,
        v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
        v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
        sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
        env.p, sky.p, ehdr.p,
        c2desc.p, 16, c2draw.p, 32, c2src.p, 131072,
      ),
      hdr.p, e.memory, warmup, frames,
      () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
    );
    if (typeof e.lantern_web_session_create === "function" && typeof e.lantern_web_session_frame === "function") {
      new Uint32Array(e.memory.buffer, inp.p, 8).fill(0);
      e.lantern_web_init(42, st.p);
      const sess = e.lantern_web_session_create(42, W, H);
      assert.ok(sess !== 0n && sess !== 0, "lantern_hollow_session: create failed");
      measure(
        "lantern_hollow_session", bytes,
        () => e.lantern_web_session_frame(
          sess, st.p, inp.p, 1 / 60, W, H,
          v3.p, 65536, i3.p, 196608, d3.p, 512, u3.p, 512,
          v2.p, 8192, i2.p, 24576, d2.p, 128, td.p, 64, tp.p, 4194304, hdr.p,
          sd3.p, 256, d3x.p, 512, inst.p, 512, d2x.p, 128, rtd.p, 16, pfx.p, 24,
          env.p, sky.p, ehdr.p,
          c2desc.p, 16, c2draw.p, 32, c2src.p, 131072,
        ),
        hdr.p, e.memory, warmup, frames,
        () => { new Uint32Array(e.memory.buffer, inp.p, 1)[0] = 0x80000000 >>> 0; },
      );
      if (typeof e.lantern_web_session_destroy === "function") e.lantern_web_session_destroy(sess);
    }
    freeAll(bufs);
  }
}
