import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const siteDir = path.resolve(__dirname, '..');
const repoRoot = path.resolve(siteDir, '..');
const pkgRoot = path.join(repoRoot, 'pkg');

const PURE_ORDER = [
  'fletch_core',
  'fletch_audio',
  'fletch_physics2d',
  'fletch_2d',
  'fletch_ui',
  'fletch_3d',
  'fletch_physics3d',
  'fletch',
];

const BACKEND_ORDER = [
  'fletch_mac',
  'fletch_ios',
  'fletch_linux',
  'fletch_android',
  'fletch_win',
  'fletch_web',
];

const PKG_META = {
  fletch_core: {
    title: 'Core Foundation',
    tagline: 'Math/color types, 82-key Input, Time, WindowControl, Replay, TileMap2D, GridAStar, SpatialGrid2D, TransformGraph3D, SurfacePropTable, and RenderState3D.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_audio: {
    title: 'Streaming Audio & DSP',
    tagline: 'Pure-Blood WAV/FLAC/QOA/streaming Ogg & MP3 codecs, Mixer, priority voice stealing, 3D spatial voices, sub-bus ducking, procedural SFX, and Reverb/Chorus/SoftClip DSP.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_physics2d: {
    title: '2D Collision & Physics',
    tagline: 'Zero-graphics 3-DOF PhysicsWorld2D, 3-tree DynamicBvh2D, 4-wide SIMD QuadBvh2D, anti-ghost Chain2D/TileGrid2D, 12-color SIMD TGS, joints, CCD, CharacterState2D, and FPS2 snapshots.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_2d: {
    title: '2D Rendering & PostFX',
    tagline: 'service Draw, zero-alloc Batcher, shapes, textures, KTX2, Path2D vector AA, TrueType/CFF1/SDF/OpenType typography, WGSL 2D shader transpiler, 15 PostFx presets, sprites, particles, and Framebuffer.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_ui: {
    title: 'Immediate-Mode & Studio UI',
    tagline: 'Zero-global UiContext, widgets, modals, popups, gamepad focus ring, split panes, virtual lists, color picker, and multiline clipboard editor.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_3d: {
    title: '3D Rendering, Models & Nav',
    tagline: 'service Draw3D, Camera3D, PBR GGX/clearcoat/SSS, CSM/PCSS shadows, Skybox3D/IBL, custom WGSL Shader3D, GpuMeshId, glTF/OBJ, skeletal AnimBlender3D, Bvh3D, TerrainField, QEM LOD, IK, and NavMesh3D.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_physics3d: {
    title: '3D Collision & Physics',
    tagline: 'QuadBvh3D, DynamicBvh3D, ghost-edge elimination, 8-wide SIMD hull SAT/GJK+EPA, bullet CCD, sleep islands, wide SIMD TGS, pure 3-phase island stepping, Ragdoll3D, XPBD Cloth3D, CharacterState3D, and FPS3 snapshots.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch: {
    title: 'Umbrella & Headless Software',
    tagline: 'Thin integration package bundling all 7 pure packages plus Headless.Software, 2D debug-draw bridges, and the 2D particle-in-world bridge.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
  },
  fletch_mac: {
    title: 'macOS Metal & CoreAudio',
    tagline: 'AppKit window, CAMetalLayer 2D/3D renderer with 3-slot rings, activeEnc coalescing, async staging blits, GameController, and CoreAudio AudioUnit pull thread with hot-plug recovery.',
    platform: 'macOS arm64',
    tier: 'backend',
    callback: 'fletch_mac_audio_pull_cb',
  },
  fletch_ios: {
    title: 'iOS Metal & AudioUnit',
    tagline: 'UIKit + CAMetalLayer staticlib with FletchEpoch 3-slot dynamic mesh rings, UITouch (10), GCController, and CoreAudio AudioUnit pull thread with route/interruption recovery.',
    platform: 'iOS arm64 / Sim',
    tier: 'backend',
    callback: 'fletch_ios_audio_pull_cb',
  },
  fletch_linux: {
    title: 'Linux Vulkan & Wayland/X11',
    tagline: 'Vulkan 1.0 + shaderc with 3-frame command ring and linear staging arena, Wayland xdg-shell / X11 swapchains, evdev gamepads, and PulseAudio/ALSA pull thread.',
    platform: 'Linux x64',
    tier: 'backend',
    callback: 'fletch_linux_audio_pull_cb',
  },
  fletch_android: {
    title: 'Android Vulkan & AAudio',
    tagline: 'ANativeWindow, Vulkan 1.0/1.1 + shaderc with 3-frame command ring, AInputEvent multi-touch/keys, and lock-free AAudio pull thread with disconnect recovery.',
    platform: 'Android arm64',
    tier: 'backend',
    callback: 'fletch_android_audio_pull_cb',
  },
  fletch_win: {
    title: 'Windows D3D11 & WASAPI',
    tagline: 'Win32 + Direct3D 11 (WARP fallback) with HLSL 5.0 shaders, 2D staging ring, XInput rumble, and event-driven WASAPI pull thread with IMMNotificationClient hot-plug.',
    platform: 'Windows x64',
    tier: 'backend',
    callback: 'fletch_win_audio_pull_cb',
  },
  fletch_web: {
    title: 'Wasm32 WebGPU / WebGL2',
    tagline: 'Pure zero-FFI freestanding Wasm32 library (0 JS host imports) providing GpuPassCanvas / GpuPassCanvasLite, ABI-verified command streams, and AudioWorklet host bridge.',
    platform: 'Web (Wasm32)',
    tier: 'backend',
  },
};

function parseManifest(manifestPath) {
  const txt = fs.readFileSync(manifestPath, 'utf8');
  const version = (txt.match(/version:\s*"([^"]+)"/) || [])[1] || '0.0.0';
  const capsMatch = txt.match(/caps:\s*\[([^\]]*)\]/);
  const caps = capsMatch ? capsMatch[1].trim() : '';
  const allowFfi = /allow_ffi:\s*true/.test(txt) || /\bffi:\s*Ffi\s*\{/.test(txt);
  const deps = [];
  const depsBlock = (txt.match(/deps:\s*\[([\s\S]*?)\n\s*\]/) || [])[1] || '';
  for (const m of depsBlock.matchAll(/Dep\s*\{\s*name:\s*"([^"]+)"(?:\s*,\s*source:\s*\.([A-Za-z]+))?/g)) {
    deps.push({ name: m[1], source: m[2] || 'Workspace' });
  }
  return { version, caps, allowFfi, deps };
}

function slugify(name, used) {
  let base = name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || 'sym';
  if (!used.has(base)) {
    used.add(base);
    return base;
  }
  let n = 2;
  while (used.has(`${base}-${n}`)) n++;
  const slug = `${base}-${n}`;
  used.add(slug);
  return slug;
}

function cleanSignature(lines, startIdx, kind) {
  let parts = [];
  for (let i = startIdx; i < Math.min(startIdx + 12, lines.length); i++) {
    const raw = lines[i].replace(/\/\/.*$/, '').trim();
    if (!raw) break;
    parts.push(raw);
    if (kind === 'const' || kind === 'type') {
      if (raw.includes('=')) {
        // Keep const declarations concise (truncate long literal initializers)
        break;
      }
    } else if (raw.includes('{')) {
      break;
    }
    if (parts.join(' ').length > 220) break;
  }
  let sig = parts.join(' ').replace(/\s+/g, ' ').trim();
  if (kind === 'const' && sig.includes('=')) {
    sig = sig.slice(0, sig.indexOf('=')).trim();
  }
  const braceIdx = sig.indexOf('{');
  if (braceIdx !== -1 && kind !== 'const') {
    sig = sig.slice(0, braceIdx).trim();
  }
  return sig.length > 220 ? `${sig.slice(0, 217)}...` : sig;
}

function parseBloodFile(absPath, relPath, usedAnchors) {
  const txt = fs.readFileSync(absPath, 'utf8');
  const lines = txt.split(/\r?\n/);
  const symbols = [];
  let docBuf = [];

  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const trimmed = line.trim();

    if (trimmed.startsWith('///')) {
      docBuf.push(trimmed.slice(3).trim());
      continue;
    }
    if (trimmed.startsWith('@') || trimmed === '') {
      if (trimmed === '') docBuf = [];
      continue;
    }

    const m = line.match(/^pub\s+(struct|enum|service|layer|fn|const|type)\s+([A-Za-z_][A-Za-z0-9_.]*)/);
    if (m) {
      const kind = m[1];
      const name = m[2];
      const doc = docBuf.join(' ').replace(/\s+/g, ' ').trim();
      const signature = cleanSignature(lines, i, kind);
      const anchor = slugify(name, usedAnchors);
      symbols.push({
        kind,
        name,
        anchor,
        signature,
        doc: doc.length > 280 ? `${doc.slice(0, 277)}...` : doc,
        file: relPath,
        line: i + 1,
      });
    }
    docBuf = [];
  }

  return { loc: lines.length, symbols };
}

function countTests(absPath) {
  if (!fs.existsSync(absPath)) return { loc: 0, tests: 0, properties: 0 };
  const txt = fs.readFileSync(absPath, 'utf8');
  return {
    loc: txt.split(/\r?\n/).length,
    tests: (txt.match(/^test "/gm) || []).length,
    properties: (txt.match(/^test "property:/gm) || []).length,
  };
}

const orderedNames = [...PURE_ORDER, ...BACKEND_ORDER];
const packages = [];
const searchSymbols = [];

for (const pkgName of orderedNames) {
  const pkgDir = path.join(pkgRoot, pkgName);
  const manifestPath = path.join(pkgDir, 'package.blood');
  if (!fs.existsSync(manifestPath)) continue;

  const meta = PKG_META[pkgName] || {
    title: pkgName,
    tagline: '',
    platform: 'Unknown',
    tier: 'pure',
  };
  const manifest = parseManifest(manifestPath);
  const allBlood = fs.readdirSync(pkgDir).filter((f) => f.endsWith('.blood')).sort();
  const libFiles = allBlood.filter((f) => f !== 'package.blood' && !f.endsWith('_tests.blood'));
  const testFile = allBlood.find((f) => f.endsWith('_tests.blood'));

  const usedAnchors = new Set();
  const modules = [];
  let libLoc = 0;
  let symbolCount = 0;

  for (const fname of libFiles) {
    const abs = path.join(pkgDir, fname);
    const rel = `pkg/${pkgName}/${fname}`;
    const parsed = parseBloodFile(abs, rel, usedAnchors);
    libLoc += parsed.loc;
    symbolCount += parsed.symbols.length;
    modules.push({
      file: fname,
      path: rel,
      loc: parsed.loc,
      symbols: parsed.symbols,
    });

    // High-signal entries for Cmd+K search modal (types, services, layers, and key free fns)
    for (const s of parsed.symbols) {
      const isTypeOrEffect = ['struct', 'enum', 'service', 'layer'].includes(s.kind);
      const isTopFreeFn = s.kind === 'fn' && !s.name.includes('.') && !s.name.startsWith('priv_');
      if (isTypeOrEffect || (isTopFreeFn && s.doc)) {
        searchSymbols.push({
          pkg: pkgName,
          name: s.name,
          kind: s.kind,
          anchor: s.anchor,
          file: fname,
          doc: s.doc.slice(0, 120),
        });
      }
    }
  }

  const testStats = testFile
    ? countTests(path.join(pkgDir, testFile))
    : { loc: 0, tests: 0, properties: 0 };

  packages.push({
    name: pkgName,
    title: meta.title,
    tagline: meta.tagline,
    platform: meta.platform,
    tier: meta.tier,
    callback: meta.callback || null,
    version: manifest.version,
    caps: manifest.caps,
    allowFfi: manifest.allowFfi,
    deps: manifest.deps,
    libFileCount: libFiles.length,
    libLoc,
    testLoc: testStats.loc,
    testCount: testStats.tests,
    propertyCount: testStats.properties,
    symbolCount,
    modules,
  });
}

const outDir = path.join(siteDir, 'src', 'data');
fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(path.join(outDir, 'api-index.json'), JSON.stringify({ packages }, null, 2));

// Keep inline search JSON compact (prioritize types/services/layers, then free functions with docstrings)
const prioritySyms = searchSymbols.filter((s) => ['struct', 'enum', 'service', 'layer'].includes(s.kind));
const freeFnSyms = searchSymbols.filter((s) => s.kind === 'fn').slice(0, 160);
const compactSearch = [...prioritySyms, ...freeFnSyms];
fs.writeFileSync(path.join(outDir, 'api-search.json'), JSON.stringify(compactSearch));

const totalSyms = packages.reduce((a, p) => a + p.symbolCount, 0);
const totalPureLoc = packages.filter((p) => p.tier === 'pure').reduce((a, p) => a + p.libLoc, 0);
console.log(
  `gen-api-docs: ${packages.length} packages, ${totalPureLoc.toLocaleString('en-US')} pure lib LOC, ${totalSyms} pub symbols (${compactSearch.length} indexed for Cmd+K)`,
);
