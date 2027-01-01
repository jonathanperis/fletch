#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

bash scripts/sync_shims.sh --check

LIST="ci/prove_kernels.txt"
if [ ! -f "$LIST" ]; then
  echo "::error::Missing ${LIST}" >&2
  exit 1
fi

kernel_count="$(grep -vE '^[[:space:]]*(#|$)' "$LIST" | wc -l | tr -d ' ')"
unique_count="$(grep -vE '^[[:space:]]*(#|$)' "$LIST" | sed -E 's/[[:space:]]*#.*$//; s/^[[:space:]]+//; s/[[:space:]]+$//' | sort -u | wc -l | tr -d ' ')"
if [ "$kernel_count" -lt 105 ]; then
  echo "::error::Expected >= 105 kernels in ${LIST}, found ${kernel_count}" >&2
  exit 1
fi
if [ "$unique_count" -ne "$kernel_count" ]; then
  echo "::error::Duplicate entries in ${LIST} (${unique_count} unique of ${kernel_count})" >&2
  exit 1
fi
echo "ok: ${LIST} has ${kernel_count} unique kernels"

expected_ver=""
for manifest in pkg/*/package.blood; do
  ver="$(sed -nE 's/^[[:space:]]*version:[[:space:]]*"([^"]+)".*/\1/p' "$manifest" | head -n 1)"
  if [ -z "$ver" ]; then
    echo "::error::Missing version in ${manifest}" >&2
    exit 1
  fi
  if [ -z "$expected_ver" ]; then
    expected_ver="$ver"
  elif [ "$ver" != "$expected_ver" ]; then
    echo "::error::Version mismatch in ${manifest}: got ${ver}, expected ${expected_ver}" >&2
    exit 1
  fi
done
echo "ok: all pkg/*/package.blood manifests match version ${expected_ver}"

pure_pkgs=(
  fletch
  fletch_core
  fletch_2d
  fletch_3d
  fletch_physics2d
  fletch_physics3d
  fletch_audio
  fletch_ui
  fletch_vk
  fletch_metal_core
  fletch_web
)
for pkg in "${pure_pkgs[@]}"; do
  manifest="pkg/${pkg}/package.blood"
  if [ ! -f "$manifest" ]; then
    echo "::error::Missing pure package manifest ${manifest}" >&2
    exit 1
  fi
  grep -Eq '^[[:space:]]*caps:[[:space:]]*\[\][[:space:]]*$' "$manifest" || {
    echo "::error::Pure package ${manifest} must declare caps: []" >&2
    exit 1
  }
  grep -Eq '^[[:space:]]*test_caps:[[:space:]]*\[\][[:space:]]*$' "$manifest" || {
    echo "::error::Pure package ${manifest} must declare test_caps: []" >&2
    exit 1
  }
  if grep -Eq '^[[:space:]]*ffi:' "$manifest"; then
    echo "::error::Pure package ${manifest} must not declare an ffi: block" >&2
    exit 1
  fi
done
echo "ok: all ${#pure_pkgs[@]} pure packages enforce caps: [], test_caps: [], zero ffi:"

python3 - "${pure_pkgs[@]}" <<'PY'
import glob, re, sys

def find_std_leaks(text):
    out = []
    n = len(text)
    pat = re.compile(r'(?m)^pub\s+(?:fn|service|layer)\b')
    def skip_ws_and_comments(idx):
        while idx < n:
            if text[idx].isspace():
                idx += 1
            elif text[idx] == '/' and idx + 1 < n and text[idx + 1] == '/':
                nl = text.find('\n', idx + 2)
                idx = n if nl == -1 else nl + 1
            else:
                break
        return idx
    for m in pat.finditer(text):
        start = m.start()
        j = m.end()
        paren = 0
        bracket = 0
        while j < n:
            ch = text[j]
            if ch == '/' and j + 1 < n and text[j + 1] == '/':
                nl = text.find('\n', j + 2)
                j = n if nl == -1 else nl + 1
                continue
            if ch == '"' or ch == "'":
                q = ch
                j += 1
                while j < n:
                    if text[j] == '\\':
                        j += 2
                        continue
                    if text[j] == q:
                        j += 1
                        break
                    j += 1
                continue
            if ch == '(':
                paren += 1
            elif ch == ')' and paren > 0:
                paren -= 1
            elif ch == '[':
                bracket += 1
            elif ch == ']' and bracket > 0:
                bracket -= 1
            elif paren == 0 and bracket == 0:
                if ch == ';' or ch == '{':
                    break
                if (text.startswith('needs', j)
                    and (j == 0 or not (text[j - 1].isalnum() or text[j - 1] == '_'))
                    and (j + 5 >= n or not (text[j + 5].isalnum() or text[j + 5] == '_'))):
                    k = skip_ws_and_comments(j + 5)
                    if k < n and text[k] == '{':
                        # Collect comment/string-stripped contents of the entire needs { ... } block.
                        depth = 1
                        k += 1
                        parts = []
                        while k < n and depth > 0:
                            c = text[k]
                            if c == '/' and k + 1 < n and text[k + 1] == '/':
                                nl = text.find('\n', k + 2)
                                k = n if nl == -1 else nl + 1
                                parts.append(' ')
                                continue
                            if c == '"' or c == "'":
                                q = c
                                k += 1
                                while k < n:
                                    if text[k] == '\\':
                                        k += 2
                                        continue
                                    if text[k] == q:
                                        k += 1
                                        break
                                    k += 1
                                parts.append(' ')
                                continue
                            if c == '{':
                                depth += 1
                                parts.append(c)
                            elif c == '}':
                                depth -= 1
                                if depth > 0:
                                    parts.append(c)
                            else:
                                parts.append(c)
                            k += 1
                        needs_body = ''.join(parts)
                        if re.search(r'\bstd\.', needs_body):
                            line = text.count("\n", 0, start) + 1
                            out.append(f"{line}: {text[start:text.find(chr(10), start) if chr(10) in text[start:] else n]}")
                        j = k
                        continue
            j += 1
    return out

# Self-test multi-line, nested-brace, comment, and string cases so regressions fail immediately.
assert len(find_std_leaks("pub fn f(\n  x: i32\n) -> i32 needs { std.Io } {}")) == 1
assert len(find_std_leaks("pub fn f() -> i32 needs { Foo { a: 1 }, std.Io } {}")) == 1
assert len(find_std_leaks("pub fn f() -> i32 needs // cap\n{ std.Io } {}")) == 1
assert len(find_std_leaks("pub fn ok(\n  x: i32\n) -> i32 needs { Draw } { std.num.min(x, 1) }")) == 0
assert len(find_std_leaks("pub fn ok(\n  x: i32, // was: needs { std.Io }\n) -> i32 {}")) == 0
assert len(find_std_leaks("pub fn ok() -> i32 needs {\n  // avoid std.Io\n  Draw\n} {}")) == 0
assert len(find_std_leaks('pub fn ok(s: str = "needs { std.Io }") -> i32 {}')) == 0

leaks = []
for pkg in sys.argv[1:]:
    for path in sorted(glob.glob(f"pkg/{pkg}/*.blood")):
        if path.endswith("_tests.blood"):
            continue
        with open(path, "r", encoding="utf-8") as fh:
            text = fh.read()
        for hit in find_std_leaks(text):
            leaks.append(f"{path}:{hit}")
if leaks:
    for item in leaks:
        print(f"::error::Pure package leaks std.* effect in pub signature: {item}", file=sys.stderr)
    sys.exit(1)
PY
echo "ok: zero std.* effect leaks in all ${#pure_pkgs[@]} pure-package pub signatures"

bash -n scripts/sync_shims.sh scripts/build-site-wasm.sh scripts/verify_prove_kernels.sh scripts/check_ci_invariants.sh scripts/install_blood.sh scripts/install_binaryen.sh scripts/retry.sh benchmarks/run_benchmarks.sh
if command -v node >/dev/null 2>&1; then
  node --check benchmarks/bench_wasm_cpu.mjs
fi
if command -v python3 >/dev/null 2>&1; then
  python3 -m py_compile scripts/check_png_parity.py
fi
echo "ok: shell and Python script syntax verified"

if ls docs/ADVERSARIAL-REVIEW-*.md docs/GAP-AUDIT-*.md docs/RAYLIB-PARITY-SPIKE.md >/dev/null 2>&1; then
  echo "::error::Internal audit/progress-note docs are forbidden under docs/" >&2
  exit 1
fi
echo "ok: no internal audit/progress-note docs in docs/"

# Guard against stale/fabricated doc symbols re-entering README, CHANGELOG, docs, or authored site sources.
if grep -rnE --exclude='api-*.json' 'CollisionFilter\.SOLID|source:[[:space:]]*\.Std\b|PulseAudio\(|CapsuleMover|307k tri gpu|spawn_body|TerraGame|draw_casters|: mut [A-Z]|fletch_audio\.Headless\.Audio([^ (A-Za-z0-9_]|$)' README.md CHANGELOG.md docs/ site/src/ >/dev/null 2>&1; then
  echo "::error::Stale/non-existent API token found in documentation:" >&2
  grep -rnE --exclude='api-*.json' 'CollisionFilter\.SOLID|source:[[:space:]]*\.Std\b|PulseAudio\(|CapsuleMover|307k tri gpu|spawn_body|TerraGame|draw_casters|: mut [A-Z]|fletch_audio\.Headless\.Audio([^ (A-Za-z0-9_]|$)' README.md CHANGELOG.md docs/ site/src/ >&2
  exit 1
fi
echo "ok: no stale/fabricated API tokens in docs or site"

# Verify verification.md and BENCHMARKS.md stay synced with site/src/data/web-host-sizes.json.
if ! command -v node >/dev/null 2>&1; then
  if [ -n "${CI:-}" ]; then
    echo "::error::node is required in CI to verify web-host-sizes.json, wasm-sizes.json, and API docs" >&2
    exit 1
  fi
else
  EXPECTED_VER="$expected_ver" node --input-type=module -e '
    import fs from "node:fs";
    const sz = JSON.parse(fs.readFileSync("site/src/data/web-host-sizes.json", "utf8"));
    const fmt = (n) => n.toLocaleString("en-US");
    const initStr = fmt(sz.initialWebGpuBytes) + " B";
    const initGzStr = fmt(sz.initialWebGpuGzBytes) + " B";
    const totStr = fmt(sz.totalBytes) + " B";
    const totGzStr = fmt(sz.totalGzBytes) + " B";
    for (const p of ["site/src/content/docs/verification.md", "docs/BENCHMARKS.md"]) {
      const lines = fs.readFileSync(p, "utf8").split(/\r?\n/);
      const sharedLine = lines.find((l) => /shared (web js host payload|initial webgpu js payload)/i.test(l));
      if (!sharedLine || !sharedLine.includes(initStr) || !sharedLine.includes(initGzStr) || !sharedLine.includes(totStr) || !sharedLine.includes(totGzStr)) {
        console.error(`::error::${p} shared web payload row out of sync with web-host-sizes.json (expected ${initStr} / ${initGzStr} and ${totStr} / ${totGzStr})`);
        process.exit(1);
      }
    }
    const benchLinesForHost = fs.readFileSync("docs/BENCHMARKS.md", "utf8").split(/\r?\n/);
    const hostFileMap = [
      ["bridge.mjs", sz.bridgeBytes, sz.bridgeGzBytes],
      ["host.mjs", sz.hostBytes, sz.hostGzBytes],
      ["wgsl.mjs", sz.wgslBytes, sz.wgslGzBytes],
      ["audio_worklet.js", sz.audioWorkletBytes, sz.audioWorkletGzBytes],
      ["webgl2.mjs", sz.webgl2Bytes, sz.webgl2GzBytes],
      ["demos.mjs", sz.demosBytes, sz.demosGzBytes],
    ];
    for (const [fname, rawB, gzB] of hostFileMap) {
      const row = benchLinesForHost.find((l) => l.startsWith(`| \`${fname}\``));
      if (!row || !row.includes(`\`${fmt(rawB)} B\``) || !row.includes(`\`${fmt(gzB)} B\``)) {
        console.error(`::error::docs/BENCHMARKS.md row out of sync with web-host-sizes.json for ${fname} (expected ${fmt(rawB)} B / ${fmt(gzB)} B)`);
        process.exit(1);
      }
    }
    console.log(`ok: verification.md and BENCHMARKS.md match web-host-sizes.json (${initStr} / ${initGzStr}, ${totStr} / ${totGzStr})`);

    const wasmSz = JSON.parse(fs.readFileSync("site/src/data/wasm-sizes.json", "utf8"));
    const wasmFileMap = [
      ["arena", "collision_arena_web.wasm"],
      ["m15", "fletch_web.wasm"],
      ["nebula", "nebula_drift_web.wasm"],
      ["terra", "terra_bot_web.wasm"],
      ["lantern", "lantern_hollow_web.wasm"],
    ];
    const benchLines = fs.readFileSync("docs/BENCHMARKS.md", "utf8").split(/\r?\n/);
    for (const [k, fname] of wasmFileMap) {
      const v = wasmSz[k];
      if (!Number.isInteger(v) || v <= 0) {
        console.error(`::error::site/src/data/wasm-sizes.json missing or invalid positive integer for ${k}: ${v}`);
        process.exit(1);
      }
      const expected = `| \`${fname}\` | \`${fmt(v)} B\``;
      if (!benchLines.some((l) => l.startsWith(expected))) {
        console.error(`::error::docs/BENCHMARKS.md row out of sync with wasm-sizes.json for ${fname} (expected prefix ${expected})`);
        process.exit(1);
      }
    }
    if (!/^\d+$/.test(String(wasmSz.clangMajor || "")) || !/^\d+$/.test(String(wasmSz.lldMajor || ""))) {
      console.error(`::error::site/src/data/wasm-sizes.json invalid clangMajor/lldMajor: ${wasmSz.clangMajor}/${wasmSz.lldMajor}`);
      process.exit(1);
    }
    console.log("ok: site/src/data/wasm-sizes.json valid and synced with docs/BENCHMARKS.md");

    const fletchTs = fs.readFileSync("site/src/data/fletch.ts", "utf8");
    const mVer = fletchTs.match(/version:\s*\x27([^\x27]+)\x27/);
    const expVer = process.env.EXPECTED_VER || "";
    if (!mVer || (expVer && mVer[1].replace(/^v/, "") !== expVer)) {
      console.error(`::error::site/src/data/fletch.ts SITE_META.version (${mVer ? mVer[1] : "missing"}) out of sync with manifests (${expVer})`);
      process.exit(1);
    }
    console.log(`ok: site/src/data/fletch.ts version matches manifests (${mVer[1]})`);
    const mTest = fletchTs.match(/testCount:\s*(\d+)/);
    const mProp = fletchTs.match(/propertyCount:\s*(\d+)/);
    const mProof = fletchTs.match(/proofCount:\s*(\d+)/);
    if (!mTest || !mProp || !mProof) {
      console.error("::error::Missing testCount, propertyCount, or proofCount in site/src/data/fletch.ts");
      process.exit(1);
    }
    const proveLines = fs.readFileSync("ci/prove_kernels.txt", "utf8").split(/\r?\n/).map((l) => l.trim()).filter((l) => l && !l.startsWith("#"));
    if (Number(mProof[1]) !== proveLines.length) {
      console.error(`::error::site/src/data/fletch.ts proofCount (${mProof[1]}) out of sync with ci/prove_kernels.txt (${proveLines.length})`);
      process.exit(1);
    }
    let repoTests = 0;
    let repoProps = 0;
    const walk = (dir) => {
      for (const ent of fs.readdirSync(dir, { withFileTypes: true })) {
        if (ent.name === ".blood") continue;
        const full = `${dir}/${ent.name}`;
        if (ent.isDirectory()) walk(full);
        else if (ent.name.endsWith(".blood")) {
          const src = fs.readFileSync(full, "utf8");
          repoTests += (src.match(/^test "/gm) || []).length;
          repoProps += (src.match(/^test "property:/gm) || []).length;
        }
      }
    };
    walk("pkg");
    walk("examples");
    if (Number(mTest[1]) !== repoTests || Number(mProp[1]) !== repoProps) {
      console.error(`::error::site/src/data/fletch.ts counts out of sync (got testCount=${mTest[1]}, propertyCount=${mProp[1]}; actual repo tests=${repoTests}, properties=${repoProps})`);
      process.exit(1);
    }
    console.log(`ok: site/src/data/fletch.ts matches repo tests (${repoTests}) and properties (${repoProps})`);
  '
  KERNEL_COUNT="$kernel_count" node --input-type=module -e '
    import fs from "node:fs";
    const k = process.env.KERNEL_COUNT;
    const checks = [
      ["README.md", new RegExp("`" + k + "` statically proved")],
      ["docs/ARCHITECTURE.md", new RegExp("lists `" + k + "` hot-loop kernels")],
      ["docs/COMPARISON.md", new RegExp("`" + k + "` hot-loop kernels")],
      ["docs/COMPARISON.md", new RegExp("`" + k + "` statically proved hot-loop kernels")],
      ["docs/ROADMAP.md", new RegExp("`" + k + "` CI-enforced `--prove` kernels")],
      ["docs/BENCHMARKS.md", new RegExp("list of `" + k + "` hot-loop kernels")],
      ["site/src/content/docs/verification.md", new RegExp("`" + k + "` platform-independent hot-loop kernels")],
      ["site/public/site.webmanifest", new RegExp("\\b" + k + " proved kernels\\b")],
    ];
    for (const [file, re] of checks) {
      const src = fs.readFileSync(file, "utf8");
      if (!re.test(src)) {
        console.error(`::error::${file} proved-kernel count out of sync with ci/prove_kernels.txt (${k})`);
        process.exit(1);
      }
    }
    console.log(`ok: docs/ and site verification.md match ci/prove_kernels.txt (${k})`);
    const ft = fs.readFileSync("site/src/data/fletch.ts", "utf8");
    if (/\b\d+ proved kernels\b/.test(ft)) {
      console.error("::error::site/src/data/fletch.ts hardcodes proved kernels count instead of ${SITE_META.proofCount}");
      process.exit(1);
    }
    if (!ft.includes("# " + k + " / " + k + " kernels pass")) {
      console.error(`::error::site/src/data/fletch.ts PROOF_SAMPLE out of sync with ci/prove_kernels.txt (${k})`);
      process.exit(1);
    }
    const ws = JSON.parse(fs.readFileSync("site/src/data/wasm-sizes.json", "utf8"));
    const cmp = fs.readFileSync("docs/COMPARISON.md", "utf8");
    const nebKb = Math.round(ws.nebula / 1000);
    if (!cmp.includes("`" + nebKb + " KB` raw")) {
      console.error(`::error::docs/COMPARISON.md lean floor out of sync with wasm-sizes.json (expected ${nebKb} KB raw)`);
      process.exit(1);
    }
    console.log("ok: site/src/data/fletch.ts DOCS_NAV/PROOF_SAMPLE and docs/COMPARISON.md lean floor synced");
  '
fi

# Verify every fletch_<os>_* FFI symbol declared in <os>_ffi.blood exists in its headers with matching C parameter arity.
python3 - <<'PY'
import glob, re, sys

specs = [
    ("win", "pkg/fletch_win/win_ffi.blood", "pkg/fletch_win/win"),
    ("mac", "pkg/fletch_mac/mac_ffi.blood", "pkg/fletch_mac/mac"),
    ("ios", "pkg/fletch_ios/ios_ffi.blood", "pkg/fletch_ios/ios"),
    ("linux", "pkg/fletch_linux/linux_ffi.blood", "pkg/fletch_linux/linux"),
    ("android", "pkg/fletch_android/android_ffi.blood", "pkg/fletch_android/android"),
]

def split_top_level(s):
    out, cur, depth = [], [], 0
    for ch in s:
        if ch in "([<":
            depth += 1
        elif ch in ")]>":
            depth -= 1
        if ch == "," and depth == 0:
            item = "".join(cur).strip()
            if item:
                out.append(item)
            cur = []
        else:
            cur.append(ch)
    item = "".join(cur).strip()
    if item:
        out.append(item)
    return out

def blood_param_c_arity(ty):
    ty = ty.strip()
    for pfx in ("mut ", "view "):
        if ty.startswith(pfx):
            ty = ty[len(pfx):].strip()
    if ty == "str":
        return 2
    if ty.startswith("[") and ty.endswith("]") and ";" not in ty:
        return 2
    return 1

# Self-test slice/str/array C ABI arity rules.
assert blood_param_c_arity("u64") == 1
assert blood_param_c_arity("str") == 2
assert blood_param_c_arity("view str") == 2
assert blood_param_c_arity("mut [f32]") == 2
assert blood_param_c_arity("[f32; 4]") == 1

def parse_c_decls(h_dir, prefix):
    decls = {}
    for hp in sorted(glob.glob(f"{h_dir}/*.h")):
        txt = open(hp, "r", encoding="utf-8").read()
        txt = re.sub(r"/\*.*?\*/", " ", txt, flags=re.S)
        txt = re.sub(r"//[^\n]*", " ", txt)
        for m in re.finditer(rf"\b({prefix}_[a-z0-9_]+)\s*\(([^;{{}}]*?)\)\s*;", txt, re.S):
            sym, raw = m.group(1), m.group(2).strip()
            arity = 0 if (not raw or raw == "void") else len(split_top_level(raw))
            decls[sym] = (arity, raw)
    return decls

errors = []
total = 0
for osname, ffi, hdir in specs:
    prefix = f"fletch_{osname}"
    c_decls = parse_c_decls(hdir, prefix)
    txt = open(ffi, "r", encoding="utf-8").read()
    # Ensure every quoted symbol name is parsed by the extern matcher too.
    all_syms = set(re.findall(rf'"({prefix}_[a-z0-9_]+)"', txt))
    parsed_syms = set()
    for m in re.finditer(rf'\bfn\s+[a-z0-9_]+\s*\(([^)]*)\)(?:\s*->\s*[^=\n]+)?\s*=\s*"({prefix}_[a-z0-9_]+)"', txt, re.S):
        params_raw, sym = m.group(1), m.group(2)
        parsed_syms.add(sym)
        total += 1
        params = split_top_level(params_raw)
        b_arity = sum(blood_param_c_arity(p.split(":", 1)[1]) for p in params if ":" in p)
        if sym not in c_decls:
            errors.append(f"{osname}: missing declaration in {hdir}/*.h for {sym}")
        elif c_decls[sym][0] != b_arity:
            errors.append(f"{osname}: arity mismatch for {sym}: blood_c_arity={b_arity} vs header={c_decls[sym][0]} ({c_decls[sym][1]})")
    for sym in sorted(all_syms - parsed_syms):
        errors.append(f"{osname}: failed to parse extern signature for {sym} in {ffi}")
if errors:
    for err in errors:
        print(f"::error::{err}", file=sys.stderr)
    sys.exit(1)
print(f"ok: all 5 native backend headers match every *_ffi.blood symbol and C arity ({total} checked)")
PY

if command -v node >/dev/null 2>&1; then
  node site/scripts/gen-api-docs.mjs --check --require-all-docs
elif [ -n "${CI:-}" ]; then
  echo "::error::node is required in CI to verify API docs and web-host-sizes.json" >&2
  exit 1
fi
