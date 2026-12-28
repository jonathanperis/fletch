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
  id: 'arena' | 'terra' | 'nebula' | 'showcase';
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

const fmtKb = (b: number) => `${Math.round(b / 1000)} KB`;
const fmtBytes = (b: number) => `${b.toLocaleString('en-US')} B`;
const nebulaPctVsBaseline = Math.abs(Math.round(((wasmSizes.nebula - 718244) / 718244) * 1000) / 10);

const arenaBytes = (wasmSizes as { arena?: number }).arena ?? 0;
const hostRawBytes = webHostSizes.initialWebGpuBytes;
const hostGzBytes = webHostSizes.initialWebGpuGzBytes;
const maxWasmRowBytes = Math.max(wasmSizes.m15, arenaBytes, wasmSizes.terra, wasmSizes.nebula, webHostSizes.totalBytes);
const wasmBarPct = (b: number) => Math.round((b / maxWasmRowBytes) * 1000) / 10;

export const WASM_METRICS = {
  arenaBytes,
  m15Bytes: wasmSizes.m15,
  nebulaBytes: wasmSizes.nebula,
  terraBytes: wasmSizes.terra,
  bridgeBytes: webHostSizes.bridgeBytes,
  bridgeGzBytes: webHostSizes.bridgeGzBytes,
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
  m15Kb: fmtKb(wasmSizes.m15),
  nebulaKb: fmtKb(wasmSizes.nebula),
  terraKb: fmtKb(wasmSizes.terra),
  bridgeKb: fmtKb(webHostSizes.bridgeBytes),
  hostRawKb: fmtKb(hostRawBytes),
  hostGzKb: fmtKb(hostGzBytes),
  hostTotalKb: fmtKb(webHostSizes.totalBytes),
  hostTotalGzKb: fmtKb(webHostSizes.totalGzBytes),
  nebulaPctVsBaseline: `${nebulaPctVsBaseline}%`,
  clangMajor: wasmSizes.clangMajor,
  lldMajor: wasmSizes.lldMajor,
} as const;

export const SITE_META = {
  name: 'Fletch',
  version: 'v0.1.0-beta.14',
  bloodVersion: '0.0.22',
  repoUrl: 'https://github.com/jonathanperis/fletch',
  releasesUrl: 'https://github.com/jonathanperis/fletch/releases',
  siteUrl: 'https://jonathanperis.dev/fletch/',
  authorName: 'Jonathan Peris',
  authorUrl: 'https://jonathanperis.dev/',
  authorGithub: 'https://github.com/jonathanperis',
  bmcUrl: 'https://buymeacoffee.com/jonathanperis',
  pixKey: '19362f78-50ac-49fc-ad02-a67527d15e5a',
  testCount: 337,
  propertyCount: 69,
  proofCount: 92,
  workloadCount: 44,
  sectionCount: 40,
} as const;

export const BENCH_TABS: BenchTab[] = [
  {
    id: 'metal',
    label: 'Metal 2D/3D',
    headlineStamp: '1.70×',
    headlineCopy: 'faster than Raylib v6.2 at 250k bunnies (1M verts/frame) on Apple M1 (Fletch Metal vs macOS OpenGL, unpinned pending apples-to-apples repro) — plus 307.2k-tri retained GpuMeshId scenes at 850 fps (1.16× vs internal streaming).',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'reference',
    rows: [
      {
        label: '250k bunnies (bulk)',
        sub: '1M verts/frame · 100 fps',
        fletchVal: '9.93 ms',
        baselineVal: '16.86 ms',
        gain: '1.70× Raylib',
        barPct: 58.9,
      },
      {
        label: '250k bunnies (per_quad)',
        sub: '3-slot warmed Metal ring',
        fletchVal: '10.70 ms',
        baselineVal: '16.86 ms',
        gain: '1.58× Raylib',
        barPct: 63.5,
      },
      {
        label: '100k bunnies (bulk)',
        sub: '400k verts/frame · 247 fps',
        fletchVal: '4.05 ms',
        baselineVal: '7.64 ms',
        gain: '1.89× Raylib',
        barPct: 53.0,
      },
      {
        label: '50k bunnies (bulk)',
        sub: '200k verts/frame · 454 fps',
        fletchVal: '2.20 ms',
        baselineVal: '4.49 ms',
        gain: '2.04× Raylib',
        barPct: 49.0,
      },
      {
        label: '307.2k tris (GpuMeshId)',
        sub: '256k static + 51.2k shadow · 850 fps (vs Fletch stream)',
        fletchVal: '1.18 ms',
        baselineVal: '1.37 ms',
        gain: '1.16× stream',
        barPct: 86.0,
      },
    ],
  },
  {
    id: 'head-to-head',
    label: 'Head-to-Head',
    headlineStamp: '1.16×',
    headlineCopy: 'of Jolt v5.7.0 on 3D BVH raycasts and 1.11× of Raylib 5.5 on 2D collision (AMD EPYC 9355P, 1T, Clang 18 -O3; Jolt with -DJPH_PROFILE_ENABLED ON). Bars scale proportionally to 3.14× (worst ratio).',
    leftHead: 'workload (epyc 9355p, 1t median)',
    fletchHead: 'fletch',
    baselineHead: 'competitor',
    rows: [
      {
        label: '2D pile_512 vs Box2D v3.1.1',
        sub: 'subStep=4 · 1 thread',
        fletchVal: '0.318 ms',
        baselineVal: '0.147 ms',
        gain: '2.16× slower',
        barPct: 68.8,
      },
      {
        label: '2D sleep_1024 vs Box2D v3.1.1',
        sub: 'O(1) all-asleep early-exit',
        fletchVal: '76.3 ns',
        baselineVal: '335.7 ns',
        gain: '4.40× early-exit',
        barPct: 7.2,
      },
      {
        label: '2D stack_10 vs Box2D v3.1.1',
        sub: '10-box stack · 1 thread',
        fletchVal: '2.984 µs',
        baselineVal: '1.220 µs',
        gain: '2.45× slower',
        barPct: 78.0,
      },
      {
        label: '3D pile_512 vs Jolt v5.7.0',
        sub: '1T (Jolt 4T = 0.168 ms)',
        fletchVal: '0.698 ms',
        baselineVal: '0.343 ms',
        gain: '2.04× slower',
        barPct: 65.0,
      },
      {
        label: '3D sleep_512 vs Jolt v5.7.0',
        sub: 'O(1) all-asleep early-exit',
        fletchVal: '2.44 ns',
        baselineVal: '247.6 ns',
        gain: '101× early-exit',
        barPct: 0.5,
      },
      {
        label: '3D ragdoll_8x10 vs Jolt v5.7.0',
        sub: '80/80 asleep vs 10/80',
        fletchVal: '0.346 ms',
        baselineVal: '0.118 ms',
        gain: '2.94× slower',
        barPct: 93.6,
      },
      {
        label: '3D raycast_2000 vs Jolt v5.7.0',
        sub: '601/601 exact hit parity',
        fletchVal: '209.5 µs',
        baselineVal: '180.7 µs',
        gain: '1.16× of Jolt',
        barPct: 36.9,
      },
      {
        label: '2D collision_100k vs Raylib 5.5',
        sub: 'exact hit parity',
        fletchVal: '933.6 µs',
        baselineVal: '842.2 µs',
        gain: '1.11× of RL',
        barPct: 35.4,
      },
      {
        label: 'Batcher 50k vs C Vertex2D',
        sub: 'raw CPU push loop',
        fletchVal: '0.577 ms',
        baselineVal: '0.183 ms',
        gain: '3.14× slower',
        barPct: 100.0,
      },
    ],
  },
  {
    id: 'collision',
    label: 'Collision',
    headlineStamp: '0.98 ms',
    headlineCopy: 'per frame for a unified 64-body 3D world (bodies, joints, mover, cloth, decals) on Apple M1 — plus 1.20 ms 2D / 1.97 ms 3D BVH traces (28× / 11× vs internal brute-force) and 3.04 ms exact f64 GJK-Raycast hulls.',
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
        barPct: 3.6,
      },
      {
        label: 'CollisionWorld3D (2,000 rays)',
        sub: '256 rotated static + 32 dyn · 655/655',
        fletchVal: '1.97 ms',
        baselineVal: '21.88 ms',
        gain: '11× vs brute',
        barPct: 9.0,
      },
      {
        label: 'GJK-Raycast (500 capsule hulls)',
        sub: 'exact f64 van den Bergen cast vs marched sweep · 372 hits',
        fletchVal: '3.04 ms',
        baselineVal: '176.75 ms',
        gain: '58× vs march',
        barPct: 1.7,
      },
      {
        label: 'Bvh3D.raycast (2,000 rays)',
        sub: '2,304-tri torus · 2,000/2,000 hits',
        fletchVal: '3.37 ms',
        baselineVal: '75.87 ms',
        gain: '22.5× brute',
        barPct: 4.4,
      },
      {
        label: 'TerrainField.raycast (2,000)',
        sub: '64×64 (8,192 tris) · f64 DDA · 2,000 hits',
        fletchVal: '0.67 ms',
        baselineVal: '—',
        gain: '337 ns/ray',
        barPct: 0.9,
      },
      {
        label: 'Unified 3D World (64 × 100)',
        sub: 'bodies + joints + mover + cloth + decals',
        fletchVal: '97.84 ms',
        baselineVal: '0.978 ms/fr',
        gain: '16.3k contacts',
        barPct: 55.4,
      },
    ],
  },
  {
    id: 'physics',
    label: 'Physics',
    headlineStamp: '1.30 ms',
    headlineCopy: 'per step on a staggered 128-body 3D GJK+EPA pile (31,784 warmed contacts, zero alloc) — plus 9.26× CSR 2D and 1.93× SAP 3D broadphase speedups vs O(N²) brute-force with bit-for-bit contact parity.',
    leftHead: 'workload (apple m1, --release)',
    fletchHead: 'fletch',
    baselineHead: 'O(N²) / step',
    rows: [
      {
        label: 'PhysicsWorld2D (512 × 100)',
        sub: 'CSR SpatialGrid2D · 3,529/3,529 parity',
        fletchVal: '2.90 ms',
        baselineVal: '26.85 ms',
        gain: '9.26× O(N²)',
        barPct: 10.8,
      },
      {
        label: 'PhysicsWorld3D (256 × 100)',
        sub: 'SAP broadphase · 55,648/55,648 parity',
        fletchVal: '73.12 ms',
        baselineVal: '141.06 ms',
        gain: '1.93× O(N²)',
        barPct: 51.8,
      },
      {
        label: 'PhysicsWorld3D GJK (128 × 100)',
        sub: 'staggered pile · 31,784 warmed contacts',
        fletchVal: '129.95 ms',
        baselineVal: '1.300 ms/step',
        gain: 'zero-alloc',
        barPct: 92.1,
      },
      {
        label: 'Cloth3D XPBD (16×16 × 100)',
        sub: '256 particles, 1,378 constraints + mesh',
        fletchVal: '47.93 ms',
        baselineVal: '0.479 ms/frame',
        gain: 'zero-alloc',
        barPct: 34.0,
      },
      {
        label: 'Ragdoll3D (8×10 humanoids)',
        sub: '80 limbs, 72 joints × 100 steps',
        fletchVal: '50.78 ms',
        baselineVal: '0.508 ms/step',
        gain: '63.5 µs/rag',
        barPct: 36.0,
      },
    ],
  },
  {
    id: 'world',
    label: 'World & AI',
    headlineStamp: '23.9 µs',
    headlineCopy: 'per NavMesh3D funnel path query across 932 rolling polygons with obstacles — plus 60.5 µs FlowField2D rebuilds and 0.070 ms 10k-box frustum culling.',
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
    headlineCopy: 'realtime mixing for 8 spatial 3D voices + QOA streaming — and 249.3× realtime with 8-comb reverb, chorus, and soft-clipper armed.',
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
        barPct: 6.0,
      },
      {
        label: 'Reverb + Chorus + SoftClip',
        sub: '8-comb/4-AP + quadrature chorus + Padé',
        fletchVal: '4.02 ms',
        baselineVal: '1002.7 ms',
        gain: '249.3× RT',
        barPct: 12.0,
      },
      {
        label: 'InputReplay.to_bytes (1k)',
        sub: '44,020 B little-endian "FRPL" v1',
        fletchVal: '0.012 ms',
        baselineVal: '16.67 ms',
        gain: '83k frames/ms',
        barPct: 3.0,
      },
    ],
  },
  {
    id: 'wasm',
    label: 'Wasm32',
    headlineStamp: WASM_METRICS.nebulaPctVsBaseline,
    headlineCopy: `smaller Nebula Drift binary via lazy shader emission & ThinLTO — all four browser modules link with zero JS host imports (initial WebGPU JS host: ${WASM_METRICS.hostRawKb} raw / ${WASM_METRICS.hostGzKb} gz; lazy WebGL2 + demos: ${WASM_METRICS.hostTotalKb} total raw).`,
    leftHead: 'artifact (--release --opt z, thinlto)',
    fletchHead: 'raw size',
    baselineHead: 'notes / share',
    rows: [
      {
        label: 'nebula_drift_web.wasm',
        sub: 'playable 3D canyon flyer · 0 imports',
        fletchVal: WASM_METRICS.nebulaKb,
        baselineVal: '718 KB prev',
        gain: `−${WASM_METRICS.nebulaPctVsBaseline}`,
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
        label: 'fletch_web.wasm',
        sub: 'WebGPU + WebGL2 + 2D + PostFX · 0 imports',
        fletchVal: WASM_METRICS.m15Kb,
        baselineVal: fmtBytes(wasmSizes.m15),
        gain: '0 imports',
        barPct: wasmBarPct(wasmSizes.m15),
      },
      {
        label: 'WebGPU JS host (initial)',
        sub: 'bridge.mjs + wgsl.mjs + audio_worklet.js',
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
    bindings: 'Metal [[buffer(1)]] · Vulkan binding 0 · D3D11 b0 · WebGPU @group(0) @binding(0) (512B dyn stride)',
    ruler: ['0x000', '0x060', '0x090', '0x110', '0x190'],
    fields: [
      { name: 'mvp[16]', type: 'mat4x4<f32>', offset: '0x000', bytes: 64, tone: 'mat', note: 'column-major ZO [0,1] clip transform' },
      { name: 'camera_pos', type: 'vec4<f32>', offset: '0x040', bytes: 16, tone: 'cam', note: 'xyz world eye · w packs PBR texture flags' },
      { name: 'ambient', type: 'vec4<f32>', offset: '0x050', bytes: 16, tone: 'cam', note: 'rgb ambient tint · w intensity' },
      { name: 'mat_albedo', type: 'vec4<f32>', offset: '0x060', bytes: 16, tone: 'pbr', note: 'linear RGBA base color factor' },
      { name: 'mat_pbr', type: 'vec4<f32>', offset: '0x070', bytes: 16, tone: 'pbr', note: 'metallic, roughness, normal_scale, occlusion' },
      { name: 'mat_emissive', type: 'vec4<f32>', offset: '0x080', bytes: 16, tone: 'pbr', note: 'rgb emissive · w packs alpha/flags' },
      { name: 'l0', type: '4 × vec4<f32>', offset: '0x090', bytes: 64, tone: 'light', note: 'light 0: Dir / Point / Spot + range + cone' },
      { name: 'l1', type: '4 × vec4<f32>', offset: '0x0D0', bytes: 64, tone: 'light', note: 'light 1: Dir / Point / Spot + range + cone' },
      { name: 'l2', type: '4 × vec4<f32>', offset: '0x110', bytes: 64, tone: 'light', note: 'light 2: Dir / Point / Spot + range + cone' },
      { name: 'l3', type: '4 × vec4<f32>', offset: '0x150', bytes: 64, tone: 'light', note: 'light 3 (+12 lights via ExtraLights3D = 16 total)' },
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
  { fn: 'fletch_3d.Bvh3D.raycast', module: 'bvh.blood', proved: 36, category: 'World & Nav', note: 'iterative 64-slot traversal' },
  { fn: 'fletch_2d.ParticleEmitter2D.update', module: 'particles2d.blood', proved: 9, category: 'Rendering & Anim', note: 'swap-remove update loop' },
  { fn: 'fletch_3d.skin_mesh_into', module: 'anim.blood', proved: 30, category: 'Rendering & Anim', note: '4-bone LBS + cofactor normals' },
  { fn: 'fletch_3d.blend_morph_targets_into', module: 'anim.blood', proved: 12, category: 'Rendering & Anim', note: 'zero-alloc morph blend' },
  { fn: 'fletch_3d.cull_boxes', module: 'frustum.blood', proved: 5, category: 'Rendering & Anim', note: 'ZO [0,1] frustum cull' },
  { fn: 'fletch_core.GridAStar.find_path', module: 'tilemap.blood', proved: 36, category: 'World & Nav', note: 'indexed binary heap A*' },
  { fn: 'fletch_physics2d.PhysicsWorld2D.step', module: 'physics2d.blood', proved: 3, category: 'Physics', note: 'outer 2D step loop' },
  { fn: 'fletch_physics2d.PhysicsWorld2D.step_broadphase', module: 'physics2d.blood', proved: 13, category: 'Physics', note: 'CSR broadphase step' },
  { fn: 'fletch_physics2d.physics2d_narrowphase_brute', module: 'physics2d.blood', proved: 6, category: 'Physics', note: 'O(N²) fallback loop' },
  { fn: 'fletch_core.SpatialGrid2D.rebuild', module: 'spatial.blood', proved: 58, category: 'Cloth & Spatial', note: 'counting-sort CSR build' },
  { fn: 'fletch_core.SpatialGrid2D.query_pairs', module: 'spatial.blood', proved: 36, category: 'Cloth & Spatial', note: 'flat pair emission' },
  { fn: 'fletch_core.SpatialGrid2D.query_active_pairs', module: 'spatial.blood', proved: 40, category: 'Cloth & Spatial', note: 'active-body pair query' },
  { fn: 'fletch_core.SpatialGrid2D.query_aabb', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'region box query' },
  { fn: 'fletch_core.SpatialGrid2D.query_radius', module: 'spatial.blood', proved: 25, category: 'Cloth & Spatial', note: 'radius circle query' },
  { fn: 'fletch_2d.step_sprite_animators', module: 'sprite_anim.blood', proved: 5, category: 'Rendering & Anim', note: 'batch flipbook tick' },
  { fn: 'fletch_core.TransformGraph3D.update_world_transforms', module: 'scene.blood', proved: 27, category: 'Rendering & Anim', note: 'dirty-pruned hierarchy pass' },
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
  { fn: 'fletch_physics3d.physics3d_integrate', module: 'physics3d.blood', proved: 35, category: 'Physics', note: '3D rigid-body integration' },
  { fn: 'fletch_physics3d.physics3d_sap_pairs', module: 'physics3d.blood', proved: 43, category: 'Physics', note: 'sweep-and-prune broadphase' },
  { fn: 'fletch_physics3d.physics3d_solve_contacts', module: 'physics3d.blood', proved: 72, category: 'Physics', note: 'accumulated impulse solver' },
  { fn: 'fletch_physics3d.physics3d_solve_joints', module: 'physics3d.blood', proved: 10, category: 'Physics', note: 'coupled 3D constraint loop' },
  { fn: 'fletch_physics3d.solve_single_joint_vel_ex', module: 'physics3d.blood', proved: 40, category: 'Physics', note: 'extended joint velocity + PD servo kernel' },
  { fn: 'fletch_physics3d.project_single_joint_pos', module: 'physics3d.blood', proved: 18, category: 'Physics', note: 'position projection kernel' },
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
  { fn: 'fletch_2d.agx_tonemap_buffer', module: 'postfx.blood', proved: 18, category: 'Rendering & Anim', note: 'linear HDR AgX tonemap kernel' },
  { fn: 'fletch_3d.eval_pbr_ggx_fog_batch', module: 'render3d.blood', proved: 12, category: 'Rendering & Anim', note: 'GGX + clearcoat + SSS + fog batch' },
  { fn: 'fletch_ui.ui_compute_virtual_row_rects', module: 'ui_studio.blood', proved: 5, category: 'Rendering & Anim', note: 'virtualized Studio list row rects' },
  { fn: 'fletch_3d.meshopt_reconstruct_vertex_plane', module: 'meshopt.blood', proved: 8, category: 'Rendering & Anim', note: 'EXT_meshopt vertex plane decode' },
  { fn: 'fletch_2d.srgb_rgba8_to_linear_batch', module: 'textures.blood', proved: 18, category: 'Rendering & Anim', note: 'sRGB-to-linear batch decode' },
  { fn: 'fletch_audio.audio_apply_bus_gain_ramp_stereo', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'stereo bus gain ramp kernel' },
  { fn: 'fletch_2d.fb_blend_span_alpha_simd', module: 'framebuffer.blood', proved: 45, category: 'Rendering & Anim', note: 'portable SIMD alpha span blend' },
  { fn: 'fletch_audio.audio_mix_accumulate_simd', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'portable SIMD stereo mix accumulate' },
  { fn: 'fletch_2d.glyph_scanline_accumulate_band', module: 'ttf.blood', proved: 4, category: 'Rendering & Anim', note: 'analytic glyph scanline band' },
  { fn: 'fletch_2d.path2d_tessellate_stroke_quads', module: 'path2d.blood', proved: 25, category: 'Rendering & Anim', note: 'joined Path2D stroke quads' },
  { fn: 'fletch_physics3d.collision3d_dyn_bvh_aabb_candidates', module: 'collision3d.blood', proved: 13, category: 'Cloth & Spatial', note: 'paired-child dynamic BVH AABB scan' },
  { fn: 'fletch_physics3d.wide_support_x8', module: 'gjk3d.blood', proved: 13, category: 'Physics', note: '8-wide SIMD hull support index' },
  { fn: 'fletch_physics3d.physics3d_recycle_contacts_x8', module: 'physics3d.blood', proved: 43, category: 'Physics', note: '8-wide dirty-pose contact recycle' },
  { fn: 'fletch_physics3d.sphere_clears_hull_x8', module: 'gjk3d.blood', proved: 17, category: 'Physics', note: '8-wide SIMD sphere-hull reject' },
  { fn: 'fletch_physics3d.quad_bvh3d_query_aabb', module: 'quad_bvh3d.blood', proved: 11, category: 'Cloth & Spatial', note: '4-wide SIMD QuadBvh3D AABB traversal' },
  { fn: 'fletch_physics3d.quad_bvh3d_query_ray', module: 'quad_bvh3d.blood', proved: 11, category: 'Cloth & Spatial', note: '4-wide SIMD QuadBvh3D ray traversal' },
  { fn: 'fletch_physics3d.physics3d_solve_aosoa_block_x8', module: 'physics3d_tgs.blood', proved: 218, category: 'Physics', note: 'AoSoA 8-wide SIMD TGS block solver' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_color_x8', module: 'cloth.blood', proved: 71, category: 'Cloth & Spatial', note: '8-wide SIMD colored XPBD cloth solver' },
  { fn: 'fletch_physics3d.physics3d_integrate_vel', module: 'physics3d.blood', proved: 32, category: 'Physics', note: 'TGS velocity & axis-lock integration' },
  { fn: 'fletch_physics3d.physics3d_integrate_pos', module: 'physics3d.blood', proved: 13, category: 'Physics', note: 'TGS position & quat integration' },
  { fn: 'fletch_physics3d.cloth_xpbd_solve_dihedral_bend', module: 'cloth.blood', proved: 45, category: 'Cloth & Spatial', note: 'dihedral XPBD bending kernel' },
  { fn: 'fletch_physics3d.hull_clip_faces_into', module: 'physics3d_tgs.blood', proved: 4, category: 'Physics', note: 'face-to-face hull clipping kernel' },
  { fn: 'fletch_physics3d.ContactManifoldCache3D.store_point', module: 'physics3d_tgs.blood', proved: 38, category: 'Physics', note: '8-probe manifold cache insert' },
  { fn: 'fletch_physics3d.ContactManifoldCache3D.lookup_point', module: 'physics3d_tgs.blood', proved: 32, category: 'Physics', note: '8-probe manifold cache lookup' },
  { fn: 'fletch_physics2d.dyn_bvh2d_query_aabb', module: 'dyn_bvh2d.blood', proved: 10, category: 'Physics', note: '3-tree DynamicBvh2D AABB query' },
  { fn: 'fletch_physics2d.dyn_bvh2d_query_ray', module: 'dyn_bvh2d.blood', proved: 10, category: 'Physics', note: '3-tree DynamicBvh2D ray query' },
  { fn: 'fletch_physics2d.quad_bvh2d_query_aabb', module: 'dyn_bvh2d.blood', proved: 11, category: 'Physics', note: '4-wide SIMD QuadBvh2D AABB query' },
  { fn: 'fletch_physics2d.quad_bvh2d_query_ray', module: 'dyn_bvh2d.blood', proved: 11, category: 'Physics', note: '4-wide SIMD QuadBvh2D ray query' },
  { fn: 'fletch_physics2d.ContactManifoldCache2D.lookup_point', module: 'physics2d_tgs.blood', proved: 33, category: 'Physics', note: '2D manifold cache lookup' },
  { fn: 'fletch_physics2d.ContactManifoldCache2D.store_point', module: 'physics2d_tgs.blood', proved: 29, category: 'Physics', note: '2D manifold cache insert' },
  { fn: 'fletch_physics2d.physics2d_recycle_contacts_x8', module: 'physics2d_tgs.blood', proved: 41, category: 'Physics', note: '8-wide 2D dirty-pose contact recycle' },
  { fn: 'fletch_physics2d.physics2d_solve_aosoa_block_x8', module: 'physics2d_tgs.blood', proved: 103, category: 'Physics', note: 'AoSoA 8-wide SIMD 2D TGS solver' },
  { fn: 'fletch_physics2d.physics2d_integrate_vel', module: 'physics2d.blood', proved: 29, category: 'Physics', note: '3-DOF 2D TGS velocity integration' },
  { fn: 'fletch_physics2d.physics2d_integrate_pos', module: 'physics2d.blood', proved: 13, category: 'Physics', note: '3-DOF 2D TGS position integration' },
  { fn: 'fletch_physics2d.physics2d_solve_single_joint_vel', module: 'physics2d.blood', proved: 14, category: 'Physics', note: '2D articulated joint velocity solve' },
  { fn: 'fletch_physics2d.solve_planes_2d', module: 'character2d.blood', proved: 7, category: 'Physics', note: '2D plane-solving character mover' },
  { fn: 'fletch_physics2d.clip_vector_2d', module: 'character2d.blood', proved: 3, category: 'Physics', note: '2D acute-wedge velocity clipping' },
  { fn: 'fletch_audio.audio_select_steal_victim', module: 'audio.blood', proved: 3, category: 'Rendering & Anim', note: 'priority voice-steal selection' },
  { fn: 'fletch_audio.ogg_overlap_add_stereo', module: 'ogg_vorbis.blood', proved: 39, category: 'Rendering & Anim', note: 'guarded Ogg Vorbis overlap-add' },
  { fn: 'fletch_audio.audio_apply_biquad_stereo', module: 'audio.blood', proved: 9, category: 'Rendering & Anim', note: 'stereo biquad filter kernel' },
  { fn: 'fletch_3d.pack_skin_weights_into', module: 'anim.blood', proved: 70, category: 'Rendering & Anim', note: 'GPU skin weight packer (20 B/vert)' },
  { fn: 'fletch_3d.pack_skin_palette_into', module: 'anim.blood', proved: 40, category: 'Rendering & Anim', note: 'GPU bone matrix palette packer' },
];

export const PROOF_SAMPLE = {
  fn: 'fletch_physics3d.physics3d_sap_pairs',
  file: 'pkg/fletch_physics3d/physics3d.blood:1418',
  output: `$ blood profile fletch_physics3d.physics3d_sap_pairs --prove
43 proved, 0 checked (100.0% loop-proved)

# CI strict gate across ubuntu-24.04 · macos-15 · windows-2022:
grep -Eq '(^|[^0-9])0 checked([^0-9]|$)'   # 92 / 92 kernels pass`,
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
    gpu: 'Vulkan 1.0/1.1 + shaderc (NDK)',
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
    ci: 'ThinLTO + verify.mjs',
  },
];

export const WASM_DEMOS: WasmDemo[] = [
  {
    id: 'arena',
    tabLabel: `Collision Arena (${WASM_METRICS.arenaKb})`,
    title: 'Collision Arena — Flagship Physics & CCD',
    sizeLabel: WASM_METRICS.arenaKb,
    bytes: fmtBytes(arenaBytes),
    summary: '4 live interactive collision scenarios in pure Blood: supersonic bullet CCD waking sleeping obsidian-slate stone towers, ghost-edge TriMesh ramp + capsule mover, 8-wide SIMD convex hull SAT avalanche, and humanoid ragdoll + wrecking ball + persistent XPBD cloth banner under northern lights — rendered in HDR SSAO, volumetric mist, Dual-Kawase bloom, and AgX.',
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
      'let bdef = fletch_physics3d.Body3DDef.sphere(pos, 0.30f32, 5.2f32).with_bullet(true)',
      'let _ = pw.step_with_collision(mut cw, step_dt, 8u32)',
      'if show_inspector {',
      '    pw.debug_draw(AMBER, CYAN, EMERALD)',
      '    cw.debug_draw(CYAN, EMERALD, BLUE)',
      '}',
    ],
  },
  {
    id: 'terra',
    tabLabel: `Terra Bot (${WASM_METRICS.terraKb})`,
    title: 'Terra Bot — 3D Sandbox',
    sizeLabel: WASM_METRICS.terraKb,
    bytes: fmtBytes(wasmSizes.terra),
    summary: 'Alpine heightfield terrain under a cobalt Swiss sky and pointed mountain ring, armored multi-part hex-bot with 4-leg two-bone IK gait and FABRIK arm, twin-wing recon drones, 5-tier pines, 3D rigid bodies + joints, shockwave impulse, Physics/IK Inspector, and HDR SSAO + Mist + Bloom + AgX.',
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
      'pub fn step_and_draw(game: mut TerraGame, dt: f32)',
      '    needs { fletch_2d.Draw, fletch_3d.Draw3D, fletch_physics3d.Collision3D } {',
      '    terra_core.step_fixed(game, dt)',
      '    fletch_3d.begin_shadow_pass_3d(scfg)',
      '    terra_core.draw_casters(game)',
      '    fletch_3d.end_shadow_pass_3d()',
      '    terra_core.render_terra_frame_v2(game, ...)',
      '}',
    ],
  },
  {
    id: 'nebula',
    tabLabel: `Nebula Drift (${WASM_METRICS.nebulaKb})`,
    title: 'Nebula Drift — Canyon Flyer',
    sizeLabel: WASM_METRICS.nebulaKb,
    bytes: fmtBytes(wasmSizes.nebula),
    summary: 'Sculpted V-shaped tectonic basalt canyon, multi-part delta starfighter with glowing twin thruster trails, gold portals and deep ruby hazard orbs, hardware starfield + dual-curtain aurora Skybox3D in HDR Bloom + AgX, swept collision corridor overlay, and live stereo DSP audio.',
    controls: 'WASD/Arrows steer · Space boost · C cam · F DSP · V corridor · R reset',
    poster: '/posters/nebula-drift.png',
    wasm: '/wasm/nebula_drift_web.wasm',
    source: 'examples/nebula_drift_web/',
    actions: [
      { id: 'cam', label: 'Camera' },
      { id: 'dsp', label: 'DSP Filter' },
      { id: 'inspector', label: 'Corridor' },
      { id: 'reset', label: 'Reset' },
    ],
    snippet: [
      '// examples/nebula_drift_web — shared core across 7 targets',
      'pub fn render_nebula_frame_v2(g: NebulaState, a: NebulaAssets, ...)',
      '    needs { fletch_2d.Draw, fletch_3d.Draw3D } {',
      '    fletch_2d.begin_texture_mode(rt_scene)',
      '    fletch_3d.draw_skybox_3d(aurora_sky)',
      '    draw_nebula_world(g, a, aurora_sky, true, inspector)',
      '    fletch_2d.end_texture_mode()',
      '}',
    ],
  },
  {
    id: 'showcase',
    tabLabel: `PBR Diorama (${WASM_METRICS.m15Kb})`,
    title: 'PBR & Shader Diorama',
    sizeLabel: WASM_METRICS.m15Kb,
    bytes: fmtBytes(wasmSizes.m15),
    summary: 'Carved travertine and veined Roman marble temple island above animated Gerstner Shader3D water, celestial astrolabe lanterns and rotating clearcoat golden orrery reflecting equirectangular sky IBL, tangent-space normal-mapped monoliths, 2-cascade CSM soft shadows, 8 local accent lights, Golden Hour / Aurora Night toggle, and CollisionWorld3D debug overlay.',
    controls: 'L golden/aurora · V colliders · R reset · Drag orbit · Scroll zoom',
    poster: '/posters/pbr-diorama.png',
    wasm: '/wasm/fletch_web.wasm',
    source: 'examples/fletch_web_demo/',
    actions: [
      { id: 'lighting', label: 'Golden / Aurora' },
      { id: 'colliders', label: 'Colliders' },
      { id: 'reset', label: 'Reset' },
    ],
    snippet: [
      '// examples/fletch_web_demo — HDR + CSM + Shader3D + IBL',
      'fletch_3d.set_env_map_3d(env_tex)',
      'fletch_3d.set_material_ext_3d(fletch_3d.Material3DExt.clearcoat(0.9f32, 0.14f32))',
      'fletch_3d.begin_shader_mode_3d(water_sh, t)',
      'fletch_3d.draw_mesh_3d(water_m, water_tf, fletch_core.TextureId.NONE, fletch_core.WHITE)',
      'fletch_3d.end_shader_mode_3d()',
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
    { label: 'WebGPU / WebGL2 (M1)', value: '60.09 / 60.02 fps' },
    { label: 'Native Metal (M1)', value: '68.8 fps' },
    { label: 'Wasm32 (0 imports)', value: '3.53 MB raw' },
    { label: 'JS Bundle / Heap', value: '−92.7% · 3.84 MB' },
  ],
};

export const DOCS_NAV: DocNavEntry[] = [
  { slug: '', title: 'Getting Started', section: 'Start', order: 1, shortDesc: 'Install Blood 0.0.22, pick pure packages, render a headless frame, and launch a live native window.' },
  { slug: 'packages', title: 'Packages & Migration', section: 'Start', order: 2, shortDesc: 'Acyclic 8-package DAG, granular .Git recipes, allow_callbacks rules, and full beta.11 → beta.12 migration guide.' },
  { slug: 'architecture', title: 'Architecture & Effects', section: 'Start', order: 3, shortDesc: 'caps: [] core boundary, service/layer/provide swap example, generational handles, and 400B PBR ABI.' },
  { slug: 'rendering-2d', title: '2D Rendering, Paths & PostFX', section: 'Rendering & UI', order: 4, shortDesc: 'Camera2D, Batcher, KTX2/mipmaps, HDR/MSAA RTs, Path2D AA, 16 PostFX presets, sprites, particles, and trails.' },
  { slug: 'rendering', title: '3D Rendering & Shaders', section: 'Rendering & UI', order: 5, shortDesc: 'Camera3D, 16-light PBR GGX/clearcoat/SSS, CSM/PCSS, Skybox3D/IBL, WGSL Shader3D, GpuMeshId, glTF, and QEM LOD.' },
  { slug: 'ui-typography', title: 'Studio UI & Typography', section: 'Rendering & UI', order: 6, shortDesc: 'Immediate-mode UiContext, Studio editor widgets, modals, gamepad focus, TTF/TTC/CFF1/SDF, GSUB/GPOS, and bidi.' },
  { slug: 'simulation', title: 'Simulation & Physics', section: 'Physics & World', order: 7, shortDesc: 'fletch_physics2d (Chain2D, 12-color TGS, FPS2) and fletch_physics3d (QuadBvh3D, CCD, 3-phase islands, Ragdoll3D, Cloth3D, FPS3).' },
  { slug: 'world-ai', title: 'World, Terrain & AI', section: 'Physics & World', order: 8, shortDesc: 'TerrainField DDA, decals, prop scatter, Bvh3D, NavMesh3D funnel, TileMap2D, GridAStar, FlowField2D, boids, and IK.' },
  { slug: 'audio-input', title: 'Audio, Input & Replays', section: 'Audio, Platform & Proof', order: 9, shortDesc: 'fletch_audio (WAV/FLAC/QOA/Ogg/MP3, voice stealing, pull threads, DSP), 82-key Input, OS services, and FRPL replays.' },
  { slug: 'backends', title: 'Backends & Wasm32', section: 'Audio, Platform & Proof', order: 10, shortDesc: '7 targets, shared c_shared/ cores, allow_callbacks rules, GpuPassCanvas, 1024-f AudioWorklet, and 4-demo ThinLTO builds.' },
  { slug: 'verification', title: 'Verification & Benchmarks', section: 'Audio, Platform & Proof', order: 11, shortDesc: '92/92 proved kernels, headless testing, property fuzzing, and honest Box2D/Jolt/Raylib head-to-head results.' },
];
