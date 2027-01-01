// Zero-dependency Node v26 CDP browser verifier for fletch_web & nebula_drift_web in headless Chrome.
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import zlib from "node:zlib";
import { spawn } from "node:child_process";

const args = process.argv.slice(2);
if (args.length < 1) {
  console.error("usage: node verify_browser.mjs <fletch_web.wasm> [--nebula <nebula_drift_web.wasm>] [--terra <terra_bot_web.wasm>] [--arena <collision_arena_web.wasm>] [--lantern <lantern_hollow_web.wasm>] [--ci-software] [out-dir]");
  process.exit(2);
}

const wasmPath = path.resolve(args[0]);
let nebulaPath = null;
let terraPath = null;
let arenaPath = null;
let lanternPath = null;
let ciSoftware = false;
let outDir = "/tmp";
for (let i = 1; i < args.length; i++) {
  if (args[i] === "--nebula" && args[i + 1]) nebulaPath = path.resolve(args[++i]);
  else if (args[i] === "--terra" && args[i + 1]) terraPath = path.resolve(args[++i]);
  else if (args[i] === "--arena" && args[i + 1]) arenaPath = path.resolve(args[++i]);
  else if (args[i] === "--lantern" && args[i + 1]) lanternPath = path.resolve(args[++i]);
  else if (args[i] === "--ci-software") ciSoftware = true;
  else outDir = path.resolve(args[i]);
}
fs.mkdirSync(outDir, { recursive: true });

const webDir = path.dirname(fileURLToPath(import.meta.url));
const chromeCandidates = [
  process.env.CHROME_PATH,
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  "/usr/bin/google-chrome",
  "/usr/bin/chromium",
  "/usr/bin/chromium-browser",
].filter(Boolean);
const chromePath = chromeCandidates.find((p) => fs.existsSync(p));
if (!chromePath) {
  console.error("Chrome/Chromium binary not found");
  process.exit(1);
}

const mime = { ".html": "text/html", ".mjs": "text/javascript", ".wasm": "application/wasm", ".js": "text/javascript" };
const server = http.createServer((req, res) => {
  const urlPath = (req.url || "/").split("?")[0];
  if (urlPath === "/favicon.ico") { res.writeHead(204); res.end(); return; }
  let filePath = null;
  if (urlPath === "/fletch_web.wasm") filePath = wasmPath;
  else if (urlPath === "/nebula_drift_web.wasm" && nebulaPath) filePath = nebulaPath;
  else if (urlPath === "/terra_bot_web.wasm" && terraPath) filePath = terraPath;
  else if (urlPath === "/collision_arena_web.wasm" && arenaPath) filePath = arenaPath;
  else if (urlPath === "/lantern_hollow_web.wasm" && lanternPath) filePath = lanternPath;
  else {
    const resolvedWebDir = fs.realpathSync(path.resolve(webDir));
    const candidate = path.resolve(resolvedWebDir, urlPath === "/" ? "index.html" : urlPath.replace(/^\/+/, ""));
    if (!candidate.startsWith(resolvedWebDir + path.sep)) {
      res.writeHead(403);
      res.end("forbidden");
      return;
    }
    let realCandidate;
    try {
      const st = fs.statSync(candidate);
      if (!st.isFile()) { res.writeHead(404); res.end("not found"); return; }
      realCandidate = fs.realpathSync(candidate);
    } catch {
      res.writeHead(404); res.end("not found"); return;
    }
    if (!realCandidate.startsWith(resolvedWebDir + path.sep)) {
      res.writeHead(403);
      res.end("forbidden");
      return;
    }
    filePath = realCandidate;
  }
  if (!filePath || !fs.existsSync(filePath)) { res.writeHead(404); res.end("not found"); return; }
  res.writeHead(200, { "content-type": mime[path.extname(filePath)] || "application/octet-stream" });
  fs.createReadStream(filePath).pipe(res);
});
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const port = server.address().port;

function decodePngRgba(pngBuf) {
  let off = 8, w = 0, h = 0, colorType = 6, idat = [];
  while (off + 8 <= pngBuf.length) {
    const len = pngBuf.readUInt32BE(off);
    const type = pngBuf.toString("ascii", off + 4, off + 8);
    if (type === "IHDR") { w = pngBuf.readUInt32BE(off + 8); h = pngBuf.readUInt32BE(off + 12); colorType = pngBuf[off + 17]; }
    else if (type === "IDAT") idat.push(pngBuf.subarray(off + 8, off + 8 + len));
    else if (type === "IEND") break;
    off += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const bpp = colorType === 2 ? 3 : 4, stride = w * bpp, recon = Buffer.alloc(w * h * bpp);
  const paeth = (a, b, c) => {
    const p = a + b - c;
    const pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
    return (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
  };
  for (let y = 0; y < h; y++) {
    const f = raw[y * (stride + 1)], row = y * stride, prev = (y - 1) * stride;
    for (let x = 0; x < stride; x++) {
      const s = raw[y * (stride + 1) + 1 + x];
      const a = x >= bpp ? recon[row + x - bpp] : 0;
      const b = y > 0 ? recon[prev + x] : 0;
      const c = (x >= bpp && y > 0) ? recon[prev + x - bpp] : 0;
      recon[row + x] = (f === 0 ? s : f === 1 ? s + a : f === 2 ? s + b : f === 3 ? s + ((a + b) >> 1) : s + paeth(a, b, c)) & 255;
    }
  }
  return { w, h, stride, bpp, recon };
}

function countCenterColorBuckets(pngBuf) {
  const { w, h, stride, bpp, recon } = decodePngRgba(pngBuf);
  const buckets = new Set();
  for (let y = Math.floor(h * 0.25); y < Math.floor(h * 0.75); y += 2) {
    for (let x = Math.floor(w * 0.25); x < Math.floor(w * 0.75); x += 2) {
      const i = y * stride + x * bpp;
      buckets.add(`${recon[i] >> 4},${recon[i + 1] >> 4},${recon[i + 2] >> 4}`);
    }
  }
  return { w, h, buckets: buckets.size };
}

function countPngDiffPx(pngA, pngB, tol = 2) {
  const a = decodePngRgba(pngA);
  const b = decodePngRgba(pngB);
  if (a.w !== b.w || a.h !== b.h) throw new Error(`PNG dimension mismatch: ${a.w}x${a.h} vs ${b.w}x${b.h}`);
  const totalPx = a.w * a.h;
  let diff = 0;
  for (let px = 0; px < totalPx; px++) {
    const ia = px * a.bpp, ib = px * b.bpp;
    if (Math.abs(a.recon[ia] - b.recon[ib]) > tol ||
        Math.abs(a.recon[ia + 1] - b.recon[ib + 1]) > tol ||
        Math.abs(a.recon[ia + 2] - b.recon[ib + 2]) > tol) diff += 1;
  }
  return diff;
}

function computePngMae(pngA, pngB) {
  const a = decodePngRgba(pngA);
  const b = decodePngRgba(pngB);
  if (a.w !== b.w || a.h !== b.h) throw new Error(`PNG parity dimension mismatch: ${a.w}x${a.h} vs ${b.w}x${b.h}`);
  const totalPx = a.w * a.h;
  let sum = 0;
  for (let px = 0; px < totalPx; px++) {
    const ia = px * a.bpp, ib = px * b.bpp;
    sum += Math.abs(a.recon[ia] - b.recon[ib]) +
           Math.abs(a.recon[ia + 1] - b.recon[ib + 1]) +
           Math.abs(a.recon[ia + 2] - b.recon[ib + 2]);
  }
  return sum / (totalPx * 3);
}

async function waitForPort(url) {
  for (let i = 0; i < 60; i++) {
    try { const r = await fetch(url); if (r.ok) return await r.json(); } catch {}
    await new Promise((r) => setTimeout(r, 150));
  }
  throw new Error("Chrome DevTools endpoint timeout");
}

function makeCdp(wsUrl) {
  const ws = new WebSocket(wsUrl);
  let seq = 0;
  const pending = new Map();
  const eventWaiters = new Map();
  const issues = [];
  ws.addEventListener("message", (ev) => {
    const msg = JSON.parse(String(ev.data));
    if (msg.id && pending.has(msg.id)) {
      const { resolve, reject } = pending.get(msg.id);
      pending.delete(msg.id);
      if (msg.error) reject(new Error(msg.error.message));
      else resolve(msg.result);
    } else if (msg.method && eventWaiters.has(msg.method)) {
      const waiters = eventWaiters.get(msg.method);
      eventWaiters.delete(msg.method);
      for (const w of waiters) w(msg.params);
    }
    if (msg.method === "Runtime.exceptionThrown") {
      issues.push(`exception: ${msg.params.exceptionDetails.text}`);
    } else if (msg.method === "Runtime.consoleAPICalled" && (msg.params.type === "error" || msg.params.type === "warning")) {
      issues.push(`console.${msg.params.type}: ${msg.params.args.map((a) => a.value ?? a.description).join(" ")}`);
    } else if (msg.method === "Log.entryAdded" && (msg.params.entry.level === "error" || msg.params.entry.level === "warning")) {
      issues.push(`log.${msg.params.entry.level}: ${msg.params.entry.text}`);
    }
  });
  const open = new Promise((res, rej) => { ws.addEventListener("open", res); ws.addEventListener("error", rej); });
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    const id = ++seq;
    pending.set(id, { resolve, reject });
    ws.send(JSON.stringify({ id, method, params }));
  });
  const onceEvent = (method, timeoutMs = ciSoftware ? 90000 : 10000) => new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error(`timed out waiting for CDP event ${method}`)), timeoutMs);
    const list = eventWaiters.get(method) || [];
    list.push((params) => { clearTimeout(timer); resolve(params); });
    eventWaiters.set(method, list);
  });
  return { open, send, onceEvent, issues, close: () => ws.close() };
}

const userDataDir = fs.mkdtempSync(path.join(os.tmpdir(), "fletch-chrome-"));
const chromeArgs = [
  "--headless=new",
  "--no-sandbox",
  "--disable-gpu-sandbox",
  "--enable-unsafe-webgpu",
  "--autoplay-policy=no-user-gesture-required",
  ...(process.platform === "darwin" ? ["--use-angle=metal"] : []),
  ...(ciSoftware && process.platform === "linux" ? ["--use-gl=angle", "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--mute-audio"] : []),
  "--ignore-gpu-blocklist",
  "--remote-debugging-port=0",
  `--user-data-dir=${userDataDir}`,
  "about:blank",
];
let chrome = null;
let dbgPort = 0;
try {
chrome = spawn(chromePath, chromeArgs, { stdio: ["ignore", "pipe", "pipe"] });
await new Promise((resolve, reject) => {
  const timer = setTimeout(() => reject(new Error("timed out reading Chrome debug port")), 30000);
  const onData = (buf) => {
    const m = /DevTools listening on ws:\/\/127\.0\.0\.1:(\d+)\//.exec(String(buf));
    if (m) { dbgPort = Number(m[1]); clearTimeout(timer); resolve(); }
  };
  chrome.stderr.on("data", onData);
  chrome.stdout.on("data", onData);
});

async function runCase(label, query, outName, sendKeys = false, minBuckets = 4, terraFlow = false, viewportW = 800, viewportH = 600) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: viewportW, height: viewportH, deviceScaleFactor: 1, mobile: false });
  const qp = new URLSearchParams(query);
  const expectedMode = qp.get("mode") || "demo";
  const expectedBackend = qp.get("backend") || "auto";
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?${query}` });
  await loaded;
  await cdp.send("Page.bringToFront");
  await cdp.send("Emulation.setFocusEmulationEnabled", { enabled: true });

  const minInitFrames = ciSoftware ? 2 : 4;
  const initTries = ciSoftware ? 200 : 60;
  let st = null;
  for (let i = 0; i < initTries; i++) {
    const r = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    st = r.result.value;
    if (st && st.error) throw new Error(`${label}: ${st.error}`);
    if (st && st.ready && st.mode === expectedMode && st.preferredBackend === expectedBackend && st.frames >= minInitFrames) break;
    await new Promise((r) => setTimeout(r, 150));
  }
  if (!st || !st.ready || st.mode !== expectedMode || st.preferredBackend !== expectedBackend || st.frames < minInitFrames) {
    throw new Error(`${label}: timed out waiting for ready status matching ${expectedMode}/${expectedBackend} frames>=${minInitFrames} (got ${st ? `${st.mode}/${st.preferredBackend} frames=${st.frames}` : "null"})`);
  }
  if (expectedBackend !== "auto" && st.backend !== expectedBackend) {
    throw new Error(`${label}: expected backend=${expectedBackend}, got actual=${st.backend}`);
  }
  const readKeyDiag = async () => {
    const r = await cdp.send("Runtime.evaluate", {
      expression: "({ hasFocus: document.hasFocus(), vis: document.visibilityState, keys: (window.__fletchCdpKeys || []).slice(-12) })",
      returnByValue: true,
    });
    return r.result.value || { hasFocus: false, vis: "unknown", keys: [] };
  };
  const dispatchKeys = async (keys) => {
    const focusRes = await cdp.send("Runtime.evaluate", {
      expression: `(() => {
        if (!window.__fletchCdpKeyListener) {
          window.__fletchCdpKeys = [];
          window.__fletchCdpKeyListener = (ev) => { window.__fletchCdpKeys.push(ev.type + ":" + ev.code); };
          window.addEventListener("keydown", window.__fletchCdpKeyListener, true);
          window.addEventListener("keyup", window.__fletchCdpKeyListener, true);
        }
        window.focus();
        return document.hasFocus();
      })()`,
      returnByValue: true,
    });
    if (!focusRes.result.value) {
      await cdp.send("Input.dispatchMouseEvent", { type: "mousePressed", x: 4, y: 4, button: "left", clickCount: 1 });
      await cdp.send("Input.dispatchMouseEvent", { type: "mouseReleased", x: 4, y: 4, button: "left", clickCount: 1 });
    }
    const mapKey = (code) => {
      if (code.startsWith("Key")) { const ch = code.slice(3); return { key: ch.toLowerCase(), vk: ch.charCodeAt(0) }; }
      if (code.startsWith("Digit")) { const ch = code.slice(5); return { key: ch, vk: ch.charCodeAt(0) }; }
      if (code === "Space") return { key: " ", vk: 32 };
      if (code === "Enter") return { key: "Enter", vk: 13 };
      if (code === "Escape") return { key: "Escape", vk: 27 };
      if (code === "ArrowLeft") return { key: "ArrowLeft", vk: 37 };
      if (code === "ArrowUp") return { key: "ArrowUp", vk: 38 };
      if (code === "ArrowRight") return { key: "ArrowRight", vk: 39 };
      if (code === "ArrowDown") return { key: "ArrowDown", vk: 40 };
      return { key: code, vk: 0 };
    };
    for (const code of keys) {
      const { key, vk } = mapKey(code);
      await cdp.send("Input.dispatchKeyEvent", { type: "rawKeyDown", code, key, windowsVirtualKeyCode: vk, nativeVirtualKeyCode: vk });
      await new Promise((r) => setTimeout(r, 100));
      await cdp.send("Input.dispatchKeyEvent", { type: "keyUp", code, key, windowsVirtualKeyCode: vk, nativeVirtualKeyCode: vk });
    }
    const postKeySt = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    st = postKeySt.result.value;
    const targetFrames = st.frames + (ciSoftware ? 2 : 3);
    const waitTries = ciSoftware ? 300 : 40;
    for (let i = 0; i < waitTries; i++) {
      const r = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
      st = r.result.value;
      if (st.frames >= targetFrames) break;
      await new Promise((r) => setTimeout(r, 100));
    }
  };
  let pngBuf = null;
  let extraNote = "";
  if (terraFlow) {
    // Capture shadows-ON screenshot BEFORE sending KeyH so PCF shadows are visually verified (B06).
    if (st.camMode !== 0 || st.dspPreset !== 1) {
      throw new Error(`${label}: expected initial cam=0 dsp=1 (shadows ON), got cam=${st.camMode} dsp=${st.dspPreset}`);
    }
    const shotOn = await cdp.send("Page.captureScreenshot", { format: "png" });
    pngBuf = Buffer.from(shotOn.data, "base64");
    const beforeFrames = st.frames;
    await dispatchKeys(["KeyW", "KeyC", "KeyH"]);
    if (st.camMode !== 1 || st.dspPreset !== 0) {
      const diag = await readKeyDiag();
      throw new Error(`${label}: KeyC/KeyH did not advance cam/shd (${st.camMode}/${st.dspPreset}) frames=${beforeFrames}->${st.frames} focus=${diag.hasFocus} vis=${diag.vis} keys=${JSON.stringify(diag.keys)}`);
    }
    const shotOff = await cdp.send("Page.captureScreenshot", { format: "png" });
    const diffPx = countPngDiffPx(pngBuf, Buffer.from(shotOff.data, "base64"), 3);
    if (diffPx < 1000) throw new Error(`${label}: expected visual diff after KeyW/KeyC/KeyH, got ${diffPx} px`);
    const beforeResetFrames = st.frames;
    await dispatchKeys(["KeyR"]);
    if (st.camMode !== 0 || st.dspPreset !== 1) {
      const diag = await readKeyDiag();
      throw new Error(`${label}: KeyR did not reset cam=0 dsp=1 (got ${st.camMode}/${st.dspPreset}) frames=${beforeResetFrames}->${st.frames} focus=${diag.hasFocus} vis=${diag.vis} keys=${JSON.stringify(diag.keys)}`);
    }
    extraNote = ` toggleDiff=${diffPx} reset=ok`;
  } else if (sendKeys) {
    const beforeCam = st.camMode;
    const beforeDsp = st.dspPreset;
    const beforeFrames = st.frames;
    const keys = Array.isArray(sendKeys) ? sendKeys : ["KeyD", "KeyC", "KeyF"];
    await dispatchKeys(keys);
    if (st.camMode === beforeCam || st.dspPreset === beforeDsp) {
      const diag = await readKeyDiag();
      throw new Error(`${label}: CDP key input did not advance cam/dsp (${beforeCam}->${st.camMode}, ${beforeDsp}->${st.dspPreset}) frames=${beforeFrames}->${st.frames} focus=${diag.hasFocus} vis=${diag.vis} keys=${JSON.stringify(diag.keys)}`);
    }
  }
  if (ciSoftware && !pngBuf) {
    await cdp.send("Runtime.evaluate", { expression: "window.requestAnimationFrame = () => 0;", returnByValue: true }).catch(() => {});
  }
  if (!pngBuf) {
    const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
    pngBuf = Buffer.from(shot.data, "base64");
  }
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < minBuckets) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${st.backend} frames=${st.frames} cam=${st.camMode} dsp=${st.dspPreset} size=${stats.w}x${stats.h} centerColorBuckets=${stats.buckets}${extraNote} png=${outPng}`);
}

async function runAudioWorkletCase() {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  let readySt = null;
  for (let i = 0; i < 60; i++) {
    const rs = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    readySt = rs.result.value;
    if (readySt && readySt.error) throw new Error(`audio-worklet page error: ${readySt.error}`);
    if (readySt && readySt.ready && readySt.mode === "demo" && readySt.preferredBackend === "canvas2d") break;
    await new Promise((r) => setTimeout(r, 100));
  }
  if (!readySt || !readySt.ready || readySt.mode !== "demo") throw new Error("audio-worklet: timed out waiting for demo page ready");
  const hasNebula = Boolean(nebulaPath);
  const hasTerra = Boolean(terraPath);
  const expr = `(async () => {
    const hasNebula = ${hasNebula};
    const hasTerra = ${hasTerra};
    const wasmFile = hasNebula ? "./nebula_drift_web.wasm" : "./terra_bot_web.wasm";
    const stateFn = hasNebula ? "nebula_web_state_bytes" : "terra_web_state_bytes";
    const initFn = hasNebula ? "nebula_web_init" : "terra_web_init";
    const mixFn = hasNebula ? "nebula_web_mix_audio" : "terra_web_mix_audio";
    const res = await fetch(wasmFile);
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const stateBytes = e[stateFn]() >>> 0;
    const statePtr = e.blood_alloc(stateBytes, 16) >>> 0;
    if (!statePtr) throw new Error("blood_alloc failed for state");
    const frames = 4096;
    const floats = frames * 2;
    const pcmBytes = floats * 4;
    const pcmPtr = e.blood_alloc(pcmBytes, 16) >>> 0;
    if (!pcmPtr) { e.blood_free(statePtr, stateBytes); throw new Error("blood_alloc failed for pcm"); }
    let left, right, srcPeak = 0;
    try {
      e[initFn](42, statePtr);
      e[mixFn](statePtr, 48000, pcmPtr, floats);
      const pcm = new Float32Array(e.memory.buffer, pcmPtr, floats);
      left = new Float32Array(frames);
      right = new Float32Array(frames);
      for (let i = 0; i < frames; i++) {
        const l = pcm[i * 2];
        const r = pcm[i * 2 + 1];
        left[i] = l;
        right[i] = r;
        const a = Math.max(Math.abs(l), Math.abs(r));
        if (a > srcPeak) srcPeak = a;
      }
    } finally {
      e.blood_free(pcmPtr, pcmBytes);
      e.blood_free(statePtr, stateBytes);
    }
    const ctx = new OfflineAudioContext(2, frames, 48000);
    await ctx.audioWorklet.addModule("./audio_worklet.js");
    const node = new AudioWorkletNode(ctx, "fletch-audio-processor", {
      numberOfInputs: 0,
      numberOfOutputs: 1,
      outputChannelCount: [2],
    });
    let procErr = null;
    node.onprocessorerror = (ev) => { procErr = String(ev?.message || "processorerror"); };
    node.connect(ctx.destination);
    let needCount = 0;
    const queued = await new Promise((resolve, reject) => {
      const timer = setTimeout(() => reject(new Error("audio-worklet ack timeout")), 5000);
      node.port.onmessage = (ev) => {
        if (ev.data && ev.data.type === "need") needCount += 1;
        if (ev.data && ev.data.type === "ack") { clearTimeout(timer); resolve(ev.data.queued); }
      };
      node.port.postMessage({ type: "push", left, right, ack: true }, [left.buffer, right.buffer]);
    });
    node.port.postMessage({ type: "nack" });
    const rendered = await ctx.startRendering();
    node.port.postMessage({ type: "stop" });
    node.disconnect();
    if (procErr) throw new Error("audio-worklet processorerror: " + procErr);
    let peak = 0;
    const ol = rendered.getChannelData(0);
    const or = rendered.getChannelData(1);
    for (let i = 0; i < ol.length; i++) {
      const a = Math.max(Math.abs(ol[i]), Math.abs(or[i]));
      if (a > peak) peak = a;
    }
    const { mountNebulaWeb, mountTerraWeb, mountCollisionArenaWeb } = await import("./demos.mjs");
    let nebulaStarted = true;
    let terraStarted = true;
    let arenaStarted = true;
    if (hasNebula) {
      const offCanvas = document.createElement("canvas");
      offCanvas.width = 160; offCanvas.height = 120;
      const nm = await mountNebulaWeb({ wasmUrl: "./nebula_drift_web.wasm", canvas: offCanvas, width: 160, height: 120, preferredBackend: "webgl2" });
      nebulaStarted = await Promise.race([
        nm.startAudioStream(48000),
        new Promise((_, reject) => setTimeout(() => reject(new Error("mountNebulaWeb.startAudioStream timeout")), 5000)),
      ]);
      nm.stopAudioStream();
      nm.dispose();
    }
    if (hasTerra) {
      const offCanvasT = document.createElement("canvas");
      offCanvasT.width = 160; offCanvasT.height = 120;
      const tm = await mountTerraWeb({ wasmUrl: "./terra_bot_web.wasm", canvas: offCanvasT, width: 160, height: 120, preferredBackend: "webgl2" });
      terraStarted = await Promise.race([
        tm.startAudioStream(48000),
        new Promise((_, reject) => setTimeout(() => reject(new Error("mountTerraWeb.startAudioStream timeout")), 5000)),
      ]);
      tm.stopAudioStream();
      tm.dispose();
    }
    if (${arenaPath ? "true" : "false"}) {
      const offCanvasA = document.createElement("canvas");
      offCanvasA.width = 160; offCanvasA.height = 120;
      const am = await mountCollisionArenaWeb({ wasmUrl: "./collision_arena_web.wasm", canvas: offCanvasA, width: 160, height: 120, preferredBackend: "webgl2" });
      arenaStarted = await Promise.race([
        am.startAudioStream(48000),
        new Promise((_, reject) => setTimeout(() => reject(new Error("mountCollisionArenaWeb.startAudioStream timeout")), 5000)),
      ]);
      am.stopAudioStream();
      am.dispose();
    }
    return { frames: rendered.length, channels: rendered.numberOfChannels, queued, needCount, srcPeak, peak, nebulaStarted, terraStarted, arenaStarted };
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (r.exceptionDetails) {
    throw new Error(`audio-worklet exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (filteredIssues.length > 0) throw new Error(`audio-worklet issues: ${filteredIssues.join(" | ")}`);
  if (!v || v.frames !== 4096 || v.channels !== 2 || !(v.peak > 0.05) || v.needCount < 1 || v.nebulaStarted !== true || v.terraStarted !== true || v.arenaStarted !== true) {
    throw new Error(`audio-worklet unexpected output: ${JSON.stringify(v)}`);
  }
  console.log(`OK audio-worklet: frames=${v.frames} channels=${v.channels} queued=${v.queued} need=${v.needCount} nebulaStarted=${v.nebulaStarted} terraStarted=${v.terraStarted} arenaStarted=${v.arenaStarted} srcPeak=${v.srcPeak.toFixed(4)} peak=${v.peak.toFixed(4)}`);
}

async function runResilienceCase() {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  let readySt = null;
  for (let i = 0; i < 60; i++) {
    const rs = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    readySt = rs.result.value;
    if (readySt && readySt.error) throw new Error(`resilience page error: ${readySt.error}`);
    if (readySt && readySt.ready && readySt.mode === "demo" && readySt.preferredBackend === "canvas2d") break;
    await new Promise((r) => setTimeout(r, 100));
  }
  if (!readySt || !readySt.ready) throw new Error("resilience: timed out waiting for demo page ready");
  const expr = `(async () => {
    const { createM15WebRenderer, allocM15Scratch, freeM15Scratch } = await import("./bridge.mjs");
    const rCanvas = document.createElement("canvas");
    rCanvas.width = 160; rCanvas.height = 120;
    let lostFired = false;
    let restoredFired = false;
    const glRenderer = await createM15WebRenderer({
      canvas: rCanvas,
      width: 160,
      height: 120,
      preferredBackend: "webgl2",
      onContextLost: () => { lostFired = true; },
      onContextRestored: () => { restoredFired = true; },
    });
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const renderBloom = (w, h) => {
      const ok = e.fletch_web_bloom_chain_frame(
        w, h,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
      ) >>> 0;
      return ok === 1 && Boolean(glRenderer.renderPrepared(e, s));
    };
    const renderedBefore = renderBloom(160, 120);
    glRenderer.resize(192, 144, 2);
    const resizeOk = rCanvas.width === 384 && rCanvas.height === 288;
    const glCtx = rCanvas.getContext("webgl2");
    const loseExt = glCtx ? glCtx.getExtension("WEBGL_lose_context") : null;
    let hasExt = Boolean(loseExt);
    let wasLost = false;
    let isRestored = false;
    let renderedAfter = true;
    if (loseExt) {
      loseExt.loseContext();
      await new Promise((res) => setTimeout(res, 40));
      wasLost = glCtx.isContextLost();
      loseExt.restoreContext();
      await new Promise((res) => setTimeout(res, 60));
      isRestored = !glCtx.isContextLost();
      renderedAfter = isRestored && renderBloom(384, 288);
    }
    glRenderer.dispose();
    freeM15Scratch(e, s);
    return { resizeOk, hasExt, wasLost, isRestored, lostFired, restoredFired, renderedBefore, renderedAfter };
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico") && !s.includes("CONTEXT_LOST_WEBGL"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (r.exceptionDetails) {
    throw new Error(`resilience exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (filteredIssues.length > 0) throw new Error(`resilience issues: ${filteredIssues.join(" | ")}`);
  if (!v || v.resizeOk !== true || v.renderedBefore !== true || (v.hasExt && (!v.wasLost || !v.isRestored || !v.lostFired || !v.restoredFired || v.renderedAfter !== true))) {
    throw new Error(`resilience unexpected output: ${JSON.stringify(v)}`);
  }
  console.log(`OK resilience: resizeOk=${v.resizeOk} hasExt=${v.hasExt} wasLost=${v.wasLost} isRestored=${v.isRestored} lostFired=${v.lostFired} restoredFired=${v.restoredFired} renderedBefore=${v.renderedBefore} renderedAfter=${v.renderedAfter}`);
}

async function runGpuMeshCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  for (let i = 0; i < 60; i++) {
    const rs = await cdp.send("Runtime.evaluate", { expression: "window.__fletchStatus", returnByValue: true });
    if (rs.result.value && rs.result.value.ready) break;
    await new Promise((r) => setTimeout(r, 100));
  }
  const expr = `(async () => {
    const { createM15WebRenderer, allocM15Scratch, freeM15Scratch, readM15MeshDescs } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => { const p = e.blood_alloc(n, 16) >>> 0; if (!p) throw new Error("blood_alloc failed"); return { p, n }; };
    const md = must(8 * 32), mv = must(512 * 36), mi = must(1024 * 4), mc = must(4 * 4);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => {
      renderer.dispose();
      freeM15Scratch(e, s);
      for (const b of [md, mv, mi, mc]) e.blood_free(b.p, b.n);
    };
    window.__gpumeshCleanup = cleanup;
    try {
      const run = (cleanFlag, tick) => {
        const ok = e.fletch_web_build_gpumesh_frame(
          320, 240, tick, cleanFlag,
          s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
          s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
          s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
          s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
          md.p, 8, mv.p, 512, mi.p, 1024, mc.p, 4,
        ) >>> 0;
        if (ok !== 1) throw new Error("fletch_web_build_gpumesh_frame failed");
        const counts = Array.from(new Uint32Array(e.memory.buffer, mc.p, 4));
        const descs = readM15MeshDescs(e.memory, md.p, counts[0]);
        return { counts, descs };
      };
      // Frame 0: dirty upload (flags=3).
      const f0 = run(0, 0);
      renderer.syncMeshes(f0.descs, new Uint8Array(e.memory.buffer, mv.p, f0.counts[1] * 36), new Uint8Array(e.memory.buffer, mi.p, f0.counts[2] * 4));
      const r0 = renderer.renderPrepared(e, s);
      // Frame 1: clean retain (flags=2, 0 geometry bytes).
      const f1 = run(1, 4);
      renderer.syncMeshes(f1.descs, new Uint8Array(0), new Uint8Array(0));
      const r1 = renderer.renderPrepared(e, s);
      // Bounds-invalid syncMeshes must safely evict without throwing or crashing subsequent re-upload.
      renderer.syncMeshes([{ meshSlot: 1, gen: 99, vertOff: 9999, vertCount: 100, idxOff: 0, idxCount: 100, flags: 3, pad0: 0 }], new Uint8Array(4), new Uint8Array(4));
      // Re-upload valid dirty descriptors and render final frame for visual capture.
      const f2 = run(0, 8);
      renderer.syncMeshes(f2.descs, new Uint8Array(e.memory.buffer, mv.p, f2.counts[1] * 36), new Uint8Array(e.memory.buffer, mi.p, f2.counts[2] * 4));
      const r2 = renderer.renderPrepared(e, s);
      // Wait for compositor to present before screenshot (dispose happens afterward).
      await new Promise((res) => requestAnimationFrame(() => requestAnimationFrame(res)));
      return { backend: renderer.backend, c0: f0.counts, c1: f1.counts, v3: r2?.d?.v3Count, sh: r2?.ex?.shadowD3Count, d3x: r2?.ex?.d3ExCount, r0ok: Boolean(r0), r1ok: Boolean(r1) };
    } catch (err) {
      cleanup();
      window.__gpumeshCleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || v.backend !== backendName || v.v3 !== 0 || v.sh !== 1 || v.d3x !== 2 || !v.r0ok || !v.r1ok) {
    await cdp.send("Runtime.evaluate", { expression: "window.__gpumeshCleanup && window.__gpumeshCleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__gpumeshCleanup && window.__gpumeshCleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} c0=${v.c0.join("/")} c1=${v.c1.join("/")} v3=${v.v3} sh=${v.sh} d3x=${v.d3x} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runHdrDioramaCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const expr = `(async () => {
    const { allocM15Scratch, freeM15Scratch, createM15WebRenderer } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => { renderer.dispose(); freeM15Scratch(e, s); };
    window.__hdrCleanup = cleanup;
    try {
      const ok = e.fletch_web_build_hdr_diorama_frame(
        320, 240, 6,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_hdr_diorama_frame failed");
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return { backend: renderer.backend, rts: out?.ex?.rtCount, pfxs: out?.ex?.postfxCount, ok: Boolean(out) };
    } catch (err) {
      cleanup();
      window.__hdrCleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || !v.ok || v.backend !== backendName || v.rts !== 6 || v.pfxs !== 7) {
    await cdp.send("Runtime.evaluate", { expression: "window.__hdrCleanup && window.__hdrCleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__hdrCleanup && window.__hdrCleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} rts=${v.rts} pfxs=${v.pfxs} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runM57DioramaCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const expr = `(async () => {
    const { allocM15Scratch, freeM15Scratch, readM15Ext3D, readM15Shader3DDescs, readM15Shader3DDraws, createM15WebRenderer } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    canvas.style.border = "0";
    canvas.style.borderRadius = "0";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => ({ p: e.blood_alloc(n, 16) >>> 0, n });
    const ext3 = must(960);
    const cdesc = must(8 * 40);
    const cdraw = must(8 * 1552);
    const csrc = must(131072);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => {
      renderer.dispose();
      e.blood_free(ext3.p, ext3.n);
      e.blood_free(cdesc.p, cdesc.n);
      e.blood_free(cdraw.p, cdraw.n);
      e.blood_free(csrc.p, csrc.n);
      freeM15Scratch(e, s);
    };
    window.__m57Cleanup = cleanup;
    try {
      const ok = e.fletch_web_build_m57_diorama_frame(
        320, 240, 8,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
        ext3.p, cdesc.p, 8, cdraw.p, 8, csrc.p, 131072,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_m57_diorama_frame failed");
      const eh = new Uint32Array(e.memory.buffer, s.ehdr.p, 16);
      const extBytes = readM15Ext3D(e.memory, ext3.p);
      const descs = readM15Shader3DDescs(e.memory, cdesc.p, eh[10]);
      const draws = readM15Shader3DDraws(e.memory, cdraw.p, eh[11]);
      const src = new Uint8Array(e.memory.buffer, csrc.p, eh[12]).slice();
      renderer.setExt3D(extBytes);
      renderer.syncShaders3D(descs, src, draws);
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return {
        backend: renderer.backend,
        hasExt3d: Boolean(out?.ex?.hasExt3d),
        csm: Boolean(out?.ex?.csmEnabled),
        c3dDescs: eh[10],
        c3dDraws: eh[11],
        ok: Boolean(out),
      };
    } catch (err) {
      cleanup();
      window.__m57Cleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || !v.ok || v.backend !== backendName || !v.hasExt3d || !v.csm || v.c3dDescs < 2 || v.c3dDraws < 2) {
    await cdp.send("Runtime.evaluate", { expression: "window.__m57Cleanup && window.__m57Cleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__m57Cleanup && window.__m57Cleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} ext3d=${v.hasExt3d} csm=${v.csm} c3d=${v.c3dDescs}/${v.c3dDraws} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runM85Case(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const expr = `(async () => {
    const {
      allocM15Scratch, freeM15Scratch, readM15Ext3D,
      readM15Shader3DDescs, readM15Shader3DDraws,
      readM15Shader2DDescs, readM15Shader2DDraws,
      readM15TangentMeshDescs, createM15WebRenderer,
    } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => ({ p: e.blood_alloc(n, 16) >>> 0, n });
    const ext3 = must(960);
    const cdesc = must(8 * 40), cdraw = must(8 * 1552), csrc = must(131072);
    const c2desc = must(8 * 32), c2draw = must(8 * 368), c2src = must(65536);
    const v3t = must(4096 * 16), tmd = must(8 * 16), tmt = must(4096 * 16), tc = must(4 * 4);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const cleanup = () => {
      renderer.dispose();
      for (const b of [ext3, cdesc, cdraw, csrc, c2desc, c2draw, c2src, v3t, tmd, tmt, tc]) e.blood_free(b.p, b.n);
      freeM15Scratch(e, s);
    };
    window.__m85Cleanup = cleanup;
    try {
      const ok = e.fletch_web_build_m85_scene(
        320, 240, 4,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
        ext3.p, cdesc.p, 8, cdraw.p, 8, csrc.p, 131072,
        c2desc.p, 8, c2draw.p, 8, c2src.p, 65536,
        v3t.p, 4096 * 4, tmd.p, 8 * 4, tmt.p, 4096 * 4, tc.p, 4,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_m85_scene failed");
      const eh = new Uint32Array(e.memory.buffer, s.ehdr.p, 16);
      const tCounts = new Uint32Array(e.memory.buffer, tc.p, 4);
      const extBytes = readM15Ext3D(e.memory, ext3.p);
      const descs = readM15Shader3DDescs(e.memory, cdesc.p, eh[10]);
      const draws = readM15Shader3DDraws(e.memory, cdraw.p, eh[11]);
      const src = new Uint8Array(e.memory.buffer, csrc.p, eh[12]).slice();
      const c2dDescC = eh[14] & 0xFFFF;
      const c2dDrawC = eh[14] >>> 16;
      const c2dSrcB = eh[15];
      const descs2 = readM15Shader2DDescs(e.memory, c2desc.p, c2dDescC);
      const draws2 = readM15Shader2DDraws(e.memory, c2draw.p, c2dDrawC);
      const src2 = new Uint8Array(e.memory.buffer, c2src.p, c2dSrcB).slice();
      const v3Tangs = tCounts[0] > 0 ? new Float32Array(e.memory.buffer, v3t.p, tCounts[0]).slice() : new Float32Array(0);
      const mDescs = tCounts[1] > 0 ? readM15TangentMeshDescs(e.memory, tmd.p, tCounts[1]) : [];
      const mTangs = tCounts[2] > 0 ? new Float32Array(e.memory.buffer, tmt.p, tCounts[2]).slice() : new Float32Array(0);
      renderer.setExt3D(extBytes);
      renderer.syncShaders3D(descs, src, draws);
      renderer.syncShaders2D(descs2, src2, draws2);
      renderer.syncTangents3D(v3Tangs, mDescs, mTangs);
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return {
        backend: renderer.backend,
        c3d: eh[10],
        c2d: c2dDescC,
        c2dDraws: c2dDrawC,
        tFloats: tCounts[0],
        ok: Boolean(out),
      };
    } catch (err) {
      cleanup();
      window.__m85Cleanup = null;
      throw err;
    }
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: expr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`);
  }
  const v = r.result.value;
  if (!v || !v.ok || v.backend !== backendName || v.c3d < 1 || v.c2d < 1 || v.c2dDraws < 1 || v.tFloats < 4) {
    await cdp.send("Runtime.evaluate", { expression: "window.__m85Cleanup && window.__m85Cleanup()" });
    cdp.close();
    throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`);
  }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__m85Cleanup && window.__m85Cleanup()" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngBuf);
  const stats = countCenterColorBuckets(pngBuf);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 20) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  console.log(`OK ${label}: actual=${v.backend} c3d=${v.c3d} c2d=${v.c2d}/${v.c2dDraws} tFloats=${v.tFloats} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

async function runSkinCase(label, backendName, outName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const setupExpr = `(async () => {
    const {
      allocM15Scratch, freeM15Scratch, readM15Ext3D,
      readM15Shader3DDescs, readM15Shader3DDraws,
      readM15MeshDescs, readM15TangentMeshDescs,
      readM15SkinMeshDescs, readM15SkinBindings,
      createM15WebRenderer,
    } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320;
    canvas.height = 240;
    canvas.style.display = "block";
    canvas.style.width = "320px";
    canvas.style.height = "240px";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => ({ p: e.blood_alloc(n, 16) >>> 0, n });
    const ext3 = must(960);
    const cdesc = must(8 * 40), cdraw = must(16 * 1552), csrc = must(131072);
    const md = must(8 * 32), mv = must(4096 * 36), mi = must(12288 * 4), mc = must(4 * 4);
    const v3t = must(4096 * 16), tmd = must(8 * 16), tmt = must(4096 * 16), tc = must(4 * 4);
    const sdesc = must(8 * 16), sj = must(4096 * 4), sw = must(4096 * 16), spal = must(16 * 4096), sbind = must(32 * 12), scnt = must(4 * 4);
    const origCreatePipe = ("${backendName}" === "webgpu" && typeof GPUDevice !== "undefined") ? GPUDevice.prototype.createRenderPipeline : null;
    let psoCount = 0;
    if (origCreatePipe) {
      GPUDevice.prototype.createRenderPipeline = function(...args) {
        psoCount += 1;
        return origCreatePipe.apply(this, args);
      };
    }
    let renderer = null;
    let startupPsoCount = -1;
    try {
      renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
      startupPsoCount = origCreatePipe ? psoCount : -1;
    } catch (err) {
      if (origCreatePipe) GPUDevice.prototype.createRenderPipeline = origCreatePipe;
      for (const b of [ext3, cdesc, cdraw, csrc, md, mv, mi, mc, v3t, tmd, tmt, tc, sdesc, sj, sw, spal, sbind, scnt]) e.blood_free(b.p, b.n);
      freeM15Scratch(e, s);
      throw err;
    }
    const cleanup = () => {
      if (origCreatePipe) GPUDevice.prototype.createRenderPipeline = origCreatePipe;
      renderer.dispose();
      for (const b of [ext3, cdesc, cdraw, csrc, md, mv, mi, mc, v3t, tmd, tmt, tc, sdesc, sj, sw, spal, sbind, scnt]) e.blood_free(b.p, b.n);
      freeM15Scratch(e, s);
    };
    let lastPose = null;
    window.__skinCleanup = cleanup;
    window.__skinRenderPose = async (pose) => {
      const ok = e.fletch_web_build_skin_frame(
        320, 240, pose >>> 0,
        s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
        s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
        s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
        s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
        ext3.p, cdesc.p, 8, cdraw.p, 16, csrc.p, 131072,
        md.p, 8, mv.p, 4096, mi.p, 12288, mc.p, 4,
        v3t.p, 4096 * 4, tmd.p, 8 * 4, tmt.p, 4096 * 4, tc.p, 4,
        sdesc.p, 8 * 4, sj.p, 4096 * 4, sw.p, 4096 * 4, spal.p, 16 * 1024, sbind.p, 32 * 3, scnt.p, 4,
      ) >>> 0;
      if (ok !== 1) throw new Error("fletch_web_build_skin_frame(" + pose + ") failed");
      const eh = new Uint32Array(e.memory.buffer, s.ehdr.p, 16);
      const mCounts = new Uint32Array(e.memory.buffer, mc.p, 4);
      const tCounts = new Uint32Array(e.memory.buffer, tc.p, 4);
      const sCounts = new Uint32Array(e.memory.buffer, scnt.p, 4);
      const mDescs = readM15MeshDescs(e.memory, md.p, mCounts[0]);
      const mVerts = new Uint8Array(e.memory.buffer, mv.p, mCounts[1] * 36).slice();
      const mIdxs = new Uint8Array(e.memory.buffer, mi.p, mCounts[2] * 4).slice();
      const extBytes = readM15Ext3D(e.memory, ext3.p);
      const descs = readM15Shader3DDescs(e.memory, cdesc.p, eh[10]);
      const draws = readM15Shader3DDraws(e.memory, cdraw.p, eh[11]);
      const src = new Uint8Array(e.memory.buffer, csrc.p, eh[12]).slice();
      const v3Tangs = tCounts[0] > 0 ? new Float32Array(e.memory.buffer, v3t.p, tCounts[0]).slice() : new Float32Array(0);
      const tmDescs = tCounts[1] > 0 ? readM15TangentMeshDescs(e.memory, tmd.p, tCounts[1]) : [];
      const tmTangs = tCounts[2] > 0 ? new Float32Array(e.memory.buffer, tmt.p, tCounts[2]).slice() : new Float32Array(0);
      const skDescs = sCounts[0] > 0 ? readM15SkinMeshDescs(e.memory, sdesc.p, sCounts[0]) : [];
      const skJ = sCounts[1] > 0 ? new Uint8Array(e.memory.buffer, sj.p, sCounts[1] * 4).slice() : new Uint8Array(0);
      const skW = sCounts[1] > 0 ? new Float32Array(e.memory.buffer, sw.p, sCounts[1] * 4).slice() : new Float32Array(0);
      const skP = sCounts[2] > 0 ? new Float32Array(e.memory.buffer, spal.p, sCounts[2] * 1024).slice() : new Float32Array(0);
      const skB = sCounts[3] > 0 ? readM15SkinBindings(e.memory, sbind.p, sCounts[3]) : [];
      renderer.syncMeshes(mDescs, mVerts, mIdxs);
      renderer.setExt3D(extBytes);
      renderer.syncShaders3D(descs, src, draws);
      renderer.syncTangents3D(v3Tangs, tmDescs, tmTangs);
      renderer.syncSkins3D(skDescs, skJ, skW, skP, skB);
      lastPose = { mDescs, mVerts, mIdxs, v3Tangs, tmDescs, skDescs, skP, skB };
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return { backend: renderer.backend, ok: Boolean(out), meshes: mCounts[0], skins: sCounts[0], pals: sCounts[2], binds: sCounts[3], startupPsoCount, framePsoCount: origCreatePipe ? psoCount : -1 };
    };
    window.__skinInPlaceReuseCheck = async () => {
      if (!lastPose) throw new Error("missing prior skin pose");
      const dirtyMeshes = lastPose.mDescs.map((m) => ({ ...m, flags: (m.flags | 1) >>> 0 }));
      const reuseTangs = lastPose.tmDescs.map((d) => ({ slot: d.slot, fOff: 0, fCount: 0, gen: ((d.gen & 0x7FFFFFFF) | 0x80000000) >>> 0 }));
      const reuseSkins = lastPose.skDescs.map((d) => ({ slot: d.slot, vOff: 0, vCount: 0, gen: ((d.gen & 0x7FFFFFFF) | 0x80000000) >>> 0 }));
      renderer.syncMeshes(dirtyMeshes, lastPose.mVerts, lastPose.mIdxs);
      renderer.syncTangents3D(lastPose.v3Tangs, reuseTangs, new Float32Array(0));
      renderer.syncSkins3D(reuseSkins, new Uint8Array(0), new Float32Array(0), lastPose.skP, lastPose.skB);
      const out = renderer.renderPrepared(e, s);
      await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
      return { ok: Boolean(out), dirtyMeshes: dirtyMeshes.length, reuseSkins: reuseSkins.length, reuseTangs: reuseTangs.length };
    };
    return await window.__skinRenderPose(0);
  })()`;
  const r0 = await cdp.send("Runtime.evaluate", { expression: setupExpr, awaitPromise: true, returnByValue: true });
  if (r0.exceptionDetails) {
    cdp.close();
    throw new Error(`${label} pose=0 exception: ${r0.exceptionDetails.exception?.description || r0.exceptionDetails.text}`);
  }
  const v0 = r0.result.value;
  if (!v0 || !v0.ok || v0.backend !== backendName || v0.skins < 1 || v0.pals !== 4 || v0.binds !== 4) {
    await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
    cdp.close();
    throw new Error(`${label} pose=0 unexpected result: ${JSON.stringify(v0)}`);
  }
  const shotRest = await cdp.send("Page.captureScreenshot", { format: "png" });
  const pngRest = Buffer.from(shotRest.data, "base64");
  const r1 = await cdp.send("Runtime.evaluate", { expression: "window.__skinRenderPose(1)", awaitPromise: true, returnByValue: true });
  if (r1.exceptionDetails) {
    await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
    cdp.close();
    throw new Error(`${label} pose=1 exception: ${r1.exceptionDetails.exception?.description || r1.exceptionDetails.text}`);
  }
  const v1 = r1.result.value;
  if (backendName === "webgpu") {
    if (v0.startupPsoCount !== 0) {
      await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
      cdp.close();
      throw new Error(`${label}: expected 0 eager PSOs at startup, got ${v0.startupPsoCount}`);
    }
    if (!v1 || v1.framePsoCount > 20) {
      await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
      cdp.close();
      throw new Error(`${label}: expected <= 20 lazy PSOs across poses 0+1, got ${v1 && v1.framePsoCount}`);
    }
  }
  const shotPosed = await cdp.send("Page.captureScreenshot", { format: "png" });
  const pngPosed = Buffer.from(shotPosed.data, "base64");
  const r2 = await cdp.send("Runtime.evaluate", { expression: "window.__skinInPlaceReuseCheck()", awaitPromise: true, returnByValue: true });
  if (r2.exceptionDetails) {
    await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
    cdp.close();
    throw new Error(`${label} in-place reuse exception: ${r2.exceptionDetails.exception?.description || r2.exceptionDetails.text}`);
  }
  const v2 = r2.result.value;
  if (!v2 || !v2.ok || v2.reuseSkins < 1) {
    await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
    cdp.close();
    throw new Error(`${label} in-place reuse unexpected result: ${JSON.stringify(v2)}`);
  }
  const shotAfterInPlace = await cdp.send("Page.captureScreenshot", { format: "png" });
  await cdp.send("Runtime.evaluate", { expression: "window.__skinCleanup && window.__skinCleanup()" });
  const pngAfterInPlace = Buffer.from(shotAfterInPlace.data, "base64");
  const outPng = path.join(outDir, outName);
  fs.writeFileSync(outPng, pngAfterInPlace);
  const diffPx = countPngDiffPx(pngRest, pngPosed, 4);
  const inPlaceDiff = countPngDiffPx(pngPosed, pngAfterInPlace, 2);
  const inPlaceRestDiff = countPngDiffPx(pngRest, pngAfterInPlace, 4);
  const stats = countCenterColorBuckets(pngAfterInPlace);
  const filteredIssues = cdp.issues.filter((s) => !s.includes("favicon.ico"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  if (stats.buckets < 12) throw new Error(`${label}: center canvas looks flat (${stats.buckets} color buckets)`);
  if (diffPx < 400) throw new Error(`${label}: rest vs posed diff too small (${diffPx} px)`);
  if (inPlaceDiff !== 0) throw new Error(`${label}: in-place syncMeshes + reuse=1 changed rendered pose (${inPlaceDiff} px)`);
  if (inPlaceRestDiff < 400) throw new Error(`${label}: in-place syncMeshes + reuse=1 reverted toward rest pose (${inPlaceRestDiff} px)`);
  const psoNote = backendName === "webgpu" ? ` startupPso=${v0.startupPsoCount} framePso=${v1.framePsoCount}` : "";
  console.log(`OK ${label}: actual=${v0.backend} meshes=${v0.meshes} skins=${v0.skins} pals=${v0.pals} binds=${v0.binds}${psoNote} poseDiff=${diffPx} inPlaceDiff=${inPlaceDiff} centerColorBuckets=${stats.buckets} png=${outPng}`);
}

if (!ciSoftware) {
  await runCase("webgpu", "mode=demo&backend=webgpu", "fletch-web-webgpu.png", false, 40);
}
await runCase("webgl2", "mode=demo&backend=webgl2", "fletch-web-webgl2.png", false, 40);
await runCase("canvas2d", "mode=demo&backend=canvas2d", "fletch-web-canvas2d.png", false, 4);
if (!ciSoftware) {
  await runCase("m15-webgpu", "mode=m15&backend=webgpu", "m15-webgpu.png", false, 40);
}
await runCase("m15-webgl2", "mode=m15&backend=webgl2", "m15-webgl2.png", false, 40);
if (!ciSoftware) {
  await runGpuMeshCase("gpumesh-webgpu", "webgpu", "gpumesh-webgpu.png");
}
await runGpuMeshCase("gpumesh-webgl2", "webgl2", "gpumesh-webgl2.png");
if (!ciSoftware) {
  await runHdrDioramaCase("hdr-diorama-webgpu", "webgpu", "fletch_hdr_diorama_webgpu.png");
}
await runHdrDioramaCase("hdr-diorama-webgl2", "webgl2", "fletch_hdr_diorama_webgl2.png");
if (!ciSoftware) {
  await runM57DioramaCase("m57-diorama-webgpu", "webgpu", "fletch_m57_diorama_webgpu.png");
}
await runM57DioramaCase("m57-diorama-webgl2", "webgl2", "fletch_m57_diorama_webgl2.png");
if (!ciSoftware) {
  await runM85Case("m85-webgpu", "webgpu", "fletch_m85_webgpu.png");
}
await runM85Case("m85-webgl2", "webgl2", "fletch_m85_webgl2.png");
if (!ciSoftware) {
  await runSkinCase("skin-webgpu", "webgpu", "fletch_skin_webgpu.png");
}
await runSkinCase("skin-webgl2", "webgl2", "fletch_skin_webgl2.png");

async function runExt3dPaletteCase(label, backendName, fileName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const setupExpr = `(async () => {
    const { allocM15Scratch, freeM15Scratch, createM15WebRenderer } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320; canvas.height = 240;
    canvas.style.display = "block"; canvas.style.width = "320px"; canvas.style.height = "240px";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const must = (n) => ({ p: e.blood_alloc(n, 16) >>> 0, n });
    const pal = must(8 * 960), idx = must(16 * 4), cnt = must(4);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const ok = e.fletch_web_ext3d_palette_frame(
      320, 240,
      s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
      s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
      s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
      s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
      pal.p, 8, idx.p, 16, cnt.p, 1,
    ) >>> 0;
    const pcnt = new Uint32Array(e.memory.buffer, cnt.p, 1)[0];
    const eh = new Uint32Array(e.memory.buffer, s.ehdr.p, 16);
    const idxU32 = new Uint32Array(e.memory.buffer, idx.p, eh[1]).slice();
    const palBytes = new Uint8Array(e.memory.buffer, pal.p, pcnt * 960).slice();
    renderer.setExt3DPalette(palBytes, pcnt, idxU32);
    const out = renderer.renderPrepared(e, s);
    await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
    const actual = renderer.backend;
    renderer.dispose();
    for (const b of [pal, idx, cnt]) e.blood_free(b.p, b.n);
    freeM15Scratch(e, s);
    return { ok, pcnt, actual, rendered: Boolean(out) };
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: setupExpr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) { cdp.close(); throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`); }
  const v = r.result.value;
  if (!v || v.ok !== 1 || !v.rendered || v.pcnt < 2 || v.actual !== backendName) { cdp.close(); throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`); }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, fileName);
  fs.writeFileSync(outPng, pngBuf);
  const filteredIssues = cdp.issues.filter((m) => !m.includes("favicon"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  const img = decodePngRgba(pngBuf);
  const avgLuma = (x0, x1, y0, y1) => {
    let sum = 0, n = 0;
    for (let y = y0; y < Math.min(y1, img.h); y++) {
      for (let x = x0; x < Math.min(x1, img.w); x++) {
        const o = y * img.stride + x * img.bpp;
        sum += 0.2126 * img.recon[o] + 0.7152 * img.recon[o + 1] + 0.0722 * img.recon[o + 2];
        n += 1;
      }
    }
    return sum / Math.max(n, 1);
  };
  const leftLuma = avgLuma(60, 130, 80, 160);
  const rightLuma = avgLuma(190, 260, 80, 160);
  if (leftLuma - rightLuma < 15.0) {
    throw new Error(`${label}: clearcoat/point-light leaked onto matte panel (left=${leftLuma.toFixed(1)}, right=${rightLuma.toFixed(1)})`);
  }
  console.log(`OK ${label}: actual=${v.actual} pcnt=${v.pcnt} leftLuma=${leftLuma.toFixed(1)} rightLuma=${rightLuma.toFixed(1)} png=${outPng}`);
}

if (!ciSoftware) {
  await runExt3dPaletteCase("ext3d-palette-webgpu", "webgpu", "fletch_ext3d_palette_webgpu.png");
}
await runExt3dPaletteCase("ext3d-palette-webgl2", "webgl2", "fletch_ext3d_palette_webgl2.png");

async function runBloomChainCase(label, backendName, fileName) {
  const targets = await waitForPort(`http://127.0.0.1:${dbgPort}/json/list`);
  const page = targets.find((t) => t.type === "page");
  const cdp = makeCdp(page.webSocketDebuggerUrl);
  await cdp.open;
  await cdp.send("Page.enable");
  await cdp.send("Runtime.enable");
  await cdp.send("Log.enable");
  await cdp.send("Emulation.setDeviceMetricsOverride", { width: 320, height: 240, deviceScaleFactor: 1, mobile: false });
  const loaded = cdp.onceEvent("Page.loadEventFired");
  await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/index.html?mode=demo&backend=canvas2d` });
  await loaded;
  const setupExpr = `(async () => {
    const { createM15WebRenderer, allocM15Scratch, freeM15Scratch } = await import("./bridge.mjs");
    document.body.innerHTML = "";
    document.body.style.margin = "0";
    document.body.style.padding = "0";
    document.body.style.background = "#000";
    const canvas = document.createElement("canvas");
    canvas.width = 320; canvas.height = 240;
    canvas.style.display = "block"; canvas.style.width = "320px"; canvas.style.height = "240px";
    document.body.appendChild(canvas);
    const res = await fetch("./fletch_web.wasm");
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const e = instance.exports;
    if (typeof e.__wasm_call_ctors === "function") e.__wasm_call_ctors();
    const s = allocM15Scratch(e);
    const renderer = await createM15WebRenderer({ canvas, width: 320, height: 240, preferredBackend: "${backendName}" });
    const ok = e.fletch_web_bloom_chain_frame(
      320, 240,
      s.v3.p, s.lim.maxV3, s.i3.p, s.lim.maxI3, s.d3.p, s.lim.maxD3, s.u3.p, s.lim.maxU3,
      s.v2.p, s.lim.maxV2, s.i2.p, s.lim.maxI2, s.d2.p, s.lim.maxD2, s.td.p, s.lim.maxTd, s.tp.p, s.lim.maxTp, s.hdr.p,
      s.sd3.p, s.lim.maxSd3, s.d3x.p, s.lim.maxD3x, s.inst.p, s.lim.maxInst, s.d2x.p, s.lim.maxD2x,
      s.rtd.p, s.lim.maxRtd, s.pfx.p, s.lim.maxPfx, s.env.p, s.sky.p, s.ehdr.p,
    ) >>> 0;
    const out = renderer.renderPrepared(e, s);
    await new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)));
    const actual = renderer.backend;
    renderer.dispose();
    freeM15Scratch(e, s);
    return { ok, actual, rendered: Boolean(out) };
  })()`;
  const r = await cdp.send("Runtime.evaluate", { expression: setupExpr, awaitPromise: true, returnByValue: true });
  if (r.exceptionDetails) { cdp.close(); throw new Error(`${label} exception: ${r.exceptionDetails.exception?.description || r.exceptionDetails.text}`); }
  const v = r.result.value;
  if (!v || v.ok !== 1 || !v.rendered || v.actual !== backendName) { cdp.close(); throw new Error(`${label} unexpected result: ${JSON.stringify(v)}`); }
  const shot = await cdp.send("Page.captureScreenshot", { format: "png" });
  const pngBuf = Buffer.from(shot.data, "base64");
  const outPng = path.join(outDir, fileName);
  fs.writeFileSync(outPng, pngBuf);
  const filteredIssues = cdp.issues.filter((m) => !m.includes("favicon"));
  await cdp.send("Runtime.evaluate", { expression: "window.__fletchMount?.dispose?.()", returnByValue: true }).catch(() => {});
  cdp.close();
  if (filteredIssues.length > 0) throw new Error(`${label}: browser issues: ${filteredIssues.join(" | ")}`);
  const img = decodePngRgba(pngBuf);
  const avgLuma = (x0, x1, y0, y1) => {
    let sum = 0, n = 0;
    for (let y = y0; y < Math.min(y1, img.h); y++) {
      for (let x = x0; x < Math.min(x1, img.w); x++) {
        const o = y * img.stride + x * img.bpp;
        sum += 0.2126 * img.recon[o] + 0.7152 * img.recon[o + 1] + 0.0722 * img.recon[o + 2];
        n += 1;
      }
    }
    return sum / Math.max(n, 1);
  };
  const cornerLuma = avgLuma(0, 32, 0, 32);
  const haloLuma = avgLuma(110, 128, 112, 128);
  const centerLuma = avgLuma(148, 172, 108, 132);
  if (cornerLuma > 25.0) throw new Error(`${label}: bloom veil flooded dark background (corner=${cornerLuma.toFixed(1)}, center=${centerLuma.toFixed(1)})`);
  if (centerLuma < 170.0) throw new Error(`${label}: emissive center too dim (center=${centerLuma.toFixed(1)})`);
  if (haloLuma <= cornerLuma + 5.0) throw new Error(`${label}: missing bloom halo around center (corner=${cornerLuma.toFixed(1)}, halo=${haloLuma.toFixed(1)})`);
  console.log(`OK ${label}: actual=${v.actual} corner=${cornerLuma.toFixed(1)} halo=${haloLuma.toFixed(1)} center=${centerLuma.toFixed(1)} png=${outPng}`);
}

if (!ciSoftware) {
  await runBloomChainCase("bloom-chain-webgpu", "webgpu", "fletch_bloom_chain_webgpu.png");
}
await runBloomChainCase("bloom-chain-webgl2", "webgl2", "fletch_bloom_chain_webgl2.png");
if (!ciSoftware) {
  for (const [pname, aFile, bFile] of [
    ["gpumesh", "gpumesh-webgpu.png", "gpumesh-webgl2.png"],
    ["hdr-diorama", "fletch_hdr_diorama_webgpu.png", "fletch_hdr_diorama_webgl2.png"],
    ["m57-diorama", "fletch_m57_diorama_webgpu.png", "fletch_m57_diorama_webgl2.png"],
    ["m85", "fletch_m85_webgpu.png", "fletch_m85_webgl2.png"],
    ["skin", "fletch_skin_webgpu.png", "fletch_skin_webgl2.png"],
    ["ext3d-palette", "fletch_ext3d_palette_webgpu.png", "fletch_ext3d_palette_webgl2.png"],
    ["bloom-chain", "fletch_bloom_chain_webgpu.png", "fletch_bloom_chain_webgl2.png"],
  ]) {
    const mae = computePngMae(fs.readFileSync(path.join(outDir, aFile)), fs.readFileSync(path.join(outDir, bFile)));
    if (mae >= 8.0) throw new Error(`parity-${pname}: WebGPU vs WebGL2 MAE too high (${mae.toFixed(2)} >= 8.0)`);
    console.log(`OK parity-${pname}: mae=${mae.toFixed(3)}`);
  }
}
if (!ciSoftware) {
  await runCase("showcase-webgpu", "mode=showcase&backend=webgpu&poster=1&w=1280&h=720", "poster-pbr-diorama.png", false, 40, false, 1280, 720);
}
await runCase("showcase-webgl2", "mode=showcase&backend=webgl2&poster=1", "showcase-webgl2.png", false, 40);
if (arenaPath) {
  if (!ciSoftware) {
    await runCase("collision-arena-webgpu", "mode=arena&backend=webgpu&poster=1&w=1280&h=720", "poster-collision-arena.png", false, 40, false, 1280, 720);
  }
  await runCase("collision-arena-webgl2", "mode=arena&backend=webgl2&poster=1", "collision-arena-webgl2.png", false, 40);
}
if (lanternPath) {
  if (!ciSoftware) {
    await runCase("lantern-poster-webgpu", "mode=lantern&backend=webgpu&poster=1&w=1280&h=720", "poster-lantern-hollow.png", false, 40, false, 1280, 720);
    await runCase("lantern-webgpu", "mode=lantern&backend=webgpu&poster=1&w=800&h=600", "lantern-web-webgpu.png", false, 40, false, 800, 600);
  }
  await runCase("lantern-webgl2", "mode=lantern&backend=webgl2&poster=1&w=800&h=600", "lantern-hollow-webgl2.png", false, 40, false, 800, 600);
  if (!ciSoftware) {
    const mae = computePngMae(
      fs.readFileSync(path.join(outDir, "lantern-web-webgpu.png")),
      fs.readFileSync(path.join(outDir, "lantern-hollow-webgl2.png")),
    );
    if (mae >= 8.0) throw new Error(`parity-lantern: WebGPU vs WebGL2 MAE too high (${mae.toFixed(2)} >= 8.0)`);
    console.log(`OK parity-lantern: mae=${mae.toFixed(3)}`);
  }
}
if (nebulaPath) {
  if (!ciSoftware) {
    await runCase("nebula-poster-webgpu", "mode=nebula&backend=webgpu&poster=1&w=1280&h=720", "poster-nebula-drift.png", false, 40, false, 1280, 720);
    await runCase("nebula-webgpu", "mode=nebula&backend=webgpu", "nebula-web-webgpu.png", true, 40);
  }
  await runCase("nebula-webgl2", "mode=nebula&backend=webgl2", "nebula-web-webgl2.png", true, 40);
}
if (terraPath) {
  if (!ciSoftware) {
    await runCase("terra-poster-webgpu", "mode=terra&backend=webgpu&poster=1&w=1280&h=720", "poster-terra-bot.png", false, 40, false, 1280, 720);
    await runCase("terra-webgpu", "mode=terra&backend=webgpu", "terra-web-webgpu.png", false, 40, true);
  }
  await runCase("terra-webgl2", "mode=terra&backend=webgl2", "terra-web-webgl2.png", false, 40, true);
}
if (nebulaPath || terraPath) {
  await runAudioWorkletCase();
}
await runResilienceCase();
} finally {
  if (chrome) chrome.kill("SIGKILL");
  server.close();
  await new Promise((r) => setTimeout(r, 200));
  try { fs.rmSync(userDataDir, { recursive: true, force: true, maxRetries: 5, retryDelay: 100 }); } catch {}
}
