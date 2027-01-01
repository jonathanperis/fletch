import wasmSizes from './wasm-sizes.json';
import webHostSizes from './web-host-sizes.json';

export interface BenchRow {
  label: string;
  sub: string;
  fletchVal: string;
  baselineVal: string;
  gain: string;
  barPct: number;
}

export interface BenchTab {
  id: string;
  label: string;
  headlineStamp: string;
  headlineCopy: string;
  leftHead: string;
  fletchHead: string;
  baselineHead: string;
  rows: BenchRow[];
}

export interface ProvedKernel {
  fn: string;
  module: string;
  proved: number;
  category: 'Physics' | 'Rendering & Anim' | 'World & Nav' | 'Cloth & Spatial';
  note: string;
}

export interface AbiField {
  name: string;
  type: string;
  offset: string;
  bytes: number;
  tone: 'mat' | 'cam' | 'pbr' | 'light' | 'geo' | 'col';
  note: string;
}

export interface AbiStruct {
  id: string;
  label: string;
  size: number;
  bindings: string;
  ruler: string[];
  fields: AbiField[];
}

export interface BackendTarget {
  pkg: string;
  platform: string;
  gpu: string;
  audio: string;
  input: string;
  ci: string;
}

export interface WasmDemo {
  id: 'arena' | 'lantern' | 'terra';
  tabLabel: string;
  title: string;
  sizeLabel: string;
  bytes: string;
  summary: string;
  controls: string;
  poster: string;
  wasm: string;
  source: string;
  actions: { id: string; label: string }[];
  snippet: string[];
}

export interface DocNavEntry {
  slug: string;
  title: string;
  section: 'Start' | 'Rendering & UI' | 'Physics & World' | 'Audio, Platform & Proof';
  order: number;
  shortDesc: string;
}

export interface ProductionMetric {
  label: string;
  value: string;
}

export interface ProductionShowcase {
  name: string;
  subtitle: string;
  description: string;
  liveUrl: string;
  editorUrl: string;
  repoUrl: string;
  metrics: ProductionMetric[];
}

const fmtKb = (b: number) => `${Math.round(b / 1000).toLocaleString('en-US')} KB`;
const fmtBytes = (b: number) => `${b.toLocaleString('en-US')} B`;

const arenaBytes = (wasmSizes as { arena?: number }).arena ?? 0;
const lanternBytes = (wasmSizes as { lantern?: number }).lantern ?? 0;
const hostRawBytes = webHostSizes.initialWebGpuBytes;
const hostGzBytes = webHostSizes.initialWebGpuGzBytes;
const maxWasmRowBytes = Math.max(wasmSizes.m15, arenaBytes, lanternBytes, wasmSizes.terra, wasmSizes.nebula, webHostSizes.totalBytes);
const wasmBarPct = (b: number) => Math.round((b / maxWasmRowBytes) * 1000) / 10;

export const WASM_METRICS = {
  arenaBytes,
  lanternBytes,
  m15Bytes: wasmSizes.m15,
  nebulaBytes: wasmSizes.nebula,
  terraBytes: wasmSizes.terra,
  bridgeBytes: webHostSizes.bridgeBytes,
  bridgeGzBytes: webHostSizes.bridgeGzBytes,
  hostBytes: webHostSizes.hostBytes,
  hostModuleGzBytes: webHostSizes.hostGzBytes,
  wgslBytes: webHostSizes.wgslBytes,
  webgl2Bytes: webHostSizes.webgl2Bytes,
  demosBytes: webHostSizes.demosBytes,
  audioWorkletBytes: webHostSizes.audioWorkletBytes,
  audioWorkletGzBytes: webHostSizes.audioWorkletGzBytes,
  hostRawBytes,
  hostGzBytes,
  hostTotalBytes: webHostSizes.totalBytes,
  hostTotalGzBytes: webHostSizes.totalGzBytes,
  arenaKb: fmtKb(arenaBytes),
  lanternKb: fmtKb(lanternBytes),
  m15Kb: fmtKb(wasmSizes.m15),
  nebulaKb: fmtKb(wasmSizes.nebula),
  terraKb: fmtKb(wasmSizes.terra),
  bridgeKb: fmtKb(webHostSizes.bridgeBytes),
  hostRawKb: fmtKb(hostRawBytes),
  hostGzKb: fmtKb(hostGzBytes),
  hostTotalKb: fmtKb(webHostSizes.totalBytes),
  hostTotalGzKb: fmtKb(webHostSizes.totalGzBytes),
  clangMajor: wasmSizes.clangMajor,
  lldMajor: wasmSizes.lldMajor,
} as const;

export const SITE_META = {
  name: 'Fletch',
  version: 'v0.1.0-beta.21',
  bloodVersion: '0.0.22',
  repoUrl: 'https://github.com/jonathanperis/fletch',
  releasesUrl: 'https://github.com/jonathanperis/fletch/releases',
  siteUrl: 'https://jonathanperis.dev/fletch/',
  authorName: 'Jonathan Peris',
  authorUrl: 'https://jonathanperis.dev/',
  authorGithub: 'https://github.com/jonathanperis',
  bmcUrl: 'https://buymeacoffee.com/jonathanperis',
  pixKey: '19362f78-50ac-49fc-ad02-a67527d15e5a',
  testCount: 664,
  propertyCount: 70,
  proofCount: 105,
  workloadCount: 91,
  sectionCount: 8,
} as const;

export const BENCH_TABS: BenchTab[] = [
  {
    id: 'metal',
    label: 'Metal 2D/3D',
    headlineStamp: '213 fps',
    headlineCopy: 'at 250k bunnies (1M verts/frame, 4.69 ms bulk / 8.15 ms per_quad) and 1,151 fps on 307.2k-tri retained GpuMeshId scenes on Apple M1 Metal (58ccee51). Bars scale within Fletch Metal workloads; cross-API Raylib 6.2 OpenGL figures are noted in docs/BENCHMARKS.md §3.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch metal',
    baselineHead: 'compare / fps',
    rows: [
      {
        label: '250k bunnies (bulk)',
        sub: '1M verts/frame · 3-slot warmed Metal ring',
        fletchVal: '4.69 ms',
        baselineVal: '8.15 ms per_quad',
        gain: '213 fps',
        barPct: 57.6,
      },
      {
        label: '250k bunnies (per_quad)',
        sub: '1M verts/frame · 3-slot warmed Metal ring',
        fletchVal: '8.15 ms',
        baselineVal: '4.69 ms bulk',
        gain: '123 fps',
        barPct: 100.0,
      },
      {
        label: '100k bunnies (bulk)',
        sub: '400k verts/frame',
        fletchVal: '1.57 ms',
        baselineVal: '3.36 ms per_quad',
        gain: '637 fps',
        barPct: 19.3,
      },
      {
        label: '50k bunnies (bulk)',
        sub: '200k verts/frame',
        fletchVal: '0.71 ms',
        baselineVal: '1.72 ms per_quad',
        gain: '1,410 fps',
        barPct: 8.7,
      },
      {
        label: '307.2k tris (GpuMeshId)',
        sub: '256k static + 51.2k shadow · retained vs stream',
        fletchVal: '0.87 ms',
        baselineVal: '1.01 ms stream',
        gain: '1,151 fps',
        barPct: 10.7,
      },
    ],
  },
  {
    id: 'head-to-head',
    label: 'Head-to-Head',
    headlineStamp: '1.19×',
    headlineCopy: 'slower than Jolt v5.7.0 (profilers/asserts OFF) on 3D raycasts and 1.42× slower than raw C on 50k quad batching (EPYC 9355P, commit c5193cae). Bars scale proportionally to 5.95× (worst ratio).',
    leftHead: 'workload (epyc 9355p, median)',
    fletchHead: 'fletch',
    baselineHead: 'competitor',
    rows: [
      {
        label: '2D pile_512 vs Box2D 3.2.0',
        sub: 'subStep=4 · 1T · 512/512 awake',
        fletchVal: '0.568 ms',
        baselineVal: '0.095 ms',
        gain: '5.95× slower',
        barPct: 100.0,
      },
      {
        label: '2D sleep_1024 vs Box2D 3.2.0',
        sub: 'O(1) all-asleep early-exit',
        fletchVal: '86.2 ns',
        baselineVal: '460.6 ns',
        gain: '5.34× early-exit',
        barPct: 3.1,
      },
      {
        label: '2D stack_10 vs Box2D 3.2.0',
        sub: '10-box stack · 1T',
        fletchVal: '3.119 µs',
        baselineVal: '1.146 µs',
        gain: '2.72× slower',
        barPct: 45.7,
      },
      {
        label: '2D raycast_2000 (Phys2D)',
        sub: 'vs Box2D 3.2.0 (1758 vs 1655 hits · unattributed delta)',
        fletchVal: '1,533.9 µs',
        baselineVal: '407.3 µs',
        gain: '3.77× slower',
        barPct: 63.4,
      },
      {
        label: '2D raycast_2000 (Coll2D)',
        sub: 'vs Box2D 3.2.0 (1758 vs 1655 hits · unattributed delta)',
        fletchVal: '643.8 µs',
        baselineVal: '407.3 µs',
        gain: '1.58× slower',
        barPct: 26.6,
      },
      {
        label: '3D pile_256 vs Jolt 5.7.0',
        sub: '4i active vs Jolt 1T asleep (1303 contacts)',
        fletchVal: '0.827 ms',
        baselineVal: '0.112 ms',
        gain: 'Jolt asleep',
        barPct: 0.0,
      },
      {
        label: '3D pile_512 (4i) vs Jolt 5.7.0',
        sub: '1T (Jolt 4T = 0.444 ms)',
        fletchVal: '1.490 ms',
        baselineVal: '0.616 ms',
        gain: '2.42× slower',
        barPct: 40.7,
      },
      {
        label: '3D sleep_512 vs Jolt 5.7.0',
        sub: 'O(1) all-asleep early-exit',
        fletchVal: '106.4 ns',
        baselineVal: '321.3 ns',
        gain: '3.02× early-exit',
        barPct: 5.6,
      },
      {
        label: '3D ragdoll_8x10 (1T) vs Jolt',
        sub: '0/80 asleep exact parity',
        fletchVal: '0.362 ms',
        baselineVal: '0.128 ms',
        gain: '2.82× slower',
        barPct: 47.4,
      },
      {
        label: '3D ragdoll_8x10 (4T c=1)',
        sub: '2.39× solve speedup · bit-exact',
        fletchVal: '0.218 ms',
        baselineVal: '0.111 ms',
        gain: '1.96× slower (4T)',
        barPct: 33.0,
      },
      {
        label: '3D pile_4x128 (4T c=1, 4i)',
        sub: '2.26× solve speedup · bit-exact',
        fletchVal: '0.959 ms',
        baselineVal: '0.623 ms',
        gain: '1.54× slower (4T)',
        barPct: 25.9,
      },
      {
        label: '3D pile_4x128 (4T c=1, 8i)',
        sub: '2.19× solve speedup · Jolt 10v/2p asleep 480/512',
        fletchVal: '1.148 ms',
        baselineVal: '0.343 ms',
        gain: '3.34× slower (4T)',
        barPct: 56.1,
      },
      {
        label: '3D raycast_2000 (Phys3D)',
        sub: 'vs Jolt 5.7.0 · exact parity',
        fletchVal: '394.1 µs',
        baselineVal: '331.2 µs',
        gain: '1.19× slower',
        barPct: 20.0,
      },
      {
        label: '3D raycast_2000 (Coll3D)',
        sub: '1.21× Phys3D · exact parity',
        fletchVal: '478.5 µs',
        baselineVal: '331.2 µs',
        gain: '1.44× slower',
        barPct: 24.3,
      },
      {
        label: 'RL-1 collision_100k vs RL 6.2',
        sub: 'exact hit parity (723/886)',
        fletchVal: '332.7 µs',
        baselineVal: '151.9 µs',
        gain: '2.19× slower',
        barPct: 36.8,
      },
      {
        label: 'RL-2a image_800x600 vs RL 6.2',
        sub: 'opaque clear + rect · exact sink',
        fletchVal: '0.054 ms',
        baselineVal: '0.039 ms',
        gain: '1.40× slower',
        barPct: 23.5,
      },
      {
        label: 'RL-3 batch_50k vs raw C',
        sub: 'sinf/cosf · exact sink',
        fletchVal: '0.707 ms',
        baselineVal: '0.499 ms',
        gain: '1.42× slower',
        barPct: 23.8,
      },
    ],
  },
  {
    id: 'collision',
    label: 'Collision',
    headlineStamp: '0.98 ms',
    headlineCopy: 'per frame for a unified 64-body 3D world (bodies, joints, mover, cloth, decals) on Apple M1 — plus 1.20 ms 2D / 1.97 ms 3D BVH traces (28× / 11× vs internal brute-force) and 3.04 ms exact f64 GJK-Raycast hulls. Bars scale proportionally to 97.84 ms (unified 100-frame workload; earlier-revision captures, docs/BENCHMARKS.md §5).',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'ref / unit',
    rows: [
      {
        label: 'CollisionWorld2D (2,000 rays)',
        sub: '256 static incl. Chain2D/TileGrid · 902/902',
        fletchVal: '1.20 ms',
        baselineVal: '33.65 ms',
        gain: '28× vs brute',
        barPct: 1.2,
      },
      {
        label: 'CollisionWorld3D (2,000 rays)',
        sub: '256 rotated static + 32 dyn · 655/655',
        fletchVal: '1.97 ms',
        baselineVal: '21.88 ms',
        gain: '11× vs brute',
        barPct: 2.0,
      },
      {
        label: 'GJK-Raycast (500 capsule hulls)',
        sub: 'exact f64 van den Bergen cast (docs/BENCHMARKS.md §5)',
        fletchVal: '3.04 ms',
        baselineVal: '1.97 ms CW3D',
        gain: 'hull500',
        barPct: 3.1,
      },
      {
        label: 'Bvh3D.raycast (2,000 rays)',
        sub: '2,304-tri torus · 2,000/2,000 hits',
        fletchVal: '3.37 ms',
        baselineVal: '75.87 ms',
        gain: '22.5× brute',
        barPct: 3.4,
      },
      {
        label: 'TerrainField.raycast (2,000)',
        sub: '64×64 (8,192 tris) · f64 DDA · 2,000 hits',
        fletchVal: '0.67 ms',
        baselineVal: '—',
        gain: '337 ns/ray',
        barPct: 0.7,
      },
      {
        label: 'Unified 3D World (64 × 100)',
        sub: 'bodies + joints + mover + cloth + decals',
        fletchVal: '97.84 ms',
        baselineVal: '0.978 ms/fr',
        gain: '16.3k contacts',
        barPct: 100.0,
      },
    ],
  },
  {
    id: 'physics',
    label: 'Physics',
    headlineStamp: '0.239 ms',
    headlineCopy: 'for PhysicsWorld2D.step_broadphase on 512 active boxes (13,248 contacts, 6.23× brute force) on EPYC 9355P — see Head-to-Head tab for pinned Box2D v3.2.0 and Jolt v5.7.0 comparisons and docs/BENCHMARKS.md §5 for subsystem microbenchmarks.',
    leftHead: 'workload (epyc 9355p / m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'ref / note',
    rows: [
      {
        label: 'PhysicsWorld2D.step_broadphase (512)',
        sub: 'EPYC 9355P · 13,248 contacts',
        fletchVal: '0.239 ms',
        baselineVal: '6.23× brute',
        gain: '0.239 ms/step',
        barPct: 18.1,
      },
      {
        label: 'PhysicsWorld2D + 128 joints',
        sub: 'Apple M1 · zero-alloc',
        fletchVal: '39.3 µs',
        baselineVal: '—',
        gain: 'zero-alloc',
        barPct: 3.0,
      },
      {
        label: 'PhysicsWorld3D.step (512 mixed)',
        sub: 'EPYC 9355P · 120,291 contacts',
        fletchVal: '1.318 ms',
        baselineVal: '—',
        gain: '1.318 ms/step',
        barPct: 100.0,
      },
      {
        label: 'Cloth3D XPBD (16×16 dihedral)',
        sub: 'EPYC 9355P · 8-wide SIMD colored solve',
        fletchVal: '0.352 ms',
        baselineVal: '—',
        gain: '0.352 ms/frame',
        barPct: 26.7,
      },
      {
        label: 'Ragdoll3D (8×10 humanoids)',
        sub: 'EPYC 9355P · 80 limbs, 72 joints (asleep f360)',
        fletchVal: '0.623 ms',
        baselineVal: '0.362 ms §2',
        gain: '80/80 sleep',
        barPct: 47.3,
      },
    ],
  },
  {
    id: 'world',
    label: 'World & AI',
    headlineStamp: '23.9 µs',
    headlineCopy: 'per NavMesh3D funnel path query across 932 rolling polygons with obstacles — plus 60.5 µs FlowField2D rebuilds and 0.070 ms 10k-box frustum culling (earlier-revision captures, docs/BENCHMARKS.md §5).',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'ref',
    rows: [
      {
        label: 'NavMesh3D (32×32 × 200)',
        sub: '932 polys + walls · 200/200 reached',
        fletchVal: '4.77 ms',
        baselineVal: '—',
        gain: '23.9 µs/query',
        barPct: 14.6,
      },
      {
        label: 'FlowField2D (64×64 × 200)',
        sub: 'multi-goal BFS vs GridAStar · 797,600 cells',
        fletchVal: '12.11 ms',
        baselineVal: '32.66 ms',
        gain: '2.70× vs A*',
        barPct: 37.1,
      },
      {
        label: 'step_flock_2d (512 × 100)',
        sub: 'SpatialGrid2D + FlowField2D boids',
        fletchVal: '18.79 ms',
        baselineVal: '—',
        gain: '187.9 µs/tick',
        barPct: 57.5,
      },
      {
        label: 'fletch_3d.cull_boxes (10k × 100)',
        sub: 'ZO [0,1] frustum planes · 5/0 proved',
        fletchVal: '6.97 ms',
        baselineVal: '—',
        gain: '0.070 ms/10k',
        barPct: 21.3,
      },
    ],
  },
  {
    id: 'audio',
    label: 'Audio',
    headlineStamp: '508.5×',
    headlineCopy: 'realtime mixing for 8 spatial 3D voices + QOA streaming — and 249.3× realtime with 8-comb reverb, chorus, and soft-clipper armed (bars scale proportionally to 4.02 ms longest render workload; earlier-revision captures, docs/BENCHMARKS.md §5).',
    leftHead: 'workload (48,128 stereo frames)',
    fletchHead: 'render',
    baselineHead: '1× realtime',
    rows: [
      {
        label: 'Mixer 8×3D + QOA stream',
        sub: 'equal-power pan, Doppler, occlusion LPF',
        fletchVal: '1.97 ms',
        baselineVal: '1002.7 ms',
        gain: '508.5× RT',
        barPct: 49.0,
      },
      {
        label: 'Reverb + Chorus + SoftClip',
        sub: '8-comb/4-AP + quadrature chorus + Padé',
        fletchVal: '4.02 ms',
        baselineVal: '1002.7 ms',
        gain: '249.3× RT',
        barPct: 100.0,
      },
      {
        label: 'InputReplay.to_bytes (1k)',
        sub: '44,020 B little-endian "FRPL" v1',
        fletchVal: '0.012 ms',
        baselineVal: '16.67 ms',
        gain: '83k frames/ms',
        barPct: 0.3,
      },
    ],
  },
  {
    id: 'wasm',
    label: 'Wasm32',
    headlineStamp: '0 imports',
    headlineCopy: `${WASM_METRICS.nebulaKb}–${WASM_METRICS.m15Kb} raw across 5 zero-import browser modules (initial WebGPU JS host: ${WASM_METRICS.hostRawKb} raw / ${WASM_METRICS.hostGzKb} gz; lazy WebGL2 + demos: ${WASM_METRICS.hostTotalKb} total raw).`,
    leftHead: 'artifact (--release --opt z, thinlto)',
    fletchHead: 'raw size',
    baselineHead: 'notes / share',
    rows: [
      {
        label: 'nebula_drift_web.wasm',
        sub: 'playable 3D canyon flyer · 0 imports',
        fletchVal: WASM_METRICS.nebulaKb,
        baselineVal: fmtBytes(wasmSizes.nebula),
        gain: '0 imports',
        barPct: wasmBarPct(wasmSizes.nebula),
      },
      {
        label: 'terra_bot_web.wasm',
        sub: 'full 3D sandbox + GJK/EPA · 0 imports',
        fletchVal: WASM_METRICS.terraKb,
        baselineVal: fmtBytes(wasmSizes.terra),
        gain: '0 imports',
        barPct: wasmBarPct(wasmSizes.terra),
      },
      {
        label: 'collision_arena_web.wasm',
        sub: '4-scene CCD / SAT / ragdoll · 0 imports',
        fletchVal: WASM_METRICS.arenaKb,
        baselineVal: fmtBytes(arenaBytes),
        gain: '0 imports',
        barPct: wasmBarPct(arenaBytes),
      },
      {
        label: 'lantern_hollow_web.wasm',
        sub: '2D craft · ShaderQuad2D + stencil · 0 imports',
        fletchVal: WASM_METRICS.lanternKb,
        baselineVal: fmtBytes(lanternBytes),
        gain: '0 imports',
        barPct: wasmBarPct(lanternBytes),
      },
      {
        label: 'fletch_web.wasm',
        sub: 'WebGPU + WebGL2 + 2D + PostFX · 0 imports',
        fletchVal: WASM_METRICS.m15Kb,
        baselineVal: fmtBytes(wasmSizes.m15),
        gain: '0 imports',
        barPct: wasmBarPct(wasmSizes.m15),
      },
      {
        label: 'WebGPU JS host (initial)',
        sub: 'bridge.mjs + host.mjs + wgsl.mjs + audio_worklet.js',
        fletchVal: WASM_METRICS.hostRawKb,
        baselineVal: `${WASM_METRICS.hostGzKb} gz`,
        gain: 'shared host',
        barPct: wasmBarPct(hostRawBytes),
      },
      {
        label: 'All JS host modules (incl. lazy)',
        sub: '+ lazy webgl2.mjs + demos.mjs',
        fletchVal: WASM_METRICS.hostTotalKb,
        baselineVal: `${WASM_METRICS.hostTotalGzKb} gz`,
        gain: 'fallback',
        barPct: wasmBarPct(webHostSizes.totalBytes),
      },
    ],
  },
];

export const ABI_STRUCTS: AbiStruct[] = [
  {
    id: 'uniforms3d',
    label: 'Uniforms3D · 400 B',
    size: 400,
    bindings: 'Metal [[buffer(1)]] · Vulkan set 0 binding 0 · D3D11 b0 · WebGPU @group(0) @binding(0) (512B dyn stride)',
    ruler: ['0x000', '0x060', '0x090', '0x110', '0x190'],
    fields: [
      { name: 'mvp[16]', type: 'mat4x4<f32>', offset: '0x000', bytes: 64, tone: 'mat', note: 'column-major ZO [0,1] clip transform' },
      { name: 'camera_pos', type: 'vec4<f32>', offset: '0x040', bytes: 16, tone: 'cam', note: 'xyz world eye · w packs PBR texture flags' },
      { name: 'ambient', type: 'vec4<f32>', offset: '0x050', bytes: 16, tone: 'cam', note: 'rgb ambient tint · w intensity' },
      { name: 'mat_albedo', type: 'vec4<f32>', offset: '0x060', bytes: 16, tone: 'pbr', note: 'linear RGBA base color factor' },
      { name: 'mat_pbr', type: 'vec4<f32>', offset: '0x070', bytes: 16, tone: 'pbr', note: 'metallic, roughness, specular, emissive_strength' },
      { name: 'mat_emissive', type: 'vec4<f32>', offset: '0x080', bytes: 16, tone: 'pbr', note: 'emissive rgb · w normal_scale' },
      { name: 'l0', type: '4 × vec4<f32>', offset: '0x090', bytes: 64, tone: 'light', note: 'light 0: Dir / Point / Spot + range + cone' },
      { name: 'l1', type: '4 × vec4<f32>', offset: '0x0D0', bytes: 64, tone: 'light', note: 'light 1: Dir / Point / Spot + range + cone' },
      { name: 'l2', type: '4 × vec4<f32>', offset: '0x110', bytes: 64, tone: 'light', note: 'light 2: Dir / Point / Spot + range + cone' },
      { name: 'l3', type: '4 × vec4<f32>', offset: '0x150', bytes: 64, tone: 'light', note: 'light 3 (+12 lights via ExtraLights3D = 16 total); l3_cone[3] (0x18C) carries the internal HDR flag' },
    ],
  },
  {
    id: 'ext3d',
    label: 'Ext3DUniforms · 960 B',
    size: 960,
    bindings: 'Metal [[buffer(4)]] VS / [[buffer(2)]] FS (c3d: 3) · Vulkan set 1 binding 7 · D3D11 b2 (c3d: b3) · WebGPU @group(2) @binding(2) (c3d: @group(0) @binding(3)) · WebGL2 u_ext[60]',
    ruler: ['0x000', '0x050', '0x0A0', '0x0B0', '0x3B0', '0x3C0'],
    fields: [
      { name: 'pbr_ext', type: 'vec4<f32>', offset: '0x000', bytes: 16, tone: 'pbr', note: 'shading_model, clearcoat, cc_roughness, sss_strength' },
      { name: 'sss_color_wrap', type: 'vec4<f32>', offset: '0x010', bytes: 16, tone: 'pbr', note: 'SSS tint rgb · w wrap factor' },
      { name: 'fog_color_mode', type: 'vec4<f32>', offset: '0x020', bytes: 16, tone: 'cam', note: 'fog rgb · w fog mode' },
      { name: 'fog_params', type: 'vec4<f32>', offset: '0x030', bytes: 16, tone: 'cam', note: 'start, end, density, height_falloff' },
      { name: 'fog_height', type: 'vec4<f32>', offset: '0x040', bytes: 16, tone: 'cam', note: 'base_height, height_density, max_opacity, sky_blend' },
      { name: 'light_vp1', type: 'mat4x4<f32>', offset: '0x050', bytes: 64, tone: 'mat', note: 'cascade 1 shadow matrix' },
      { name: 'csm_params', type: 'vec4<f32>', offset: '0x090', bytes: 16, tone: 'mat', note: 'enabled, split_dist, pcss_radius, cascade1_bias' },
      { name: 'extra_meta', type: 'vec4<f32>', offset: '0x0A0', bytes: 16, tone: 'light', note: 'extra light count, specular IOR · zw pad / viewport' },
      { name: 'extra_lights', type: '12 × 4 × vec4<f32>', offset: '0x0B0', bytes: 768, tone: 'light', note: '12 additional Dir / Point / Spot lights' },
      { name: 'sheen_color_rough', type: 'vec4<f32>', offset: '0x3B0', bytes: 16, tone: 'col', note: 'Charlie sheen linear rgb · w roughness' },
    ],
  },
  {
    id: 'shader3dscene',
    label: 'Shader3DSceneUniforms · 480 B',
    size: 480,
    bindings: 'Metal VS [[buffer(1)]] / FS [[buffer(0)]] · Vulkan set 0 binding 0 · D3D11 register(b0) · WebGPU @group(0) @binding(0) · WebGL2 u3d_* uniforms',
    ruler: ['0x000', '0x040', '0x080', '0x0C0', '0x120', '0x1E0'],
    fields: [
      { name: 'vp', type: 'mat4x4<f32>', offset: '0x000', bytes: 64, tone: 'mat', note: 'view-projection matrix' },
      { name: 'model', type: 'mat4x4<f32>', offset: '0x040', bytes: 64, tone: 'mat', note: 'object-to-world matrix' },
      { name: 'light_vp', type: 'mat4x4<f32>', offset: '0x080', bytes: 64, tone: 'mat', note: 'shadow map light matrix' },
      { name: 'camera_pos', type: 'vec4<f32>', offset: '0x0C0', bytes: 16, tone: 'cam', note: 'world eye xyz · w time_sec' },
      { name: 'light_dir', type: 'vec4<f32>', offset: '0x0D0', bytes: 16, tone: 'light', note: 'primary light dir xyz · w shadow_strength' },
      { name: 'light_color', type: 'vec4<f32>', offset: '0x0E0', bytes: 16, tone: 'light', note: 'primary light rgb · w ambient_strength' },
      { name: 'fog_color', type: 'vec4<f32>', offset: '0x0F0', bytes: 16, tone: 'cam', note: 'fog tint rgb · w mode' },
      { name: 'fog_params', type: 'vec4<f32>', offset: '0x100', bytes: 16, tone: 'cam', note: 'start, end, density, height' },
      { name: 'env_params', type: 'vec4<f32>', offset: '0x110', bytes: 16, tone: 'pbr', note: 'hdr_max, shadow_bias, inv_shadow_size, fog_height_falloff' },
      { name: 'rig_lights', type: '12 × vec4<f32>', offset: '0x120', bytes: 192, tone: 'light', note: 'packed rig lights for custom WGSL' },
    ],
  },
  {
    id: 'skybox',
    label: 'SkyboxUniforms · 128 B',
    size: 128,
    bindings: 'Metal [[buffer(0)]] · Vulkan set 1 binding 3 · D3D11 sky b2 · WebGPU @group(0) @binding(0) (192 B w/ sky env) · WebGL2 u_sky[12]',
    ruler: ['0x00', '0x40', '0x50', '0x60', '0x70', '0x80'],
    fields: [
      { name: 'inv_vp', type: 'mat4x4<f32>', offset: '0x00', bytes: 64, tone: 'mat', note: 'inverse view-projection ray unproject' },
      { name: 'cam_pos', type: 'vec4<f32>', offset: '0x40', bytes: 16, tone: 'cam', note: 'world eye position xyz · w flags' },
      { name: 'fx_params', type: 'vec4<f32>', offset: '0x50', bytes: 16, tone: 'pbr', note: 'star_density, aurora_strength, time_sec, elevation_bias' },
      { name: 'aurora_a', type: 'vec4<f32>', offset: '0x60', bytes: 16, tone: 'col', note: 'primary aurora ribbon tint & intensity' },
      { name: 'aurora_b', type: 'vec4<f32>', offset: '0x70', bytes: 16, tone: 'col', note: 'secondary aurora ribbon tint & falloff' },
    ],
  },
  {
    id: 'vertex3d',
    label: 'Vertex3D · 36 B',
    size: 36,
    bindings: 'Metal [[buffer(0)]] · Vulkan loc 0..3 · D3D11 IA slot 0 · WebGPU vertex attr 0..3',
    ruler: ['0x00', '0x0C', '0x18', '0x20', '0x24'],
    fields: [
      { name: 'pos', type: 'vec3<f32>', offset: '0x00', bytes: 12, tone: 'geo', note: 'local/world XYZ position' },
      { name: 'normal', type: 'vec3<f32>', offset: '0x0C', bytes: 12, tone: 'mat', note: 'unit outward surface normal' },
      { name: 'uv', type: 'vec2<f32>', offset: '0x18', bytes: 8, tone: 'pbr', note: 'primary texture coordinates' },
      { name: 'color', type: 'u32 (RGBA8)', offset: '0x20', bytes: 4, tone: 'col', note: 'packed little-endian vertex tint' },
    ],
  },
  {
    id: 'instance3d',
    label: 'Instance3D · 80 B',
    size: 80,
    bindings: 'Metal MTLBuffer · Vulkan SSBO · D3D11 StructuredBuffer · WebGPU stepMode:"instance" · WebGL2 divisor',
    ruler: ['0x00', '0x10', '0x20', '0x30', '0x50'],
    fields: [
      { name: 'model_x', type: 'vec4<f32>', offset: '0x00', bytes: 16, tone: 'mat', note: 'column 0 of instance model matrix' },
      { name: 'model_y', type: 'vec4<f32>', offset: '0x10', bytes: 16, tone: 'mat', note: 'column 1 of instance model matrix' },
      { name: 'model_z', type: 'vec4<f32>', offset: '0x20', bytes: 16, tone: 'mat', note: 'column 2 of instance model matrix' },
      { name: 'model_w', type: 'vec4<f32>', offset: '0x30', bytes: 16, tone: 'cam', note: 'column 3 (translation + w=1)' },
      { name: 'tint', type: 'vec4<f32>', offset: '0x40', bytes: 16, tone: 'col', note: 'normalized per-instance RGBA multiplier' },
    ],
  },
];

export const PROVED_KERNELS: ProvedKernel[] = [
  { fn: 'fletch_3d.bvh_raycast_min_t', module: 'bvh.blood', proved: 33, category: 'World & Nav', note: 'iterative 64-slot traversal' },
  { fn: 'fletch_2d.ParticleEmitter2D.update', module: 'particles2d.blood', proved: 9, category: 'Rendering & Anim', note: 'swap-remove update loop' },
  { fn: 'fletch_3d.skin_mesh_into', module: 'anim.blood', proved: 30, category: 'Rendering & Anim', note: '4-bone LBS + cofactor normals' },
  { fn: 'fletch_3d.blend_morph_targets_into', module: 'anim.blood', proved: 22, category: 'Rendering & Anim', note: 'zero-alloc morph blend' },
  { fn: 'fletch_3d.cull_boxes', module: 'frustum.blood', proved: 5, category: 'Rendering & Anim', note: 'ZO [0,1] frustum cull' },
  { fn: 'fletch_core.GridAStar.find_path', module: 'tilemap.blood', proved: 40, category: 'World & Nav', note: 'indexed binary heap A*' },
  { fn: 'fletch_physics2d.sort_contacts_canonical_2d', module: 'physics2d.blood', proved: 13, category: 'Physics', note: 'canonical 2D contact ordering sort' },
  { fn: 'fletch_physics2d.pw2d_sort_pair_keys', module: 'physics2d.blood', proved: 11, category: 'Physics', note: '2D broadphase pair-key insertion sort' },
  { fn: 'fletch_physics2d.pw2d_sort_contact_pairs', module: 'physics2d.blood', proved: 9, category: 'Physics', note: '2D contact-pair deterministic sort' },
  { fn: 'fletch_physics2d.pw2d_refresh_counts', module: 'physics2d.blood', proved: 4, category: 'Physics', note: 'body count refresh loop' },
  { fn: 'fletch_physics2d.physics2d_narrowphase_brute', module: 'physics2d.blood', proved: 12, category: 'Physics', note: 'O(N²) fallback loop' },
  { fn: 'fletch_core.SpatialGrid2D.rebuild', module: 'spatial.blood', proved: 59, category: 'Cloth & Spatial', note: 'counting-sort CSR build' },
  { fn: 'fletch_core.SpatialGrid2D.query_pairs', module: 'spatial.blood', proved: 36, category: 'Cloth & Spatial', note: 'flat pair emission' },
  { fn: 'fletch_core.SpatialGrid2D.query_active_pairs', module: 'spatial.blood', proved: 44, category: 'Cloth & Spatial', note: 'active-body pair query' },
  { fn: 'fletch_core.SpatialGrid2D.query_aabb', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'region box query' },
  { fn: 'fletch_core.SpatialGrid2D.query_radius', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'radius circle query' },
  { fn: 'fletch_2d.step_sprite_animators', module: 'sprite_anim.blood', proved: 5, category: 'Rendering & Anim', note: 'batch flipbook tick' },
  { fn: 'fletch_core.TransformGraph3D.update_world_transforms', module: 'scene.blood', proved: 29, category: 'Rendering & Anim', note: 'dirty-pruned hierarchy pass' },
  { fn: 'fletch_2d.FlowField2D.build_from_goals', module: 'nav.blood', proved: 122, category: 'World & Nav', note: 'multi-goal BFS + gradients' },
  { fn: 'fletch_2d.step_flock_2d', module: 'nav.blood', proved: 22, category: 'World & Nav', note: 'spatial boids steering' },
  { fn: 'fletch_3d.terrain_build_grid_into', module: 'terrain.blood', proved: 70, category: 'World & Nav', note: 'chunk mesh builder' },
  { fn: 'fletch_3d.cull_terrain_chunks', module: 'terrain.blood', proved: 5, category: 'World & Nav', note: 'frustum chunk culling' },
  { fn: 'fletch_3d.solve_fabrik_3d', module: 'ik.blood', proved: 67, category: 'Rendering & Anim', note: 'pole-stabilized FABRIK IK' },
  { fn: 'fletch_2d.trail2d_build_mesh_into', module: 'trails2d.blood', proved: 66, category: 'Rendering & Anim', note: 'tapered 2D strip builder' },
  { fn: 'fletch_3d.ribbon3d_build_mesh_into', module: 'trails3d.blood', proved: 50, category: 'Rendering & Anim', note: 'camera-facing 3D ribbon' },
  { fn: 'fletch_physics3d.terrain_collide_capsule_cells', module: 'terrain_capsule.blood', proved: 43, category: 'World & Nav', note: 'direct heightfield capsule' },
  { fn: 'fletch_3d.gen_prop_scatter', module: 'terrain.blood', proved: 8, category: 'World & Nav', note: 'slope/spacing prop scatter' },
  { fn: 'fletch_3d.decal_build_terrain_mesh_into', module: 'decal.blood', proved: 76, category: 'World & Nav', note: 'terrain-conforming decals' },
  { fn: 'fletch_physics3d.physics3d_integrate_ex', module: 'physics3d.blood', proved: 46, category: 'Physics', note: '3D rigid-body integration loop' },
  { fn: 'fletch_physics3d.physics3d_sap_pairs', module: 'physics3d.blood', proved: 43, category: 'Physics', note: 'sweep-and-prune broadphase' },
  { fn: 'fletch_physics3d.physics3d_solve_contacts', module: 'physics3d.blood', proved: 80, category: 'Physics', note: 'accumulated impulse solver' },
  { fn: 'fletch_physics3d.physics3d_solve_joints', module: 'physics3d.blood', proved: 10, category: 'Physics', note: 'coupled 3D constraint loop' },
  { fn: 'fletch_physics3d.solve_single_joint_vel_ex', module: 'physics3d.blood', proved: 46, category: 'Physics', note: 'extended joint velocity + PD servo kernel' },
  { fn: 'fletch_physics3d.project_single_joint_pos', module: 'physics3d.blood', proved: 26, category: 'Physics', note: 'position projection kernel' },
  { fn: 'fletch_3d.blend_skeleton_poses_into', module: 'anim.blood', proved: 17, category: 'Rendering & Anim', note: 'masked slerp pose blend' },
  { fn: 'fletch_3d.lod_accumulate_quadrics', module: 'lod.blood', proved: 19, category: 'Rendering & Anim', note: 'Garland-Heckbert QEM sum' },
  { fn: 'fletch_3d.nav3d_compute_poly_bounds', module: 'nav3d.blood', proved: 11, category: 'World & Nav', note: 'NavPoly3D AABBs & centers' },
  { fn: 'fletch_physics3d.cloth_xpbd_predict', module: 'cloth.blood', proved: 10, category: 'Cloth & Spatial', note: 'XPBD Euler prediction' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_constraints', module: 'cloth.blood', proved: 5, category: 'Cloth & Spatial', note: 'XPBD Gauss-Seidel solve' },
  { fn: 'fletch_physics3d.cloth_solve_one_constraint', module: 'cloth.blood', proved: 6, category: 'Cloth & Spatial', note: 'XPBD inner constraint kernel' },
  { fn: 'fletch_physics3d.gjk3d_support_index', module: 'gjk3d.blood', proved: 4, category: 'Physics', note: 'convex hull support vertex' },
  { fn: 'fletch_physics3d.convex_hull_world_aabb', module: 'gjk3d.blood', proved: 11, category: 'Physics', note: 'build-time + query_aabb hull AABB' },
  { fn: 'fletch_physics3d.epa_find_closest_face', module: 'gjk3d.blood', proved: 5, category: 'Physics', note: 'EPA min-distance face scan' },
  { fn: 'fletch_physics3d.epa_vis_has_edge', module: 'gjk3d.blood', proved: 3, category: 'Physics', note: 'EPA horizon edge lookup' },
  { fn: 'fletch_physics3d.collision3d_bvh_ray_candidates', module: 'collision3d.blood', proved: 16, category: 'Cloth & Spatial', note: 'static BVH ray candidate scan' },
  { fn: 'fletch_physics3d.collision3d_bvh_aabb_candidates', module: 'collision3d.blood', proved: 16, category: 'Cloth & Spatial', note: 'static BVH AABB candidate scan' },
  { fn: 'fletch_physics3d.collision3d_sap_pair_candidates', module: 'collision3d.blood', proved: 9, category: 'Cloth & Spatial', note: 'dynamic SAP overlap pair scan' },
  { fn: 'fletch_physics2d.collision2d_bvh_ray_candidates', module: 'collision2d.blood', proved: 16, category: 'Cloth & Spatial', note: '2D static BVH ray candidate scan' },
  { fn: 'fletch_physics2d.collision2d_bvh_aabb_candidates', module: 'collision2d.blood', proved: 16, category: 'Cloth & Spatial', note: '2D static BVH AABB candidate scan' },
  { fn: 'fletch_physics2d.collision2d_sap_pair_candidates', module: 'collision2d.blood', proved: 9, category: 'Cloth & Spatial', note: '2D dynamic SAP overlap pair scan' },
  { fn: 'fletch_physics3d.world3d_count_body_contacts', module: 'world_synergy3d.blood', proved: 15, category: 'Physics', note: 'body-body + body-world contact count' },
  { fn: 'fletch_3d.validate_gpu_mesh_indices', module: 'render3d.blood', proved: 3, category: 'Rendering & Anim', note: 'retained GpuMeshId index bounds' },
  { fn: 'fletch_2d.agx_tonemap_buffer', module: 'postfx.blood', proved: 26, category: 'Rendering & Anim', note: 'linear HDR AgX tonemap kernel' },
  { fn: 'fletch_3d.eval_pbr_ggx_fog_batch', module: 'render3d.blood', proved: 12, category: 'Rendering & Anim', note: 'GGX + clearcoat + SSS + fog batch' },
  { fn: 'fletch_ui.ui_compute_virtual_row_rects', module: 'ui_studio.blood', proved: 5, category: 'Rendering & Anim', note: 'virtualized Studio list row rects' },
  { fn: 'fletch_3d.meshopt_reconstruct_vertex_plane', module: 'meshopt.blood', proved: 8, category: 'Rendering & Anim', note: 'EXT_meshopt vertex plane decode' },
  { fn: 'fletch_2d.srgb_rgba8_to_linear_batch', module: 'textures.blood', proved: 18, category: 'Rendering & Anim', note: 'sRGB-to-linear batch decode' },
  { fn: 'fletch_audio.audio_apply_bus_gain_ramp_stereo', module: 'audio.blood', proved: 16, category: 'Rendering & Anim', note: 'stereo bus gain ramp kernel' },
  { fn: 'fletch_2d.fb_blend_span_alpha_simd', module: 'framebuffer.blood', proved: 51, category: 'Rendering & Anim', note: 'portable SIMD alpha span blend' },
  { fn: 'fletch_audio.audio_mix_accumulate_simd', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'portable SIMD stereo mix accumulate' },
  { fn: 'fletch_2d.glyph_scanline_accumulate_band', module: 'ttf.blood', proved: 4, category: 'Rendering & Anim', note: 'analytic glyph scanline band' },
  { fn: 'fletch_2d.path2d_tessellate_stroke_quads', module: 'path2d.blood', proved: 25, category: 'Rendering & Anim', note: 'joined Path2D stroke quads' },
  { fn: 'fletch_physics3d.collision3d_dyn_bvh_aabb_candidates', module: 'collision3d.blood', proved: 13, category: 'Cloth & Spatial', note: 'paired-child dynamic BVH AABB scan' },
  { fn: 'fletch_physics3d.wide_support_x8', module: 'gjk3d.blood', proved: 13, category: 'Physics', note: '8-wide SIMD hull support index' },
  { fn: 'fletch_physics3d.physics3d_recycle_contacts_x8', module: 'physics3d.blood', proved: 43, category: 'Physics', note: '8-wide dirty-pose contact recycle' },
  { fn: 'fletch_physics3d.sphere_clears_hull_x8', module: 'gjk3d.blood', proved: 17, category: 'Physics', note: '8-wide SIMD sphere-hull reject' },
  { fn: 'fletch_physics3d.quad_bvh3d_query_aabb', module: 'quad_bvh3d.blood', proved: 18, category: 'Cloth & Spatial', note: '4-wide SIMD QuadBvh3D AABB traversal' },
  { fn: 'fletch_physics3d.quad_bvh3d_query_ray', module: 'quad_bvh3d.blood', proved: 35, category: 'Cloth & Spatial', note: '4-wide SIMD QuadBvh3D ray traversal' },
  { fn: 'fletch_physics3d.physics3d_solve_aosoa_block_x8', module: 'physics3d_tgs.blood', proved: 218, category: 'Physics', note: 'AoSoA 8-wide SIMD TGS block solver' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_color_x8', module: 'cloth.blood', proved: 71, category: 'Cloth & Spatial', note: '8-wide SIMD colored XPBD cloth solver' },
  { fn: 'fletch_physics3d.physics3d_integrate_vel', module: 'physics3d.blood', proved: 32, category: 'Physics', note: 'TGS velocity & axis-lock integration' },
  { fn: 'fletch_physics3d.physics3d_integrate_pos', module: 'physics3d.blood', proved: 23, category: 'Physics', note: 'TGS position & quat integration' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_dihedral_bend', module: 'cloth.blood', proved: 45, category: 'Cloth & Spatial', note: 'dihedral XPBD bending kernel' },
  { fn: 'fletch_physics3d.hull_clip_faces_into', module: 'physics3d_tgs.blood', proved: 4, category: 'Physics', note: 'face-to-face hull clipping kernel' },
  { fn: 'fletch_physics3d.ContactManifoldCache3D.store_point', module: 'physics3d_tgs.blood', proved: 38, category: 'Physics', note: '8-probe manifold cache insert' },
  { fn: 'fletch_physics3d.ContactManifoldCache3D.lookup_point', module: 'physics3d_tgs.blood', proved: 32, category: 'Physics', note: '8-probe manifold cache lookup' },
  { fn: 'fletch_physics2d.dyn_bvh2d_query_aabb', module: 'dyn_bvh2d.blood', proved: 14, category: 'Physics', note: '3-tree DynamicBvh2D AABB query' },
  { fn: 'fletch_physics2d.dyn_bvh2d_query_ray', module: 'dyn_bvh2d.blood', proved: 14, category: 'Physics', note: '3-tree DynamicBvh2D ray query' },
  { fn: 'fletch_physics2d.quad_bvh2d_query_aabb', module: 'dyn_bvh2d.blood', proved: 18, category: 'Physics', note: '4-wide SIMD QuadBvh2D AABB query' },
  { fn: 'fletch_physics2d.quad_bvh2d_query_ray', module: 'dyn_bvh2d.blood', proved: 18, category: 'Physics', note: '4-wide SIMD QuadBvh2D ray query' },
  { fn: 'fletch_physics2d.ContactManifoldCache2D.lookup_point', module: 'physics2d_tgs.blood', proved: 33, category: 'Physics', note: '2D manifold cache lookup' },
  { fn: 'fletch_physics2d.ContactManifoldCache2D.store_point', module: 'physics2d_tgs.blood', proved: 38, category: 'Physics', note: '2D manifold cache insert' },
  { fn: 'fletch_physics2d.physics2d_recycle_contacts_x8', module: 'physics2d_tgs.blood', proved: 41, category: 'Physics', note: '8-wide 2D dirty-pose contact recycle' },
  { fn: 'fletch_physics2d.physics2d_solve_aosoa_block_x8', module: 'physics2d_tgs.blood', proved: 103, category: 'Physics', note: 'AoSoA 8-wide SIMD 2D TGS solver' },
  { fn: 'fletch_physics2d.physics2d_integrate_vel', module: 'physics2d.blood', proved: 29, category: 'Physics', note: '3-DOF 2D TGS velocity integration' },
  { fn: 'fletch_physics2d.physics2d_integrate_pos', module: 'physics2d.blood', proved: 19, category: 'Physics', note: '3-DOF 2D TGS position integration' },
  { fn: 'fletch_physics2d.physics2d_solve_single_joint_vel', module: 'physics2d.blood', proved: 14, category: 'Physics', note: '2D articulated joint velocity solve' },
  { fn: 'fletch_physics2d.solve_planes_2d', module: 'character2d.blood', proved: 7, category: 'Physics', note: '2D plane-solving character mover' },
  { fn: 'fletch_physics2d.clip_vector_2d', module: 'character2d.blood', proved: 9, category: 'Physics', note: '2D acute-wedge velocity clipping' },
  { fn: 'fletch_audio.audio_select_steal_victim', module: 'audio.blood', proved: 3, category: 'Rendering & Anim', note: 'priority voice-steal selection' },
  { fn: 'fletch_audio.ogg_overlap_add_stereo', module: 'ogg_vorbis.blood', proved: 53, category: 'Rendering & Anim', note: 'guarded Ogg Vorbis overlap-add' },
  { fn: 'fletch_audio.audio_apply_biquad_stereo', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'stereo biquad filter kernel' },
  { fn: 'fletch_3d.pack_skin_weights_into', module: 'anim.blood', proved: 70, category: 'Rendering & Anim', note: 'GPU skin weight packer (20 B/vert)' },
  { fn: 'fletch_3d.pack_skin_palette_into', module: 'anim.blood', proved: 40, category: 'Rendering & Anim', note: 'GPU bone matrix palette packer' },
  { fn: 'fletch_2d.fb_clear_rgba_simd', module: 'framebuffer.blood', proved: 20, category: 'Rendering & Anim', note: 'portable 16-pixel u8x32 RGBA8 clear' },
  { fn: 'fletch_audio.audio_process_reverb_stereo', module: 'audio.blood', proved: 137, category: 'Rendering & Anim', note: '8-comb SIMD f32x4 + 4-allpass stereo reverb' },
  { fn: 'fletch_audio.audio_mix_sfx_unity_simd', module: 'audio.blood', proved: 26, category: 'Rendering & Anim', note: 'unity-pitch steady-gain f32x4 SFX mixer' },
  { fn: 'fletch_audio.qoa_decode_frame_stereo', module: 'qoa.blood', proved: 124, category: 'Rendering & Anim', note: 'stereo QOA frame decoder' },
  { fn: 'fletch_physics3d.physics3d_solve_prep_joints_soa', module: 'physics3d.blood', proved: 224, category: 'Physics', note: 'L1 SoA precomputed 3D joint solver' },
  { fn: 'fletch_physics3d.finish_joints_soa_3d', module: 'physics3d.blood', proved: 17, category: 'Physics', note: '3D joint impulse/force writeback' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_scalar_range', module: 'cloth.blood', proved: 23, category: 'Physics', note: 'XPBD cloth overflow scalar range' },
  { fn: 'fletch_physics3d.apply_sphere_rolling_resistance', module: 'physics3d.blood', proved: 38, category: 'Physics', note: 'sphere/capsule rolling damping' },
  { fn: 'fletch_2d.fb_blend_span_additive_simd', module: 'framebuffer.blood', proved: 27, category: 'Rendering & Anim', note: 'portable SIMD additive span blend' },
  { fn: 'fletch_2d.fb_blend_span_multiply_simd', module: 'framebuffer.blood', proved: 42, category: 'Rendering & Anim', note: 'portable SIMD multiply span blend' },
  { fn: 'fletch_2d.fb_blend_span_premul_simd', module: 'framebuffer.blood', proved: 28, category: 'Rendering & Anim', note: 'portable SIMD premultiplied span blend' },
];

export const PROOF_SAMPLE = {
  fn: 'fletch_physics3d.physics3d_sap_pairs',
  file: 'pkg/fletch_physics3d/physics3d.blood:1516',
  output: `$ blood profile fletch_physics3d.physics3d_sap_pairs --prove
43 proved, 0 checked (100.0% loop-proved)

# CI strict gate on Linux (ubuntu-24.04):
# >= 1 proved, 0 checked, 0 assumed/failed, non-wrapper (>=3 proved if 0% loop),
# 100.0% loop-proved for loop kernels, and exact proved=<N> synced with ci/prove_kernels.txt
# 105 / 105 kernels pass`,
} as const;

export const BACKEND_TARGETS: BackendTarget[] = [
  {
    pkg: 'pkg/fletch',
    platform: 'Headless Software',
    gpu: 'Pure-Blood RGBA8 + ZO depth + 2×2 MSAA',
    audio: 'Headless.Audio',
    input: 'InputReplay / synthetic',
    ci: 'linux · mac · win',
  },
  {
    pkg: 'pkg/fletch_mac',
    platform: 'macOS arm64',
    gpu: 'Metal (AppKit / CAMetalLayer)',
    audio: 'CoreAudio AudioUnit pull',
    input: 'NSEvent + GameController',
    ci: 'macos-15 + ASan',
  },
  {
    pkg: 'pkg/fletch_ios',
    platform: 'iOS arm64 / Sim (Tier-2 Exp.)',
    gpu: 'Metal (UIKit / CAMetalLayer)',
    audio: 'CoreAudio AudioUnit pull',
    input: 'UITouch (10) + GCController',
    ci: 'compile/link + host ASan',
  },
  {
    pkg: 'pkg/fletch_linux',
    platform: 'Linux x64',
    gpu: 'Vulkan 1.0 + shaderc (Wayland/X11)',
    audio: 'PulseAudio / ALSA pull',
    input: 'xdg-shell / X11 + evdev',
    ci: 'Lavapipe + Weston',
  },
  {
    pkg: 'pkg/fletch_android',
    platform: 'Android arm64 (Tier-2 Exp.)',
    gpu: 'Vulkan 1.0 + shaderc (NDK)',
    audio: 'AAudio pull + recovery',
    input: 'AMotionEvent + AKeyEvent',
    ci: 'NDK C23 compile + host Lavapipe',
  },
  {
    pkg: 'pkg/fletch_win',
    platform: 'Windows x64',
    gpu: 'Direct3D 11 (WARP fallback)',
    audio: 'WASAPI event pull',
    input: 'Win32 + XInput',
    ci: 'windows-2022',
  },
  {
    pkg: 'pkg/fletch_web',
    platform: 'Wasm32 (0 imports)',
    gpu: 'WebGPU · WebGL2 · Canvas2D',
    audio: 'AudioWorklet (1024-f)',
    input: 'DOM / Touch / Gamepad',
    ci: 'ThinLTO + verify.mjs (--ci-software)',
  },
];

export const WASM_DEMOS: WasmDemo[] = [
  {
    id: 'arena',
    tabLabel: `Collision Arena (${WASM_METRICS.arenaKb})`,
    title: 'Collision Arena — Flagship Physics & CCD',
    sizeLabel: WASM_METRICS.arenaKb,
    bytes: fmtBytes(arenaBytes),
    summary: '4 live interactive physics scenarios in pure Blood with a live 64-bit FNV-1a deterministic state hash: supersonic copper-gold cannonball CCD waking honed ivory-travertine piers and glossy Fletch-crimson clearcoat blocks on a satin basalt deck, ghost-edge TriMesh ramp + capsule mover, 8-wide SIMD convex hull SAT avalanche, and humanoid ragdoll + wrecking ball + persistent XPBD cloth banner — rendered with 2-cascade CSM, HDR SSAO, SSR, Dual-Kawase bloom, and AgX.',
    controls: '1–4 scenario · Space fire · V inspector · P pause · T slow-mo · R reset · Drag orbit',
    poster: '/posters/collision-arena.png',
    wasm: '/wasm/collision_arena_web.wasm',
    source: 'examples/collision_arena_web/',
    actions: [
      { id: 'scenario0', label: '1 Tower CCD' },
      { id: 'scenario1', label: '2 Ghost-Edge' },
      { id: 'scenario2', label: '3 Hull SAT' },
      { id: 'scenario3', label: '4 Ragdoll' },
      { id: 'fire', label: 'Fire / Impulse' },
      { id: 'inspector', label: 'Inspector' },
      { id: 'reset', label: 'Reset' },
    ],
    snippet: [
      '// examples/collision_arena_web — pure Blood, 0 JS imports',
      'let bdef = fletch_physics3d.Body3DDef.sphere(pos, 0.32f32, 8.4f32).with_bullet(true)',
      'let _ = pw.step_with_collision(mut cw, step_dt, 8u32)',
      'let h32 = (arena_state_hash(s) & 0xFFFFFFFFu64).to_u32()',
      'fletch_2d.draw_text("01 TOWER CCD  #${fmt_hex32(h32)}", 26, 24, 8, fletch_core.RAYWHITE)',
    ],
  },
  {
    id: 'terra',
    tabLabel: `Terra Bot (${WASM_METRICS.terraKb})`,
    title: 'Terra Bot — 3D Alpine Sandbox',
    sizeLabel: WASM_METRICS.terraKb,
    bytes: fmtBytes(wasmSizes.terra),
    summary: 'Golden-hour Swiss alpine heightfield terrain with procedural PBR micro-contrast, Dolomite peaks, and a carved travertine shrine archway; sculpted ivory-ceramic & crimson automaton with 4-leg two-bone IK gait and FABRIK arm, faceted sapphire shrine crystals in brass rings, swept-wing sky gliders, 5-tier fluted cedars, 3D rigid bodies + joints, shockwave impulse, and HDR CSM + SSAO + Bloom + AgX.',
    controls: 'WASD move · Q/E turn · Space shockwave · C cam · H shadows · V inspector · Drag orbit',
    poster: '/posters/terra-bot.png',
    wasm: '/wasm/terra_bot_web.wasm',
    source: 'examples/terra_bot_web/',
    actions: [
      { id: 'shockwave', label: 'Shockwave' },
      { id: 'cam', label: 'Camera' },
      { id: 'shadows', label: 'Shadows' },
      { id: 'inspector', label: 'Inspector' },
      { id: 'reset', label: 'Reset' },
    ],
    snippet: [
      '// examples/terra_bot_web — pure Blood, 0 JS imports',
      'let _ = world.step_fixed(mx, mz, turn, safe_dt)',
      'let vc = terra_core.render_terra_frame_v2_cached(',
      '    world, mut assets, w, h, orbit_yaw, orbit_pitch, orbit_zoom,',
      '    (extra_flags & 1u32) != 0u32, pack',
      ')',
    ],
  },
  {
    id: 'lantern',
    tabLabel: `Lantern Hollow (${WASM_METRICS.lanternKb})`,
    title: 'Lantern Hollow — 2D Craft & Fused PostFX',
    sizeLabel: WASM_METRICS.lanternKb,
    bytes: fmtBytes(lanternBytes),
    summary: 'Twilight gothic cathedral 2D platformer on Fletch 2D craft primitives: procedural crescent moon & rose-window sky shader, mossy ashlar stone masonry + sloped ramp, instanced ShaderQuad2D Lantern-Bearer, lunar moths, soul shards & sconces, BlendMode.Screen moonbeams, 2D stencil-revealed sanctuary sigils, sample_screen mirror pool & refraction shockwave, Path2D gothic vaults/ivy/calligraphic slash, fused bloom + AgX + split-tone grading via sample_aux(0, uv), and a GPU SDF HUD.',
    controls: 'A/D or Arrows move · W/Z jump · J/X/Click swing · Space/K pulse · V inspector · R reset',
    poster: '/posters/lantern-hollow.png',
    wasm: '/wasm/lantern_hollow_web.wasm',
    source: 'examples/lantern_hollow_web/',
    actions: [
      { id: 'swing', label: 'Swing' },
      { id: 'pulse', label: 'Lantern Pulse' },
      { id: 'inspector', label: 'Inspector' },
      { id: 'reset', label: 'Reset' },
    ],
    snippet: [
      '// examples/lantern_hollow_core — fused sample_aux(0) PostFX, 0 JS imports',
      'fletch_2d.set_shader_aux_texture(0u32, fletch_2d.render_texture_color(rts.rt_bloom_up))',
      'fletch_2d.draw_shader_texture(',
      '    grade_sh, fletch_2d.render_texture_color(rts.rt_scene), full_dst, sim.time_sec, 0.0f32',
      ')',
      'fletch_2d.clear_shader_aux_textures()',
    ],
  },
];

export const PRODUCTION_SHOWCASE: ProductionShowcase = {
  name: 'Super Mango Whimsy',
  subtitle: 'Production 3D Platformer & Level Studio',
  description:
    'A full 7-world, 35-stage 3D platformer and built-in level editor running pure Blood on Fletch across native Apple Silicon Metal, Linux Vulkan, and zero-import Wasm32 WebGPU/WebGL2 — driving real engine improvements instead of synthetic benchmarks.',
  liveUrl: 'https://jonathanperis.dev/super-mango-whimsy/',
  editorUrl: 'https://jonathanperis.dev/super-mango-whimsy/editor/',
  repoUrl: 'https://github.com/jonathanperis/super-mango-whimsy',
  metrics: [
    { label: 'WebGPU / WebGL2 (M1)', value: '60.15 / 55.1 fps' },
    { label: 'Native Metal (M1)', value: '7/7 worlds · w5_p1 |ΔY| ≤ 0.46' },
    { label: 'Wasm32 (beta.16, 0 imp.)', value: '3.75 MB raw / 1.43 MB gz' },
    { label: 'Shared JS Host', value: `${WASM_METRICS.hostGzKb} gz` },
  ],
};

export const DOCS_NAV: DocNavEntry[] = [
  { slug: '', title: 'Quick Start', section: 'Start', order: 1, shortDesc: 'Install Blood and Fletch, render a deterministic headless frame, and launch a live native window.' },
  { slug: 'packages', title: 'Packages & Project Setup', section: 'Start', order: 2, shortDesc: 'Modular 10-package pure DAG, granular manifests, allow_callbacks rules, and upgrade guide.' },
  { slug: 'architecture', title: 'Architecture & Effects', section: 'Start', order: 3, shortDesc: 'Pure caps:[] core, service/layer/provide effects, coordinates, handles, and GPU ABI.' },
  { slug: 'rendering-2d', title: '2D Rendering & PostFX', section: 'Rendering & UI', order: 4, shortDesc: 'Batcher, Camera2D, KTX2/mipmaps, HDR/MSAA RTs, Path2D AA, 16 PostFX passes, sprites, and trails.' },
  { slug: 'rendering', title: '3D Rendering, PBR & Shaders', section: 'Rendering & UI', order: 5, shortDesc: 'Camera3D, 16-light PBR, CSM/PCSS shadows, Skybox3D/IBL, GpuMeshId, GPU skinning, glTF, and Shader3D.' },
  { slug: 'ui-typography', title: 'UI & Typography', section: 'Rendering & UI', order: 6, shortDesc: 'Immediate-mode UiContext, Studio widgets, modals, gamepad focus, TTF/CFF1/SDF, and OpenType shaping.' },
  { slug: 'simulation', title: 'Physics & Collision', section: 'Physics & World', order: 7, shortDesc: 'CollisionWorld vs PhysicsWorld, 2D TGS/Chain2D/FPS2, 3D GJK/CCD/islands, Ragdoll3D, Cloth3D, and FPS3.' },
  { slug: 'world-ai', title: 'Terrain, Navigation & AI', section: 'Physics & World', order: 8, shortDesc: 'TerrainField DDA, scatter, decals, Bvh3D, IK, TileMap2D, GridAStar, FlowField2D, and NavMesh3D.' },
  { slug: 'audio-input', title: 'Audio, Input & Replays', section: 'Audio, Platform & Proof', order: 9, shortDesc: 'Standalone audio codecs, voice stealing, pull threads, DSP, input/IME/OS services, and FRPL replays.' },
  { slug: 'backends', title: 'Backends & Web Deployment', section: 'Audio, Platform & Proof', order: 10, shortDesc: 'Tier-1/Tier-2 target matrix, native linking, zero-import Wasm32, WebGPU/WebGL2 fallback, and ThinLTO.' },
  { slug: 'verification', title: 'Testing, Proofs & Benchmarks', section: 'Audio, Platform & Proof', order: 11, shortDesc: `Headless testing, FRPL replays, property fuzzing, ${SITE_META.proofCount} proved kernels, and honest head-to-head benchmarks.` },
];
