import fs from 'node:fs';
import path from 'node:path';
import zlib from 'node:zlib';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const siteDir = path.resolve(__dirname, '..');
const repoRoot = path.resolve(siteDir, '..');
const pkgRoot = path.join(repoRoot, 'pkg');
const checkOnly = process.argv.includes('--check');
const requireTypeDocs = process.argv.includes('--require-type-docs');
const requireAllDocs = process.argv.includes('--require-all-docs');

const PURE_ORDER = [
  'fletch_core',
  'fletch_audio',
  'fletch_physics2d',
  'fletch_2d',
  'fletch_ui',
  'fletch_3d',
  'fletch_vk',
  'fletch_metal_core',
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
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'architecture',
    example: `let cam = fletch_core.Camera2D {
    offset: math.Vec2.new(640.0f32, 360.0f32),
    target: math.Vec2.ZERO,
    rotation: 0.0f32,
    zoom: 1.0f32,
}`,
  },
  fletch_audio: {
    title: 'Streaming Audio & DSP',
    tagline: 'Standalone WAV/FLAC/QOA/streaming Ogg & MP3 codecs, Mixer, priority voice stealing, 3D spatial voices, sub-bus ducking, procedural SFX, and Reverb/Chorus/SoftClip DSP.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'audio-input',
    example: `let chime = fletch_audio.load_sound_clip(fletch_audio.SoundClip.sfx(48000u32, .Coin))
fletch_audio.set_voice_stealing(true)
let _ = fletch_audio.play_sound_priority(chime, .Sfx, 0.8f32, 0.0f32, 1.0f32, false, 10)`,
  },
  fletch_physics2d: {
    title: '2D Collision & Physics',
    tagline: 'Zero-graphics 3-DOF PhysicsWorld2D, 3-tree DynamicBvh2D, 4-wide SIMD QuadBvh2D, anti-ghost Chain2D/TileGrid2D, 12-color SIMD TGS, joints, CCD, CharacterState2D, and FPS2 snapshots.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'simulation',
    example: `let cw = fletch_physics2d.CollisionWorld2D.new(512u64)
let pw = fletch_physics2d.PhysicsWorld2D.new(math.Vec2.new(0.0f32, 980.0f32))
let _ = pw.step_with_collision(mut cw, 1.0f32 / 60.0f32)`,
  },
  fletch_2d: {
    title: '2D Rendering & PostFX',
    tagline: 'service Draw, zero-alloc Batcher, shapes, textures, KTX2, Path2D vector AA, TrueType/CFF1/SDF/OpenType typography, WGSL 2D shaders, 16 PostFx presets, sprites, particles, and Framebuffer.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'rendering-2d',
    example: `fletch_2d.clear_background(fletch_core.SLATE)
fletch_2d.draw_circle(320, 180, 40.0f32, fletch_core.GOLD)
fletch_2d.draw_text("FLETCH", 16, 16, 16, fletch_core.RAYWHITE)`,
  },
  fletch_ui: {
    title: 'Immediate-Mode & Studio UI',
    tagline: 'Zero-global UiContext, widgets, modals, popups, gamepad focus ring, split panes, virtual lists, color picker, and multiline clipboard editor.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'ui-typography',
    example: `ui.begin_frame()
if fletch_ui.ui_button(mut ui, 1u32, btn_rect, "Play") {
    start_game()
}
ui.end_frame()`,
  },
  fletch_3d: {
    title: '3D Rendering, Models & Nav',
    tagline: 'service Draw3D, Camera3D, PBR GGX/clearcoat/SSS, CSM/PCSS shadows, Skybox3D/IBL, custom WGSL Shader3D, retained GpuMeshId, GPU skinning, glTF/OBJ, TerrainField, QEM LOD, IK, and NavMesh3D.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'rendering',
    example: `fletch_3d.begin_mode_3d(cam)
fletch_3d.draw_mesh_3d(mesh, math.Mat4.IDENTITY, fletch_core.TextureId.NONE, fletch_core.WHITE)
fletch_3d.end_mode_3d()`,
  },
  fletch_physics3d: {
    title: '3D Collision & Physics',
    tagline: 'QuadBvh3D, DynamicBvh3D, ghost-edge elimination, 8-wide SIMD hull SAT/GJK+EPA, bullet CCD, sleep islands, pure 3-phase island stepping, Ragdoll3D, XPBD Cloth3D, CharacterState3D, and FPS3 snapshots.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: 'simulation',
    example: `let step = pw.begin_island_step(1.0f32 / 60.0f32, 8u32)
if !step.early_exit {
    for i in 0..step.job_count {
        pw.island_jobs[i].solve()
    }
}
let _ = pw.finish_island_step(step)`,
  },
  fletch: {
    title: 'Umbrella & Headless Software',
    tagline: 'Thin integration package bundling the 4 core pure packages (fletch_core, fletch_2d, fletch_3d, fletch_physics2d) plus Headless.Software and 2D debug/particle bridges; fletch_audio, fletch_ui, and fletch_physics3d are opt-in siblings.',
    platform: 'Pure (All Targets)',
    tier: 'pure',
    tierLabel: 'Pure · Tier 1',
    guideSlug: '',
    example: `let checksum = provide { fletch.Headless.Software(128u32, 96u32) } {
    fletch_2d.clear_background(fletch_core.SLATE)
    fletch.Headless.checksum()
}`,
  },
  fletch_vk: {
    title: 'Shared Vulkan Renderer Core',
    tagline: 'Pure zero-FFI Vulkan ABI structs, event codes, and VkContext renderer core shared by fletch_linux and fletch_android via service VkSys.',
    platform: 'Pure (Shared Core)',
    tier: 'pure',
    tierLabel: 'Pure · Shared',
    guideSlug: 'backends',
  },
  fletch_metal_core: {
    title: 'Shared Metal Renderer Core',
    tagline: 'Pure zero-FFI Metal ABI structs, event codes, and MetalContext renderer core shared by fletch_mac and fletch_ios via service MetalSys.',
    platform: 'Pure (Shared Core)',
    tier: 'pure',
    tierLabel: 'Pure · Shared',
    guideSlug: 'backends',
  },
  fletch_mac: {
    title: 'macOS Metal & CoreAudio',
    tagline: 'AppKit window, CAMetalLayer 2D/3D renderer with 3-slot rings, activeEnc coalescing, async staging blits, GameController, and CoreAudio AudioUnit pull thread with hot-plug recovery.',
    platform: 'macOS arm64',
    tier: 'backend',
    tierLabel: 'Tier 1',
    guideSlug: 'backends',
    callback: 'fletch_mac_audio_pull_cb',
    example: `provide {
    fletch_mac.MacSys,
    fletch_mac.Window("App", 1280u32, 720u32),
    fletch_mac.CoreAudio(48000u32, false),
} {
    // game loop
}`,
  },
  fletch_ios: {
    title: 'iOS Metal & AudioUnit',
    tagline: 'UIKit + CAMetalLayer staticlib with epoch-tracked 3-slot dynamic mesh rings, UITouch (10), GCController, and CoreAudio AudioUnit pull thread with route/interruption recovery.',
    platform: 'iOS arm64 / Sim',
    tier: 'backend',
    tierLabel: 'Tier 2 Experimental',
    guideSlug: 'backends',
    callback: 'fletch_ios_audio_pull_cb',
  },
  fletch_linux: {
    title: 'Linux Vulkan & Wayland/X11',
    tagline: 'Vulkan 1.0 + shaderc with 3-frame command ring and linear staging arena, Wayland xdg-shell / X11 swapchains, evdev gamepads, and PulseAudio/ALSA pull thread.',
    platform: 'Linux x64',
    tier: 'backend',
    tierLabel: 'Tier 1',
    guideSlug: 'backends',
    callback: 'fletch_linux_audio_pull_cb',
  },
  fletch_android: {
    title: 'Android Vulkan & AAudio',
    tagline: 'ANativeWindow, Vulkan 1.0 + shaderc with 3-frame command ring, AInputEvent multi-touch/keys, and lock-free AAudio pull thread with disconnect recovery.',
    platform: 'Android arm64',
    tier: 'backend',
    tierLabel: 'Tier 2 Experimental',
    guideSlug: 'backends',
    callback: 'fletch_android_audio_pull_cb',
  },
  fletch_win: {
    title: 'Windows D3D11 & WASAPI',
    tagline: 'Win32 + Direct3D 11 (WARP fallback) with HLSL 5.0 shaders, 2D staging ring, XInput rumble, and event-driven WASAPI pull thread with IMMNotificationClient hot-plug.',
    platform: 'Windows x64',
    tier: 'backend',
    tierLabel: 'Tier 1',
    guideSlug: 'backends',
    callback: 'fletch_win_audio_pull_cb',
  },
  fletch_web: {
    title: 'Wasm32 WebGPU / WebGL2',
    tagline: 'Pure zero-FFI freestanding Wasm32 library (0 JS host imports) providing GpuPassCanvas / GpuPassCanvasLite, ABI-verified command streams, and AudioWorklet host bridge.',
    platform: 'Web (Wasm32)',
    tier: 'backend',
    tierLabel: 'Tier 1',
    guideSlug: 'backends',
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

function joinDocLines(buf) {
  const paras = [];
  let cur = [];
  for (const raw of buf) {
    const t = raw.trim();
    if (!t) {
      if (cur.length > 0) {
        paras.push(cur.join(' ').replace(/\s+/g, ' ').trim());
        cur = [];
      }
    } else {
      cur.push(t);
    }
  }
  if (cur.length > 0) paras.push(cur.join(' ').replace(/\s+/g, ' ').trim());
  return paras.join('\n\n');
}

function stripInlineComment(line) {
  let inStr = false;
  for (let i = 0; i < line.length - 1; i++) {
    const ch = line[i];
    if (ch === '\\' && inStr) {
      i++;
      continue;
    }
    if (ch === '"') inStr = !inStr;
    if (!inStr && ch === '/' && line[i + 1] === '/') {
      return line.slice(0, i);
    }
  }
  return line;
}

function cleanSignature(lines, startIdx, kind) {
  let sig = '';
  let depth = 0;
  let inEffectClause = false;
  let effectDepth = 0;
  let inStr = false;
  let done = false;

  for (let i = startIdx; i < Math.min(startIdx + 18, lines.length) && !done; i++) {
    const raw = stripInlineComment(lines[i]);
    if (!raw.trim() && i > startIdx) break;
    if (sig && !sig.endsWith(' ')) sig += ' ';
    for (let j = 0; j < raw.length; j++) {
      const ch = raw[j];
      if (ch === '\\' && inStr) {
        sig += ch;
        if (j + 1 < raw.length) sig += raw[++j];
        continue;
      }
      if (ch === '"') inStr = !inStr;
      if (!inStr) {
        if (ch === '{') {
          if (inEffectClause) {
            effectDepth++;
          } else if (kind === 'const' || kind === 'type') {
            depth++;
          } else {
            const before = sig.trimEnd();
            if (/\b(needs|fails)$/.test(before)) {
              inEffectClause = true;
              effectDepth = 1;
            } else {
              done = true;
              break;
            }
          }
        } else if (ch === '}') {
          if (inEffectClause) {
            effectDepth--;
            if (effectDepth === 0) inEffectClause = false;
          } else if (depth > 0) {
            depth--;
          }
        }
      }
      sig += ch;
    }
    if ((kind === 'const' || kind === 'type') && sig.includes('=') && depth === 0) break;
    if (sig.length > 520) break;
  }

  sig = sig.replace(/\s+/g, ' ').trim();
  if (kind === 'const') {
    const eq = sig.indexOf('=');
    if (eq !== -1) {
      const lhs = sig.slice(0, eq).trim();
      const rhs = sig.slice(eq + 1).trim();
      if (rhs.length <= 48 && !rhs.includes('[') && !rhs.includes('{') && !rhs.includes('"""')) {
        return `${lhs} = ${rhs}`;
      }
      return lhs;
    }
  }
  return sig.length > 480 ? `${sig.slice(0, 477)}...` : sig;
}

function extractBraceClause(sig, kw) {
  const re = new RegExp(`\\b${kw}\\s*\\{([^}]*)\\}`);
  const m = sig.match(re);
  if (!m) return [];
  return m[1].split(',').map((s) => s.trim()).filter(Boolean);
}

function parseBlockEnd(lines, startIdx) {
  let depth = 0;
  let opened = false;
  for (let i = startIdx; i < lines.length; i++) {
    const code = stripInlineComment(lines[i]);
    let inStr = false;
    for (let j = 0; j < code.length; j++) {
      const ch = code[j];
      if (inStr) {
        if (ch === '\\' && j + 1 < code.length) {
          j++;
        } else if (ch === '"') {
          inStr = false;
        }
        continue;
      }
      if (ch === '"') {
        inStr = true;
      } else if (ch === '{') {
        depth++;
        opened = true;
      } else if (ch === '}') {
        depth--;
        if (opened && depth <= 0) return i;
      }
    }
  }
  return -1;
}

function parseStructFields(lines, startIdx, endIdx) {
  const fields = [];
  let docBuf = [];
  for (let i = startIdx + 1; i < endIdx; i++) {
    const trimmed = lines[i].trim();
    if (trimmed.startsWith('///')) {
      docBuf.push(trimmed.slice(3));
      continue;
    }
    if (!trimmed || trimmed.startsWith('//') || trimmed.startsWith('@')) {
      if (!trimmed) docBuf = [];
      continue;
    }
    const clean = stripInlineComment(trimmed).replace(/,$/, '').trim();
    const m = clean.match(/^pub\s+([a-z_][a-z0-9_]*)\s*:\s*(.+)$/);
    if (m) {
      fields.push({
        name: m[1],
        type: m[2].trim(),
        ...(docBuf.length > 0 ? { doc: joinDocLines(docBuf) } : {}),
      });
    }
    docBuf = [];
  }
  return fields;
}

function parseEnumVariants(lines, startIdx, endIdx) {
  const variants = [];
  let docBuf = [];
  let depth = 0;
  for (let i = startIdx + 1; i < endIdx; i++) {
    const raw = lines[i];
    const trimmed = raw.trim();
    if (depth === 0 && trimmed.startsWith('///')) {
      docBuf.push(trimmed.slice(3));
      continue;
    }
    if (depth === 0 && (!trimmed || trimmed.startsWith('//') || trimmed.startsWith('@'))) {
      if (!trimmed) docBuf = [];
      continue;
    }
    const clean = stripInlineComment(trimmed).replace(/,$/, '').trim();
    if (depth === 0 && /^[A-Z][A-Za-z0-9_]*/.test(clean)) {
      const m = clean.match(/^([A-Z][A-Za-z0-9_]*)\s*(\(.*|\{.*)?$/);
      if (m) {
        const payload = (m[2] || '').trim();
        variants.push({
          name: m[1],
          ...(payload ? { payload } : {}),
          ...(docBuf.length > 0 ? { doc: joinDocLines(docBuf) } : {}),
        });
      }
      docBuf = [];
    }
    const code = stripInlineComment(raw);
    for (const ch of code) {
      if (ch === '{' || ch === '(') depth++;
      else if ((ch === '}' || ch === ')') && depth > 0) depth--;
    }
  }
  return variants;
}

function parseServiceOps(lines, startIdx, endIdx) {
  const ops = [];
  let docBuf = [];
  for (let i = startIdx + 1; i < endIdx; i++) {
    const trimmed = lines[i].trim();
    if (trimmed.startsWith('///')) {
      docBuf.push(trimmed.slice(3));
      continue;
    }
    if (!trimmed || trimmed.startsWith('//') || trimmed.startsWith('@')) {
      if (!trimmed) docBuf = [];
      continue;
    }
    const m = trimmed.match(/^fn\s+([A-Za-z_][A-Za-z0-9_]*)/);
    if (m) {
      const parts = [];
      let j = i;
      for (; j < endIdx && j < i + 6; j++) {
        const s = stripInlineComment(lines[j]).trim();
        if (!s) break;
        parts.push(s);
        if (s.includes(')') && (s.includes('->') || !lines[j + 1]?.trim().startsWith('->'))) break;
      }
      const sig = parts.join(' ').replace(/\s+/g, ' ').trim();
      const fails = extractBraceClause(sig, 'fails');
      ops.push({
        name: m[1],
        signature: sig,
        ...(fails.length ? { fails } : {}),
        ...(docBuf.length > 0 ? { doc: joinDocLines(docBuf) } : {}),
      });
      i = j;
    }
    docBuf = [];
  }
  return ops;
}

function parseLayerImplements(lines, startIdx) {
  const header = [];
  for (let i = startIdx; i < Math.min(startIdx + 6, lines.length); i++) {
    const s = stripInlineComment(lines[i]);
    header.push(s);
    if (s.includes('{')) break;
  }
  const flat = header.join(' ').replace(/\s+/g, ' ');
  const beforeBrace = flat.split('{')[0] || '';
  // Skip constructor parameter list `(...)` before locating the `: ServiceA, ServiceB` separator
  let parenDepth = 0;
  let colonIdx = -1;
  for (let i = 0; i < beforeBrace.length; i++) {
    const ch = beforeBrace[i];
    if (ch === '(') parenDepth++;
    else if (ch === ')' && parenDepth > 0) parenDepth--;
    else if (ch === ':' && parenDepth === 0) {
      colonIdx = i;
      break;
    }
  }
  if (colonIdx === -1) return [];
  return beforeBrace
    .slice(colonIdx + 1)
    .split(',')
    .map((s) => s.trim())
    .filter(Boolean);
}

function parseBloodFile(absPath, relPath, usedAnchors) {
  const txt = fs.readFileSync(absPath, 'utf8');
  const lines = txt.split(/\r?\n/);
  const symbols = [];
  const modDocBuf = [];
  let docBuf = [];
  let attrBuf = [];
  let pastHeader = false;

  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const trimmed = line.trim();

    if (!pastHeader) {
      if (trimmed.startsWith('//!')) {
        modDocBuf.push(trimmed.slice(3));
        continue;
      }
      if (trimmed === '' || trimmed.startsWith('namespace ')) continue;
      pastHeader = true;
    }

    if (trimmed.startsWith('///')) {
      docBuf.push(trimmed.slice(3));
      continue;
    }
    if (trimmed.startsWith('@')) {
      attrBuf.push(trimmed);
      continue;
    }
    if (trimmed === '') {
      docBuf = [];
      attrBuf = [];
      continue;
    }

    const m = line.match(/^pub\s+(struct|enum|service|layer|fn|const|type)\s+([A-Za-z_][A-Za-z0-9_.]*)/);
    if (m) {
      const kind = m[1];
      const name = m[2];
      const doc = joinDocLines(docBuf);
      const signature = cleanSignature(lines, i, kind);
      const anchor = slugify(name, usedAnchors);
      const sym = {
        kind,
        name,
        anchor,
        signature,
        doc,
        file: relPath,
        line: i + 1,
      };
      if (attrBuf.length > 0) sym.attrs = attrBuf.slice();

      if (kind === 'fn') {
        const dotIdx = name.lastIndexOf('.');
        if (dotIdx !== -1) sym.ownerType = name.slice(0, dotIdx);
        const needs = extractBraceClause(signature, 'needs');
        const fails = extractBraceClause(signature, 'fails');
        if (needs.length) sym.needs = needs;
        if (fails.length) sym.fails = fails;
      } else if (kind === 'struct' || kind === 'enum' || kind === 'service') {
        const endIdx = parseBlockEnd(lines, i);
        if (endIdx > i) {
          if (kind === 'struct') {
            const fields = parseStructFields(lines, i, endIdx);
            if (fields.length) sym.fields = fields;
            else sym.opaque = true;
          } else if (kind === 'enum') {
            const variants = parseEnumVariants(lines, i, endIdx);
            if (variants.length) sym.variants = variants;
          } else if (kind === 'service') {
            const ops = parseServiceOps(lines, i, endIdx);
            if (ops.length) sym.ops = ops;
          }
        }
      } else if (kind === 'layer') {
        const impls = parseLayerImplements(lines, i);
        if (impls.length) sym.implements = impls;
      }

      symbols.push(sym);
    }
    docBuf = [];
    attrBuf = [];
  }

  return { loc: lines.length, doc: joinDocLines(modDocBuf), symbols };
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
const serviceImplementors = new Map();

for (const pkgName of orderedNames) {
  const pkgDir = path.join(pkgRoot, pkgName);
  const manifestPath = path.join(pkgDir, 'package.blood');
  if (!fs.existsSync(manifestPath)) continue;

  const meta = PKG_META[pkgName] || {
    title: pkgName,
    tagline: '',
    platform: 'Unknown',
    tier: 'pure',
    tierLabel: 'Pure',
    guideSlug: '',
  };
  const manifest = parseManifest(manifestPath);
  const allBlood = fs.readdirSync(pkgDir).filter((f) => f.endsWith('.blood')).sort();
  const libFiles = allBlood.filter((f) => f !== 'package.blood' && !f.endsWith('_tests.blood'));
  const testFiles = allBlood.filter((f) => f.endsWith('_tests.blood'));

  const usedAnchors = new Set();
  const modules = [];
  let libLoc = 0;
  let symbolCount = 0;
  let docCount = 0;
  let typeDocCount = 0;
  let typeTotal = 0;

  for (const fname of libFiles) {
    const abs = path.join(pkgDir, fname);
    const rel = `pkg/${pkgName}/${fname}`;
    const parsed = parseBloodFile(abs, rel, usedAnchors);
    libLoc += parsed.loc;
    symbolCount += parsed.symbols.length;

    for (const s of parsed.symbols) {
      if (s.doc) docCount++;
      const isTypeOrEffect = ['struct', 'enum', 'service', 'layer'].includes(s.kind);
      if (isTypeOrEffect) {
        typeTotal++;
        if (s.doc) typeDocCount++;
      }
      if (s.kind === 'layer' && s.implements) {
        for (const iface of s.implements) {
          const shortKey = iface.includes('.') ? iface.split('.').pop() : iface;
          for (const key of new Set([iface, shortKey])) {
            const arr = serviceImplementors.get(key) || [];
            arr.push({ pkg: pkgName, name: s.name, anchor: s.anchor });
            serviceImplementors.set(key, arr);
          }
        }
      }
      const isPubFn = s.kind === 'fn' && !s.name.startsWith('priv_');
      if (isTypeOrEffect || isPubFn) {
        const docSummary = s.doc
          ? s.doc.split('\n\n')[0].slice(0, 140)
          : s.signature.slice(0, 140);
        searchSymbols.push({
          pkg: pkgName,
          name: s.name,
          kind: s.kind,
          anchor: s.anchor,
          file: fname,
          doc: docSummary,
        });
      }
    }

    modules.push({
      file: fname,
      path: rel,
      loc: parsed.loc,
      ...(parsed.doc ? { doc: parsed.doc } : {}),
      symbols: parsed.symbols,
    });
  }

  const testStats = testFiles.reduce(
    (acc, fname) => {
      const s = countTests(path.join(pkgDir, fname));
      return { loc: acc.loc + s.loc, tests: acc.tests + s.tests, properties: acc.properties + s.properties };
    },
    { loc: 0, tests: 0, properties: 0 },
  );

  packages.push({
    name: pkgName,
    title: meta.title,
    tagline: meta.tagline,
    platform: meta.platform,
    tier: meta.tier,
    tierLabel: meta.tierLabel,
    guideSlug: meta.guideSlug,
    ...(meta.example ? { example: meta.example } : {}),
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
    docCount,
    typeDocCount,
    typeTotal,
    modules,
  });
}

// Attach cross-package layer implementors to every `service` declaration
for (const pkg of packages) {
  for (const mod of pkg.modules) {
    for (const sym of mod.symbols) {
      if (sym.kind !== 'service') continue;
      const qual = `${pkg.name}.${sym.name}`;
      const hits = serviceImplementors.get(qual) || serviceImplementors.get(sym.name) || [];
      const seen = new Set();
      const dedup = hits.filter((h) => {
        const k = `${h.pkg}:${h.name}`;
        if (seen.has(k)) return false;
        seen.add(k);
        return true;
      });
      if (dedup.length > 0) sym.implementors = dedup;
    }
  }
}

function detectSourceRef() {
  try {
    const tag = execFileSync('git', ['describe', '--exact-match', '--tags', 'HEAD'], { cwd: repoRoot, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).trim();
    if (tag) return tag;
  } catch { /* not on an exact tag */ }
  try {
    const sha = execFileSync('git', ['rev-parse', 'HEAD'], { cwd: repoRoot, encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] }).trim();
    if (/^[0-9a-f]{40}$/.test(sha)) return sha;
  } catch { /* git unavailable */ }
  return 'main';
}

const sourceRef = detectSourceRef();
const outDir = path.join(siteDir, 'src', 'data');
const apiIndexJson = JSON.stringify({ sourceRef, packages }, null, 2);

const prioritySyms = searchSymbols.filter((s) => ['struct', 'enum', 'service', 'layer'].includes(s.kind));
const freeFnSyms = searchSymbols.filter((s) => s.kind === 'fn');
const compactSearch = [...prioritySyms, ...freeFnSyms];
const apiSearchJson = JSON.stringify(compactSearch);

const webSrcDir = path.join(repoRoot, 'pkg', 'fletch_web', 'web');
function measureAsset(filename) {
  const full = path.join(webSrcDir, filename);
  if (!fs.existsSync(full)) {
    throw new Error(`gen-api-docs: missing web host asset ${full}`);
  }
  const buf = fs.readFileSync(full);
  return { bytes: buf.length, gzBytes: zlib.gzipSync(buf, { level: 9 }).length };
}
const bridge = measureAsset('bridge.mjs');
const host = measureAsset('host.mjs');
const wgsl = measureAsset('wgsl.mjs');
const webgl2 = measureAsset('webgl2.mjs');
const demos = measureAsset('demos.mjs');
const worklet = measureAsset('audio_worklet.js');
const initialWebGpuBytes = bridge.bytes + host.bytes + wgsl.bytes + worklet.bytes;
const initialWebGpuGzBytes = bridge.gzBytes + host.gzBytes + wgsl.gzBytes + worklet.gzBytes;
const totalBytes = initialWebGpuBytes + webgl2.bytes + demos.bytes;
const totalGzBytes = initialWebGpuGzBytes + webgl2.gzBytes + demos.gzBytes;
const expectedWebSizesObj = {
  bridgeBytes: bridge.bytes,
  bridgeGzBytes: bridge.gzBytes,
  hostBytes: host.bytes,
  hostGzBytes: host.gzBytes,
  wgslBytes: wgsl.bytes,
  wgslGzBytes: wgsl.gzBytes,
  webgl2Bytes: webgl2.bytes,
  webgl2GzBytes: webgl2.gzBytes,
  demosBytes: demos.bytes,
  demosGzBytes: demos.gzBytes,
  audioWorkletBytes: worklet.bytes,
  audioWorkletGzBytes: worklet.gzBytes,
  initialWebGpuBytes,
  initialWebGpuGzBytes,
  totalBytes,
  totalGzBytes,
};
const webHostSizesJson = JSON.stringify(expectedWebSizesObj, null, 2) + '\n';

if (checkOnly) {
  // api-index.json and api-search.json are gitignored (generated by prebuild/dev);
  // validate committed web-host-sizes.json and prove kernel parity in CI.
  // Raw byte counts must match exactly; gzip counts allow small cross-zlib variance
  // (e.g. Node 22/24/26 zlib 1.3 vs 1.4 across Linux, macOS, and Windows).
  const webSizesPath = path.join(outDir, 'web-host-sizes.json');
  const actualRaw = fs.existsSync(webSizesPath) ? fs.readFileSync(webSizesPath, 'utf8') : null;
  let actualObj = null;
  try {
    actualObj = actualRaw ? JSON.parse(actualRaw) : null;
  } catch {
    actualObj = null;
  }
  const mismatches = [];
  if (!actualObj || typeof actualObj !== 'object' || Array.isArray(actualObj)) {
    mismatches.push('missing or invalid JSON');
  } else {
    const expKeys = Object.keys(expectedWebSizesObj);
    const actKeys = Object.keys(actualObj);
    if (expKeys.length !== actKeys.length || expKeys.some((k) => !Object.prototype.hasOwnProperty.call(actualObj, k))) {
      mismatches.push(`keys differ (expected ${expKeys.join(',')})`);
    }
    for (const k of expKeys) {
      const ev = expectedWebSizesObj[k];
      const av = actualObj[k];
      if (!Number.isInteger(av) || av < 0) {
        mismatches.push(`${k}=${av} (expected non-negative int ~${ev})`);
      } else if (k.endsWith('GzBytes')) {
        const tol = Math.max(64, Math.ceil(ev * 0.02));
        if (Math.abs(av - ev) > tol) {
          mismatches.push(`${k}=${av} (expected ${ev} ±${tol})`);
        }
      } else if (av !== ev) {
        mismatches.push(`${k}=${av} (expected ${ev})`);
      }
    }
    if (actualObj.initialWebGpuGzBytes !== actualObj.bridgeGzBytes + actualObj.hostGzBytes + actualObj.wgslGzBytes + actualObj.audioWorkletGzBytes) {
      mismatches.push('initialWebGpuGzBytes sum mismatch');
    }
    if (actualObj.totalGzBytes !== actualObj.initialWebGpuGzBytes + actualObj.webgl2GzBytes + actualObj.demosGzBytes) {
      mismatches.push('totalGzBytes sum mismatch');
    }
  }
  if (mismatches.length > 0) {
    console.error(`gen-api-docs --check: stale web-host-sizes.json (${mismatches.join('; ')}). Run: node site/scripts/gen-api-docs.mjs`);
    process.exit(1);
  }
  if (requireTypeDocs) {
    const missingTypes = [];
    for (const p of packages) {
      for (const m of p.modules) {
        for (const s of m.symbols) {
          if (['struct', 'enum', 'service', 'layer'].includes(s.kind) && !s.doc) {
            missingTypes.push(`${p.name}.${s.name} (${m.file}:${s.line})`);
          }
        }
      }
    }
    if (missingTypes.length > 0) {
      console.error(`gen-api-docs --require-type-docs: ${missingTypes.length} undocumented types/effects:\n  ${missingTypes.slice(0, 20).join('\n  ')}`);
      process.exit(1);
    }
  }
  if (requireAllDocs) {
    const missing = [];
    for (const p of packages) {
      for (const m of p.modules) {
        for (const s of m.symbols) {
          if (!s.doc) {
            missing.push(`${p.name}.${s.name} (${m.file}:${s.line})`);
          }
        }
      }
    }
    if (missing.length > 0) {
      console.error(`gen-api-docs --require-all-docs: ${missing.length} undocumented pub symbols:\n  ${missing.slice(0, 40).join('\n  ')}`);
      process.exit(1);
    }
  }
} else {
  const writeIfChanged = (filePath, nextContent) => {
    let prev = null;
    try {
      prev = fs.readFileSync(filePath, 'utf8');
    } catch (err) {
      if (!err || err.code !== 'ENOENT') throw err;
    }
    if (prev === nextContent) return;
    fs.writeFileSync(filePath, nextContent);
  };
  fs.mkdirSync(outDir, { recursive: true });
  writeIfChanged(path.join(outDir, 'api-index.json'), apiIndexJson);
  writeIfChanged(path.join(outDir, 'api-search.json'), apiSearchJson);
  writeIfChanged(path.join(outDir, 'web-host-sizes.json'), webHostSizesJson);
}

// Verify PROVED_KERNELS in fletch.ts matches ci/prove_kernels.txt (names and proved counts)
const proveTxtPath = path.join(repoRoot, 'ci', 'prove_kernels.txt');
let ciKernels = [];
const ciProvedCounts = new Map();
if (fs.existsSync(proveTxtPath)) {
  for (const rawLine of fs.readFileSync(proveTxtPath, 'utf8').split(/\r?\n/)) {
    const hashIdx = rawLine.indexOf('#');
    const fn = (hashIdx >= 0 ? rawLine.slice(0, hashIdx) : rawLine).trim();
    const comment = hashIdx >= 0 ? rawLine.slice(hashIdx + 1) : '';
    if (!fn) continue;
    ciKernels.push(fn);
    const pm = comment.match(/\bproved=(\d+)\b/);
    if (pm) ciProvedCounts.set(fn, Number(pm[1]));
  }
}
const fletchTsPath = path.join(outDir, 'fletch.ts');
if (ciKernels.length > 0 && fs.existsSync(fletchTsPath)) {
  const fletchTs = fs.readFileSync(fletchTsPath, 'utf8');
  const pkStart = fletchTs.indexOf('export const PROVED_KERNELS');
  const pkSlice = pkStart >= 0 ? fletchTs.slice(pkStart, fletchTs.indexOf('];', pkStart) + 2) : fletchTs;
  const siteEntries = [...pkSlice.matchAll(/\{\s*fn:\s*'([^']+)'[^}]*?\bproved:\s*(\d+)/g)].map((m) => ({
    fn: m[1],
    proved: Number(m[2]),
  }));
  const siteKernels = siteEntries.map((e) => e.fn);
  const ciSet = new Set(ciKernels);
  const siteSet = new Set(siteKernels);
  const missing = ciKernels.filter((k) => !siteSet.has(k));
  const extra = siteKernels.filter((k) => !ciSet.has(k));
  if (missing.length > 0 || extra.length > 0) {
    console.error(
      `gen-api-docs: PROVED_KERNELS drift vs CI (${ciKernels.length} CI, ${siteKernels.length} site): missing=[${missing.join(', ')}] extra=[${extra.join(', ')}]`,
    );
    process.exit(1);
  }
  const countDrift = [];
  for (const e of siteEntries) {
    if (ciProvedCounts.has(e.fn)) {
      const exp = ciProvedCounts.get(e.fn);
      if (e.proved !== exp) countDrift.push(`${e.fn}: site=${e.proved} ci=${exp}`);
    }
  }
  if (countDrift.length > 0) {
    console.error(
      `gen-api-docs: PROVED_KERNELS proved-count drift vs ci/prove_kernels.txt: ${countDrift.join(', ')}`,
    );
    process.exit(1);
  }
}

const totalSyms = packages.reduce((a, p) => a + p.symbolCount, 0);
const totalDocs = packages.reduce((a, p) => a + p.docCount, 0);
const totalPureLoc = packages.filter((p) => p.tier === 'pure').reduce((a, p) => a + p.libLoc, 0);
console.log(
  `gen-api-docs${checkOnly ? ' --check' : ''}: ${packages.length} packages, ${totalPureLoc.toLocaleString('en-US')} pure lib LOC, ${totalSyms} pub symbols (${totalDocs}/${totalSyms} = ${Math.round((totalDocs * 100) / Math.max(1, totalSyms))}% documented), ${compactSearch.length} indexed, bridge=${bridge.bytes}B (${bridge.gzBytes}B gz), prove=${ciKernels.length} synced`,
);
for (const p of packages) {
  const pct = Math.round((p.docCount * 100) / Math.max(1, p.symbolCount));
  const tpct = Math.round((p.typeDocCount * 100) / Math.max(1, p.typeTotal));
  console.log(`  ${p.name.padEnd(18)} docs=${String(p.docCount).padStart(3)}/${String(p.symbolCount).padEnd(3)} (${String(pct).padStart(3)}%)  types=${String(p.typeDocCount).padStart(3)}/${String(p.typeTotal).padEnd(3)} (${String(tpct).padStart(3)}%)`);
}
