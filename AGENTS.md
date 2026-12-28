# Fletch (Blood)

Native 2D/3D game and graphics engine written in **Blood `0.0.22`** *(earlier Bend 2 archive preserved at git tag `archive/bend2`)*.

## Toolchain & References

- **Pinned compiler:** `toolchain: "0.0.22"` in [workspace.blood](workspace.blood).
- **PATH:** Always run `export PATH="$HOME/.blood/bin:$PATH"` before invoking `blood`.
- **Blood mastery skill:** Read `~/.agents/skills/blood-lang/SKILL.md` (and relevant `references/*.md`) before writing non-trivial Blood code.
- **Design docs:** [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/ROADMAP.md](docs/ROADMAP.md), [docs/COMPARISON.md](docs/COMPARISON.md), and [docs/BENCHMARKS.md](docs/BENCHMARKS.md).
- **Canonical docs site (source of truth):** [site/src/content/docs/](site/src/content/docs/) and generated `/api/` reference (`site/scripts/gen-api-docs.mjs` generates gitignored `api-index.json` at build time, deployed to `https://jonathanperis.dev/fletch/`).
- **Live API lookup:** Never guess `v0.0.x` signatures from `dev` docs. Run `blood map --sig 'fletch_2d.*'` / `blood show --docs <sym>` inside the workspace.

## Documentation as Source of Truth

1. **No progress-note diaries in repo docs:** Never commit milestone logs, adversarial-review dumps, internal ticket IDs, or round-by-round sprint notes to `docs/`, `README.md`, `CHANGELOG.md`, or `site/`. Keep every doc product-grade and timeless.
2. **Update docs and API index together:** Any PR that adds, removes, or changes public APIs, packages, or backend behavior must update `///` doc comments on public items, the relevant guide in `site/src/content/docs/`, and `site/src/data/web-host-sizes.json` when JS web host files change (verified by `node site/scripts/gen-api-docs.mjs --check`).

## Workflow

- **Inner loop:** `blood test` (auto-routes `std.Tape`/fiber tests to VM and host/MemFs/SimDisk tests to native, skipping cached unchanged tests).
- **Finish gate:** `bash scripts/check_ci_invariants.sh && blood check && blood lint pkg/ examples/` (always pass paths to `blood lint` so it doesn't lint `.blood/pkgs/`).
- **Run demo:** `blood run hello_frame.main`.
- **Hot-loop proof:** `blood profile <fn> --prove` (standalone — cannot mix with `--fn`/`--static`/`--asm`/`--release`).
- **Shared native cores:** Edit Metal, Vulkan, and SPSC ring logic only in `c_shared/`, then run `bash scripts/sync_shims.sh && bash scripts/sync_shims.sh --check` (`9/9` mirrors).
- **Pure package boundary:** All pure packages (`fletch_core`, `fletch_audio`, `fletch_physics2d`, `fletch_2d`, `fletch_ui`, `fletch_3d`, `fletch_vk`, `fletch_metal_core`, `fletch_physics3d`, `fletch`) keep `caps: []`, `test_caps: []`, zero FFI, and zero `std.*` effect leaks.

## Non-Negotiable Conventions

1. **Compose on Blood first-party packages:** use `math`, `color`, `image`, `shader`, `noise`, `materials`, `flac`, and `abi` instead of reimplementing decoders, DSP, or vector math.
2. **No ambient mutable globals:** expose immediate-mode ergonomics via `service` + `layer` + `provide`, with explicit lower-level structs underneath.
3. **Handles:** use `@derive(Copy)` generational IDs backed by internal slotmaps (`TextureId`, etc.), never force game state into linear maps everywhere.
4. **No stored capturing closures** (Ownership Rule 15 unbuilt) and **no `dyn` traits**: model callbacks as `service`s and dispatch statically or via tagged `enum`s.
5. **Blood syntax reminders:** `pub`/`priv` explicit, no imports or `::`, no `let mut`, no `as`, no `usize`, `.Some(x)`/`.None`, `let v: view str = s` (no `.view_of()` on `str`), fallible tail calls still require `?`, wrap `provide` when layer init can fail, `@budget(max_heap_allocs: 0)` on hot-loop test wrappers, `priv fn` for test-only helpers.
6. **Pre-alpha discipline:** Blood has no back-compat before `1.0` and known ownership soundness gaps. Keep FFI shims tiny, verify with `--asan` when touching native code, and upgrade `toolchain` only at deliberate milestones.
7. **No AI attribution** in commits, tags, PRs, or issues.
