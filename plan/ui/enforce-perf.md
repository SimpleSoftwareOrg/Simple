# Simple UI: enforcement map and performance tracking

*2026-12-06 · revision 4 · planning analysis, read-only except the probes in `/data/simple-ui/plan/probes-enf/` ·
for the UI lead*

**Revision 4** makes review 3's edits (`plan/ui/review-3.md` §5) and follows `plan/ui/simple-fit.md` rev 3 (cited
`sf`), `plan/ui/build.md` (cited `bd`) and `plan/ui.md`. The design it enforces:
- one discrete input per `ui.input` event, text code points in the same stream, at most 32 a refresh;
- at `rt.started`, `ui.paint` only emits `ui.fault {START}`; `screen.view` ends the start step with
  `ui.table_set {START}`, and paint's `ui.table_set` handler makes the one show of that step;
- a region's epoch moves on any hit-row change; each input carries `frame_oldest`;
- no periodic wake; the ladder's deadline counts only silence; answers are checked against a (frame, digest) ring
  of unanswered frames; while the display is `failed`, every input is refused;
- the driver decides nothing: its ten behaviours are `sf` §R.2's; the out-of-service scene is baked data; input on a
  stopped host is held per D22, never dropped; re-seals are recorded `ui.device`, at most 3 in a row;
- the BI2 list has five readers (`sf` §R.3).

The changes are listed in §7.

**Tags.** **[F]** a fact, with `file:line`, a commit or the command output in the probes directory. **[P]** a
proposal. **[E]** an estimate quoted from `sf`. **[U]** unverified. Paths:
- `shaders/…`, `research/…`, `vksc/…` are under `/data/simple-ui`;
- `plan/…`, `tools/…`, `lib/…` are Simple's tree at the plan base `838159d6`;
- `gate:` is `Mivr/c-rigor-gate` main at `eb59ec7a`, read through `/data/gate-wt/lane1-main` with `git show`.

Mivr/rigor-c was archived on 2026-12-05 after its C moved into the gate, so new judges go into the gate.

## 0. Short answer

- **Most classes can be removed before the first run.**
  - The gate already owns the C-side checks: purity, static memory, RAM budget, recursion, limits, sanitizers,
    fuzzing, complexity classes and replay oracles. The UI needs only new *settings* for them, plus `symbols` rows
    for the linked Vulkan loader (N2).
  - The gate needs ten new product-independent pieces: N1, N3, N4, N6, N7, N11, N12, N16, N17 and N18.
  - Simple needs its own tests: N5, N8–N10, N13–N15 and N19–N24.
- **No check is advisory.**
  - Until Simple is registered and the farm image carries Vulkan, every UI merge runs, in order:
    `tools/wave5-check.sh`, `verify_w5.sh` (unchanged; it builds and tests the tree), then `tools/ui-check.sh`,
    which reads verify's results. The UI lead's merge routine greps both pass lines (§2.6).
  - **`ui-check.sh` is phase-staged.** It declares the steps of the current phase, and its pass line says `k of k`.
    Phase A has 5 steps (about 3 minutes); phase D has 12 (about 14 minutes).
  - Each step moves into the gate by a stated rule.
- **Performance gates on deterministic numbers.**
  - Instruction counts: on this host they vary by at most 6 in 29.8 M, against σ ≈ 15 % for wall time.
  - Groups, syncs and event bytes, counted under `simfs` from phase C. `sf`'s estimate is **3,208 B, 3 groups =
    6 fsyncs a tap**, and 1 group = 2 fsyncs a frame (§3.2).
  - Sizes and static memory. Base and head run in **one action** on one machine (§3.5).
  - Wall time, GPU, wasm/WebGPU and target-storage fsync times are tracked nightly with noise bands.
  - Hard limits are enforced by `tools/ui-release.sh` until the gate's nightly verdict covers Simple (§3.6).
- **What blocks it** (§5): branch `ui` and its `lib/ui` scope lines (phase A); the gate's Vulkan items and pin move
  (phase B); the BV1, BI2 and D22 rulings (phase C); the plain validation layer and CBMC; the owner's D4, D7, D8
  and D9.
## 1. What enforces today

### 1.1 The gate **[F]**

`gate/order.txt` at `eb59ec7a` lists 26 gates in grade order. Each judge reads only the files its manifest names
(`docs/judges.md`). The relevant ones for UI, with what they catch:

| Gate | Catches (relevant to UI) |
|---|---|
| `contract`, `suppressions`, `semantic-suppressions` | Edits outside the task, suppression pragmas and attributes, macro tricks, inline asm. All read from the preprocessed text (`docs/product-checks.md`) |
| `buckfiles` | Only gate macros with literal arguments; every code file is in the layout |
| `symbols` | Per-module import allowlist and deny list; `mutable-data` without `allow_mutable_data`; `ram-over-budget` and `ram-unbudgeted` against `ram-budget.toml` (`docs/product-checks.md:146,151`); thread declarations |
| `layering`, `decoupling` | Module borders, declared deps equal to used deps, frozen interfaces. Both have shrink-only baselines (commit `9c198ac9`, #456) |
| `structure` | Recursion, and the limit table: 20 lines, 20 statements, 4 params, nesting 3, cyclomatic 10, 500-line files. Tests get 30/30 (`d92444de`) |
| `mode-divergence`, `applicability` | Release facts against the san/msan/tsan twins; which checks apply, from computed facts |
| `tests-release`, `-san`, `-msan`, `-tsan` | Every id in the **gate-owned** `expected-tests.json` passed with an assertion; none missing or removed |
| `fuzz`, `sim`, `oracle` | libFuzzer targets; whole-app simulation (200 seeds at merge, 2,000 nightly, `docs/grade.md:217`); byte-identical replay against a reference trace, with hidden traces |
| `perf` | Instruction and libc-byte counts at two sizes against a declared complexity class (`docs/perf.md:227`, `:249`) |
| `mutants`, `witness-tests`, `mutants-witness` | Mutation testing and witness tests |

**Registering a product** **[F: `docs/products.md`]**: a gate-owned `products/<p>/` (`product.toml`, `policy.toml`,
`expected-tests.json`, `tasks/`, optional architecture, decoupling, baseline and RAM-budget files), and the gate as
the product's `gate` submodule. Registered: `annas-c`, `business-apps`, `selftest`. Simple is not; it pins `225280d`
(2026-11-22). Ruling BR2 (`plan/wave5/rulings.md:1632`): the gate registers Simple's `main` now; the owner signs
the baselines.

**Simple's spec `plan/gate-events.md` at `eb59ec7a`:** step 0's `layering`/`symbols` baselines merged (#456); G1
`scopes` judge exists but is not yet wired into the grade (`docs/scopes.md:7`); G2–G7 not started. The gate also
builds **wasm32** (`c_wasm`, freestanding clang-19 + lld, no libc), "not graded", an artifact only
(`docs/toolchain.md:248-308`). **Pending** that matters here (`gate-plan-2026-12.md` §3): C4 (a judge reads only
manifest files), O2b (`magic-literal`, #269), E3j (lock judge), G4–G6, C5 (judge scale tests), and the open
false-PASS holes A1/A2 (a harness can neutralise fuzzing; no product passes a corpus).

### 1.2 Simple's interim checks (wave 5) **[F]**

`tools/wave5-check.sh` runs five checks before every merge (ruling H1, `rulings.md:160`): `evlock.py lint`,
`check`, `grows <base>` (catalog lock rows, append-only), `evborders.py` (borders from `tools/evscopes.toml`, which
also lists the libraries each kind may use, e.g. `view_may_use`) and `evlimits.py` (the limit table with
`[[limits.allow]]`). `/data/simple-wt/verify_w5.sh` then builds the whole tree in release and san and requires
exact result and test counts before it pushes. Fuzz: 60 targets pass `-runs=200000` under a 10-minute standard
(`fuzz-sweep-2026-12-03.md`). H1: these scripts are "temporary and go when the gate takes them over".

### 1.3 The UI prototype's checks **[F: `shaders/README.md`, `spv_lint_probe.txt`]**

- `shaders/run.sh` validates with naga 31 and emits SPIR-V 1.0 per entry point with `--index-bounds-check-policy
  Restrict` (`run.sh:53`); the Rust host compares every logic buffer with a CPU twin (demo, defects, pathological
  trees, 201 widths, 1,000 fuzz scenes).
- The `check` pass: invalid, outside-parent, text-overflow, tap-target, sibling-overlap, token, contrast, empty.
  No focus traversal (`README.md:308`); contrast uses the nearest filled ancestor (`:309`).
- All 19 loops of the 6 hand-written WGSL files are `for (var x = …; x < UPPER_CONST; x++)`. The 8 logic SPIR-V
  modules have no `OpTypeFloat`, atomics, barriers or image ops; only `fullscreen_vertex` and `shade_pixel` use
  floats. SPIR-V total: 325,536 bytes.

### 1.4 Performance tooling today **[F]**

- **Gate `perf`:** `perf_event_open` user instructions plus libc bulk bytes, median of 7, at n and 4n; a class is
  judged inside one action, raw counts are never compared across machines; run agreement bound
  `16 + max(a, b)/32768` (`docs/perf.md:114`). It says the counter "is not readable on the Zen 4 workstation"
  (`:72`): no longer true on this host (§1.5); inside a container [U].
- **Wave 5 (P701, `plan/wave5/perf.md`):** `tools/bench/perf/perf.py` and `phase3/bench.py` pin with `taskset`,
  take the best of five, log `/proc/loadavg` beside each figure, and attribute instructions with callgrind.
  Results are markdown tables; nothing is tracked over commits or gated. (T521b is the module test kit
  `lib/rt/evtest`, `runtime.md:2384`, not a bench.)
- **lang-bench `uiloop/m`:** runs a command in its own cgroup and appends `wall_s`, `cpu_s`, `peak_anon_mb`,
  `written_mb` to `.meter.jsonl`; `loop_bench.sh` does 10 metered reps.

### 1.5 Tools on this machine (probes, 2026-12-06, load 20.7) **[F: `tools.txt`, `probes*.txt`]**

| Tool | State |
|---|---|
| `perf` (`perf_event_paranoid` = 2) | Works for own processes: `instructions:u` on the probe = 29,767,175–181 over 7 runs; pinned 175–176 |
| `valgrind` 3.26 (callgrind) | Works; exactly 29,782,369 twice |
| `hyperfine` 1.19 | Works; 3.4 ms ± 0.5 ms, range 3.0–5.3 ms (30 runs) |
| `bpftrace`, `systemd-run`, `taskset`, `chrt`, `bwrap`, `flock` | Present |
| cpuset for user scopes | **Not delegated**: the user manager has `cpu memory pids`. `AllowedCPUs=30-31` was ignored (`Cpus_allowed_list: 0-31`) |
| clang 22 wasm32, `/usr/lib/llvm-22/bin/wasm-ld`, node 22.23 | Native and wasm32 builds of the probe layout give the same hash `4249a815`. With the gate's **pinned** lld the identity is also shown (`build.md` §6.1, 7,264 B, imports `[]`) |
| naga 31 | Only `/data/simple-ui/cache/tools/bin/naga` |
| spirv-val, spirv-dis, pcconvk, vkscpcinfo | Only in `/data/simple-ui/vksc/install/bin`. `spirv-val --target-env vulkan1.2` passes `bin_tiles.spv` |
| `VK_LAYER_KHRONOS_validation` (plain Vulkan) | **Missing.** Only the SC layer `vksc/install/.../VkSCLayer_khronos_validation.json` exists |
| lavapipe (Mesa 26.2.4, LLVM 22.1.2) | `timestampComputeAndGraphics`, period 1 ns, 64 valid bits, `VK_EXT_calibrated_timestamps`, `robustBufferAccess2`, `pipelineStatisticsQuery` |
| CBMC, Kani | **Missing** (only `~/bin/cbmc-gcc-shim`) |
| `emcc`, `wasmtime`, `wasm-opt`, `bloaty`, `stress-ng`, `cset`, `numactl` | Missing (none needed) |
| GPU | One AMD card (`0x1002`, `card1`); not touched by these probes |

## 2. Enforcement map

### 2.1 Where and when

- **E (edit):** the agent's own loop. `ui check` runs locally in under a second: L0–L2 at small breadth, with
  grouped text findings.
- **M (merge):**
  - **M-gate** is a gate grade on the RE farm, once Simple is registered.
  - **M-ui** is `tools/ui-check.sh`, run by the lead at every UI merge (§2.6). It is mandatory, and it carries every
    Vulkan, wasm and JS check until the gate does.
- **N (nightly):** the real GPU (under D7), long fuzz, CBMC over larger bounds, a soak, wall clock, wasm/WebGPU
  times.
- **R (release):** `tools/ui-release.sh` (§3.6).

Catalog ids are from `gate:docs/problem-classes/catalog.csv` (UI-01..19, A11Y-01..17, PERF-01..17, TXT-01..15)
**[F]**. Kind names are `sf` §4's.

### 2.2 The map (class → mechanism → where → when)

| # | Class (catalog id) | Removed or detected by | Where | When |
|---|---|---|---|---|
| 1 | OOM at run time, our allocations (vksc #1) | Static memory table; `vkCreate*`/`vkAllocate*` importable only by the startup module (N2); SC emulation counts objects against the reservation (N4) | M-gate; M-ui | M |
| 2 | Driver allocation failure mid-frame (#2, UI-05) | Nothing is created per frame (N2); the fault-injection link returns every `VK_ERROR_OUT_OF_*` from submit, acquire and present, and each must become its event (N13) | tests | M |
| 3 | Shader compile or stall at run time (#3, UI-06) | Offline SPIR-V embedded and hash-checked; pipelines created only by the startup module (N2); startup self-test (N14) | M-gate; M-ui | M |
| 4 | Driver shader-compiler bug (#4, UI-14) | Small feature surface (N1); only bin and raster ship (W13); self-test at every boot (N14); GPU bin vs C bin on the real GPU (N5) | M; N; boot | M, N |
| 5 | Device lost or hang (#5) | **Driver:** the fence/acquire deadline (BI2 reader 2) sits below the kernel watchdog. A timeout, `DEVICE_LOST`, `OUT_OF_DATE` or `SURFACE_LOST` re-seals (rung 1) and pushes a recorded-only `ui.device {RESEAL}`; after 3 in a row, `ui.device {GIVE_UP}` and every show is answered `ui.presented {NO_DEVICE}`. Nothing else is decided there. **`ui.paint`'s ladder (`sf` §5.1):** any `ui.presented` with frame ≥ the oldest awaited answers; it is checked against **its own frame's entry** in a (frame, digest) ring of unanswered frames (a `CAP` row); an answer for a frame not in the ring changes nothing; every answer resets the countdown, so the deadline counts only silence; a tick that finds the wait open posts a wake; at `rt.started` paint emits only `ui.fault {START}`, which does not set `failed`, and the start step's one full show posts the wake; a mismatch never re-shows in its answer step; CPU path at 3 failures, `DEAD` at 6; while `failed`, every input gets `ui.input_refused {DISPLAY}`. Tests N24; BI4 fuzz with long frame runs; worst-case frame timed (M10) | tests; N | M, N |
| 6 | Unbounded shader loop (#6, UI-02) | W7 (constant bounds), W8 (work budget per invocation) | N1 | M (E) |
| 7 | Out-of-bounds access (#7, MEM-01/02) | Source clamps first (W14). Then naga `ReadZeroSkipWrite` pinned (W12), `robustBufferAccess`, GPU-AV (N3). C side: ASan/UBSan, fuzz, CBMC (N11). Tint clamps on the web; W14 makes that unreachable | N1; M-ui | M |
| 8 | Resource leaks (#8, MEM-16) | `vkDestroy*`/`vkFree*` importable only by the shutdown module (N2); live objects at `vkDestroyDevice` fail (N3); the SC ICD counts objects | M-ui | M |
| 9 | Swapchain or present errors, resize (#9) | A fixed-size X11 window (min = max) on the desktop, and a full-screen till at a designed size, where `ui.paint` letterboxes any other size (`ui.surface`). A later resize is a re-seal. Rung 1 is one re-seal module (startup steps 8–11) with its own N2 row and N13 tests, the R5 exception. Each re-seal pushes `ui.device {RESEAL}` (recorded only), at most 3 in a row, then `GIVE_UP`; then `ui.surface_seen`, at most one a refresh | tests; N2 | M |
| 10 | Float differences across GPUs (#10, UI-14) | No float in logic WGSL (W6). Pixels: until coverage is integer, the pinned CPU rasteriser is the only pixel check; then C = GPU pixels | N1; tests | M |
| 11 | Nondeterministic ordering (#11) | W1–W3; every scene runs twice with equal bytes | N1; tests | M |
| 12 | Synchronisation hazards (#12) | Command buffers recorded once; sync validation on that fixed stream; any message fails (N3) | M-ui | M |
| 13 | Font and glyph failures (#13, UI-15, TXT-12) | Atlas generated from DejaVu Sans Mono: Latin, Cyrillic, „ “ – — €, №, and the two glyphs the code draws itself, "…" (truncation) and U+FFFD (replacement); review 3 counts 295 **[U until the atlas probe is re-run]**. A generated test draws every glyph and the missing-glyph path; N8 sweeps `bg` with real menu names | tests | M |
| 14 | Layout cycles, runaway trees (#14) | `parent < index` by construction; CBMC for bounded trees (N11); fuzz | M-gate; N11 | M, N |
| 15 | Input races (#15, UI-08) | **One discrete input per `ui.input` event** (DOWN, UP, CANCEL, KEY, TEXT with one UTF-8 sequence, or one move-only record a refresh), at most 32 a refresh, the rest held per D22. A step holds at most one activation, and each input's handlers see every earlier input's records folded. `ui.pointer`'s handler decides and emits `ui.press`, `ui.focus`, `ui.caret`, `ui.scroll`, `ui.edit`, `ui.activate`, `ui.stale`, `ui.input_refused`; folds only fold (AE1). Tests N22: `two_pay_taps_in_one_refresh_make_one_sale`, `plus_one_twice_in_one_refresh_adds_two`, `five_then_enter_in_one_refresh_tenders_five` | tests | M |
| 16 | Clock read outside the list (TIM; BI2) | The five BI2 readers of `sf` §R.3, and only they: (1) the display half's monotonic port, diagnostics → `ui.timing`; (2) the fence and acquire deadline, same port → `ui.device`; (3) OS event stamps → `ui.timing`; (4) GPU timestamps → `ui.timing.gpu_raster_max_us`; (5) JS clocks behind `simple_port`'s `clock_now_ms` and `wall_now_utc`. Both kinds are recorded only. Enforced by `symbols` rows and source rules (N2), a plan test that no handler or fold names `ui.timing` or `ui.device` (N21), no time field in `ui.input` or `ui.presented`, and the JS lint (N18). No node field depends on time (no animation in v1) | M-gate; M-ui step `syms` | M |
| 17 | Missing feature or wrong driver (#17) | The feature checklist is generated from the reservation table; a miss is a startup event; lavapipe and SC emulation run the checklist | M-ui | M |
| 18 | Driver update changes behaviour (#18, HW-24) | Self-test goldens at boot; the driver id and version are on every self-test and perf record; nightly diff | boot; N | N |
| 19 | Token violations (L0) | Typed C API with token enums; gate `magic-literal` (O2b, #269); W9 for WGSL; check bit `token` | compile; M-gate; N1; N7 | E, M |
| 20 | Overflow at any capacity | Designed behaviour per cap; generated cap-fill tests (N6) | tests | M |
| 21 | Containment, viewport, overlap, uneven, empty (L1, UI-11) | `lib/ui/check` in debug builds (E); the gate's `ui` judge with gate-owned thresholds (N7) | E; N7 | E, M |
| 22 | Contrast (A11Y-03) | Integer contrast table against the **composited** background; swept over themes | N7 | E, M |
| 23 | Tap size (A11Y-04) | Gate-owned minimum, 44×44 px at scale 1 | N7 | E, M |
| 24 | Text overflow, translated text (UI-16, TXT-14) | `text-overflow` over the locale × data sweeps (N8); truncation at a code point with "…" sets the overflow flag | N7, N8 | M |
| 25 | Focus order, focus indicator (A11Y-07/08) | Reading order unless a gate-reviewed override; a visible focus state; the Tab walk (N15) | N7; tests | M |
| 26 | No accessibility tree, missing name (A11Y-01/02) | The table exports role, name and state; a name is required on every interactive node | N7 | M |
| 27 | Nondeterministic frame | Same table gives the same `ui.prims`, `ui.hits`, `ui.glyphs`, `ui.regions` bytes, run twice and in a fresh process | tests | M |
| 28 | Replay mismatch | Verifying replay re-runs `screen.view`, `ui.paint` and `ui.pointer` and compares their outputs with the stored records; each `ui.presented.dlist_digest` equals the folded `ui.dlist`'s digest (N10) | tests (gate `oracle` shape) | M |
| 29 | Shader/C divergence | Shipping path: GPU bin vs C bin, tile lists byte-equal. The test-only WGSL layout/emit/hit/check stay a bulk differential against the C (N5) | M-ui (lavapipe); N (real GPU) | M, N |
| 30 | Validation-layer messages | Core + sync + GPU-AV + thread safety + live objects; any message fails (N3) | M-ui | M |
| 31 | SC rule breaks | SC variant: SC layer + `pcconvk` + Emulation ICD on lavapipe; any fault or message fails (N4) | M-ui | M |
| 32 | wasm vs native divergence; wasm reaching outside | Equal bytes in node and native (N12, identity with the pinned lld shown in `bd` §6.1). Pure modules import nothing; the app module imports exactly the `simple_port` table (`--expect-import`), and only the web root declares `import_module` (source rule) | M-ui → M-gate | M |
| 33 | Perf regression (PERF-12, UI-04, UI-12) | §3: instruction delta in one action, signed budgets, complexity classes | M-ui → M-gate | M; N tracked |
| 34 | Memory growth (MEM-16) | `mutable-data`, `ram-over-budget`; Vulkan structs in the root's static block (`vkdrv`); the device memory total is a generated constant checked by `_Static_assert`; soak: VmHWM and object counts flat; JS heap flat on the web | M-gate; N; R | M, N, R |
| 35 | Slow start (UI-19, PERF-11) | Startup instructions gated; device and pipeline wall time tracked | M; N | M, N |
| 36 | Input-to-display latency (UI-07, UI-17) | Groups per tap gated (M13); fsync time on the target storage (M14) and `input_to_present_max_us` from `ui.timing` (M5) tracked | M; N | M, N |
| 37 | Flashing and motion (A11Y-10) | Over a replayed session, luminance flips per second per region ≤ 3 | tests | M (later) |
| 38 | Aesthetic regressions (L7, L8) | Vision judge with a checklist, on a sample; owner review | outside the gate | sampled |
| 39 | Screen freezes when the host stops | **The driver decides nothing.** The trigger is the host's own state, handed over by the root (the loop's `low_space`, the last `evhost_run` result: `POISONED`, `REFUSALS`, `IO`, closed). The scene is a display list baked at build time from the till's config by a rule in `apps/uidemo`, with its digest; the driver holds no text. **Input follows D22:** on `LOW_SPACE`/`FULL` the input half holds the refused input and reads nothing more; when space returns, the held input and the OS queue go in, stamped `frame_oldest = 0`, and are refused as `ui.stale {OUT_OF_SERVICE}`; OS loss is recorded as `ui.device {OS_DROPPED}`. On `POISONED`, `REFUSALS`, `IO` or closed it holds and reads nothing (the dead-host reading, a question to the wave-5 lead). Tests N19 | tests | M |
| 40 | Invalid UTF-8 (TXT-02) | `lib/ui/text` decodes with replacement (maximal subpart → U+FFFD). `ui.pointer` turns a text code point into `ui.edit` text and refuses surrogates and values above U+10FFFF as U+FFFD, so stored edits are valid; `screen.view` decodes mirrored facts the same way. Fuzz: every byte string decodes to valid UTF-8 (N20) | tests; M-gate `fuzz` | M |
| 41 | Keyboard layouts (TXT-01, INP) | The OS layout makes the code points (X11 `XLookupString`/xkbcommon, `beforeinput` on the web); the driver passes them verbatim in `ui.input`, so replay never re-maps; the module decides (insert, or refuse non-digits). Recorded OS-event tests for us, bg phonetic, bg BDS, dead keys (N20) | tests | M |
| 42 | Stale taps (UI-08) | Each input carries `frame_oldest`, the oldest frame that may still be on screen (0 while the out-of-service scene shows, always stale). A region's epoch (in `ui.dlist`) moves on any change of a hit row in it (rect, clip, key, flags, visibility), not on prims; `cover_frame` moves when a region is added, removed or reordered, or the viewport or tracks change. A hit is decided only when `f ≥ cover_frame` and `epoch[r] ≤ f`; else `ui.stale`. Tests N22: `same_rects_new_keys_make_a_tap_stale` (category switch); a press highlight does not make its own up stale | tests | M |
| 43 | Two frames in one step (review-1 B2) | By construction: table deltas and `ui.table_set` come only from `screen.view`'s `ui.vsync` and `rt.started` handlers; `ui.show` and the slot deltas only from `ui.paint`'s `ui.table_set` handler; paint's `rt.started` handler emits only `ui.fault {START}`. So the start step has exactly one show, and every other step at most one. The `ui.dlist` fold numbers frames, and a skipped number raises the saturating `numbering_faults` counter (a fold cannot refuse), asserted 0. N21 pins the graph | tests → M-gate (G5) | M |
| 44 | Step bound overflow (review-1 B3) | One discrete input per `ui.input` event, so one activation per step. Delta kinds' `most` equals the events of a full table (nodes 7, strings 2, tracks 1; prims 9, hits 2, glyphs 2, regions 1). Bounds pinned **[E `sf` §2.5]**: `C(rt.started)` = **1,475,528 B, the largest**; `C(ui.vsync)` = 1,475,408; `C(ui.table_set)` = 852,728; `C(ui.input)` = 1,432, with `C(ui.activate)` = 608 over **every** handler (`bill.lines`, `bill.pay`, `screen.nav`). All ≤ the till's `step_bytes` (2,097,152) ≤ `EV_MAX_STEP_BYTES`; `inbox_inputs` = 40 entries. `the_till_step_bounds_are_pinned` takes the handlers from the plan (N21) | tests → M-gate (G5) | M |
| 45 | Hit and paint disagree (review-1 M1) | One layout: the pointer reads the hit rows `ui.paint` wrote, which are the rects the driver drew. Viewport, scale, tracks and epoch are in `ui.table`; region epochs and `cover_frame` in `ui.dlist`. Digests over canonical encodings, one `lib/ui/digest`. Tests: hit rows = `lib/ui/layout` rects for every frame; module digest = hostsim driver digest for every frame (N22, N10) | tests | M |
| 46 | JS driver failures (review-1 M12) | Node with fakes from recorded scripts (N18), then headless Chrome replay with scripted clocks (N23); any uncaught exception, rejection, `uncapturederror`, error scope or `device.lost` fails; JS capped at 1,200 lines, 400 a file | M-ui → M-gate | M |
| 47 | **Browser log taken as durable** (review-2 N-M6) | D9: the browser build is a test and demo target. Its composition routes no `till.sale_closed` and refuses to start as a till; a test reads the web composition's routing table | tests | M |
| 48 | A changed fact never repainted (review-2 m7) | `screen.view` handles the routed `pos.change_applied` with one emit row, `ui.frame_wanted`. Static plan test: every kind folded by a selector `screen.view` reads (`till.bill`, `till.menu`, `ui.interact`, `ui.table`) has a handler that posts `ui.frame_wanted` (N21) | tests | M |
| 49 | Inbox flooded by unsolicited vsyncs (review-2 m14) | The driver pushes `ui.vsync` only when a want **or an input** came, and only when the previous `ui.show` was delivered; a long drag over a stalled commit leaves at most one vsync queued (N19). `inbox_inputs` = 40 entries a refresh | tests | M |

Not removable, accepted: pixel differences across GPUs while coverage is float (`REPORT.md:70`); compiler bugs
on inputs no test covers.

### 2.3 The shader judge (N1) **[P]**

The rule `c_shader` compiles WGSL with a pinned naga (sha256), emits one SPIR-V module per entry point, runs
`spirv-val --target-env vulkan1.2`, and writes the facts the judge reads. The judge rejects:

| Rule | Rejects |
|---|---|
| W1 | `atomic<…>` and every `atomic*` builtin |
| W2 | `var<workgroup>`, `workgroupBarrier`, `storageBarrier`, `textureBarrier`, `workgroupUniformLoad` |
| W3 | subgroup and quad builtins; any `enable` |
| W4 | any texture or sampler type or builtin (the atlas is a storage buffer, `bd` §4) |
| W5 | `dpdx*`, `dpdy*`, `fwidth*` |
| W6 | `f16`/`f32` in a module tagged logic (bin; test-only layout, emit, check, hit); in SPIR-V, an `OpTypeFloat` (none in 8/8 logic modules today) |
| W7 | `loop`, `while`; a `for` other than `for (var i = <expr>; i < <C>; i++ \| i += 1u)` with C a module-scope integer `const`; the loop variable assigned in the body |
| W8 | the product of nested loop bounds above the entry's declared budget (reported as `work_per_invocation`) |
| W9 | a numeric literal other than 0, 1, −1 outside the generated `const` tables; a colour outside the palette table |
| W10, W11 | a binding, struct, group, access or workgroup size not in the generated interface table; push constants; dynamic offsets |
| W12 | SPIR-V version > 1.5; a capability outside {`Shader`}; an extension outside {`SPV_KHR_storage_buffer_storage_class`}; `OpAtomic*`, `OpControlBarrier`, `OpMemoryBarrier`, `OpGroupNonUniform*`, `OpImage*`, `OpSampledImage`, `OpDPd*`, `OpFwidth*`; a size above budget; a bounds policy other than `ReadZeroSkipWrite` |
| W13 | the shipping pipeline table naming an entry other than `bin_tiles`, `summarise_bins`, `fullscreen_vertex`, `shade_pixel`. `ship = False` modules are linted the same way but are refused as a dependency of a `c_binary` or `web_bundle` (`bd` §4) |
| W14 | a storage-buffer index that is neither a loop variable bounded by that buffer's capacity constant nor the result of the clamp helper |

Each module's sha256 goes into an append-only shader catalog lock (G3's shape). The judge reads the WGSL text and
`spirv-dis` output with no GPU, so it is cacheable on RE. There is one canary per rule.

### 2.4 The other checks **[P]**

| Check | What it does | Owner |
|---|---|---|
| **N2** Vulkan and clock `symbols` rows (review-1 M5) | The loader is **linked** (`-lvulkan`; `bd` §7.1 probe: `U vkEnumerateInstanceVersion`, `NEEDED libvulkan.so.1` **[F]**), so the existing `symbols` judge sees every `vk*` import. Rows per module of `lib/io/vkdev`: <br>• startup: `vkCreate*`, `vkAllocate*`, `vkBind*`, recording, and `vkGetDeviceProcAddr`, which fills one extension struct per phase; <br>• frame: `vkWaitForFences`, `vkResetFences`, `vkAcquireNextImageKHR`, `vkQueueSubmit`, `vkQueuePresentKHR`; <br>• re-seal (rung 1, startup steps 8–11 only): the swapchain create and destroy calls; <br>• timing (BI2 reader 4): `vkCmdWriteTimestamp`, `vkGetQueryPoolResults`, calibrated timestamps, whose values go only to `ui.timing`; <br>• shutdown: `vkDestroy*`, `vkFree*`. <br>A `vk*` anywhere else is a `denied-symbol`. `dlopen`, `dlsym` and `dlvsym` are denied everywhere. Clock rows: `clock_gettime`, `gettimeofday`, `time`, `timespec_get` only in the root's port implementations. Source rules: `ports_clock_t` calls only in `lib/drv/clock` and `lib/drv/display`; `#include <vulkan/…>` only under `lib/io/vkdev` (so `pipetab` lives there, review-2 N-M10). Vulkan structs in the root's static block (`-Wframe-larger-than=512`, `bd` §7.1 **[F]**). Needs `vulkan` in `system_libs` (gate) | gate (rows, rules), Simple (modules) |
| **N3** `c_vk_test` | Runs a test under pinned lavapipe and a Vulkan-ValidationLayers build **from Khronos source** at a pinned tag: core, sync, GPU-AV and thread safety on; best practices off. `VK_ICD_FILENAMES` is pinned to `lvp_icd.json`, and any other adapter is refused. Any message at warning or above, or a live object at `vkDestroyDevice`, fails. One clean sync run covers every frame, because the command buffers never change | gate |
| **N4** `c_vksc_test` | The SC seam build links `libvulkansc.so` (test-only). `pcconvk` turns `pipetab_json`'s output into the cache; the plain build's `json_gen` output is diffed against it nightly. The Emulation ICD runs with `VKSC_EMU_VK_ICD_FILENAMES` pinned and the SC layer on. Any message, reservation fault or `vkGetFaultData` record fails | gate |
| **N5** C vs GPU bytes | Shipping: the GPU bin output equals the C bin (tile counts, overflow flags, entries, summary) for the display lists of the V and S workloads, 201 widths and 1,000 fuzz scenes. Test-only: WGSL layout, emit, hit and check outputs equal the C modules on the same set. Dirty-slot upload ≡ full upload. lavapipe at merge; the real GPU nightly | Simple |
| **N6** cap-fill generator | `ui_caps.h` (`CAP(name, value, overflow_kind)`) generates the WGSL `const`s, the reservation counts and two tests per row, at `value` and `value + 1`. Rows: nodes, prims per node, glyphs, text bytes, tracks, regions, tile list, inputs per refresh (32), inbox entries (40), coalesced moves, viewport sizes, events per full table, re-seals in a row (3), and the (frame, digest) ring of unanswered frames | gate (generator), Simple (table) |
| **N7** frame invariants | `lib/ui/check` in debug builds and `ui check`. The gate's `ui` judge reads `ui-facts/1` from a gate-held driver (`c_ui_facts`) that links `lib/ui/layout`, with screens and thresholds in the gate-owned `ui-policy.toml` (tap 44 px; contrast 4.5:1, 3:1 large; token sets). Bits: the prototype's 8 plus `offscreen`, `uneven`, `focus-order`, `name-missing`, `focus-indicator`, `bad-text`, `overflow`. Baselinable, shrink-only | Simple (library), gate (judge) |
| **N8** sweeps | Widths 320..2048 × heights {600, 800, 1280} × scales {1, 2, 3} × locales {bg, en, longest pseudo-locale} × 1,000 data seeds (Money's real menu names included). At merge: every width at scale 1 + 100 seeds; nightly: everything | Simple |
| **N9** metamorphic | (a) Appending a node never moves an earlier rect. (b) Translating the origin translates every rect. (c) A text change moves no rect. (d) Layout is idempotent. (e) Removing a subtree changes nothing outside it. (f) The decisions of an input sequence do not depend on how its events fall into refreshes while the table does not change. Also run inside the fuzz targets | Simple |
| **N10** replay | Verifying replay of committed sessions: the re-run outputs of `screen.view`, `ui.paint` and `ui.pointer` equal the stored records; each `ui.presented.dlist_digest` equals the folded digest; for every frame the module's digest equals the hostsim driver's. The first difference names the causing input. The gate binds the logs' sha256s, half hidden (`--oracle` shape) | Simple (test), gate (binding) |
| **N11** CBMC | Rule `c_proof`; harnesses for layout, hit, check, emit, text decode and the bin twin. Bounds: N = 8 nodes, depth ≤ 4, tracks ≤ 4 at merge; larger nightly. Proves no UB, termination, rects inside the parent's clip, valid UTF-8 out, and a hit inside its rect | gate (rule, CBMC pin), Simple (harnesses) |
| **N12** wasm equal and imports | `c_wasm_equal(module, vectors)`: native and `c_wasm` (pinned lld) under a pinned node give equal bytes. `c_wasm`'s `imports = [...]` and `import_root`, checked by `--expect-import`: pure modules import nothing; the app module's import section equals `bd` §6.0's 14 `simple_port` functions exactly (`kfs_read_all`, `kfs_read_at`, `kfs_truncate`, `kfs_replace`, `kfs_append_sync`, `kfs_list`, `kfs_remove`, `kfs_free_bytes`, `clock_now_ms`, `wall_now_utc`, `random_fill`, `lock_acquire`, `lock_release`, `lock_held`). Source rule: `import_module`/`import_name` only in files of the web root `lib/drv/web` | gate |
| **N13** fault injection | A test `c_library` defines the frame, re-seal and shutdown calls; object symbols win over the shared loader at link time, so production has no table (`bd` §7.1). For every call × every `VkResult` it may return (from `vk.xml`): the next ladder rung and the recorded `ui.device`; also a non-NULL `pAllocator` and any create after the seal | Simple (kit), gate (ids) |
| **N14** startup self-test | Each boot, before input: a full-capacity display list is binned and rastered, bin buffers compared with C golden hashes, the frame timed against the budget and the fence deadline. The result is a recorded event with the driver id; a mismatch refuses GPU mode | Simple (run time) |
| **N15** focus walk | Tab and Shift-Tab over every screen: each focusable node once, in reading order; focus visibly changes prims; no focus off-screen without a scroll | Simple |
| **N16, N17** | Perf delta and budgets, size budgets (§3.5) | gate |
| **N18** `js_driver_test` | The web drivers under a pinned node with fake WebGPU, OPFS sync handles and clock, from recorded scripts (`bd` §6.6.1). Any uncaught exception, rejection or GPU error fails. Lint: no `eval`, `Function`, `innerHTML`, `import()`; `fetch` only in the network driver; timers only in the scheduler; `performance`, `Date`, rAF and event `timeStamp` only in the port and input files. Size cap | gate (rule), Simple (fakes, scripts) |
| **N19** driver tests | With the hostsim fake display, one test per stop reason the root reports: the baked scene shows and its digest equals the pinned one; the driver holds no text. `LOW_SPACE`/`FULL`: input is held, nothing more is read, and after recovery the held input and the OS queue go in with `frame_oldest = 0` and are refused as stale; nothing is dropped. `POISONED`, `REFUSALS`, `IO`, closed: hold, read nothing. `SYN_DROPPED` → `ui.device {OS_DROPPED}`. Re-seals: `ui.device {RESEAL}` ×3, then `GIVE_UP` and `NO_DEVICE` answers. Pacing: a vsync only on a want or an input and only after the previous show was delivered (#49); at most 32 inputs a refresh; at most one `ui.surface_seen` a refresh | Simple |
| **N20** text tests | `lib/ui/text` vectors (valid, truncated, overlong, surrogate, > U+10FFFF) and fuzz; `ui.edit` always valid; recorded OS-event layouts (#41); Cyrillic scenes in C only (the prototype is ASCII) | Simple |
| **N21** plan-graph tests | Over the evplan cascade of every Till start kind: <br>• table deltas and `ui.table_set` only from `screen.view`'s `ui.vsync` and `rt.started` handlers; `ui.show` and the slot deltas only from `ui.paint`'s `ui.table_set` handler; <br>• paint's `rt.started` handler emits only `ui.fault {START}` (no show, no wake); **exactly one** `ui.show` in the start step, at most one in any other; <br>• `ui.activate` at most once per `ui.input` step; `most` per delta kind as in #44; <br>• `evplan_step_bound` pinned for every start kind (#44), with every handler taken from the plan; <br>• no handler or fold row names `ui.timing` or `ui.device`; <br>• `clock.wake` is emitted only by `ui.paint` and `screen.clock`; no periodic wake (BQ3); <br>• the wanted-frame coverage of #48 | Simple → gate G5 |
| **N22** pointer tests | Stale taps (#42): `same_rects_new_keys_make_a_tap_stale`; a modal just closed; a double tap while the bill grows counts twice; a press highlight; `frame_oldest = 0`. Sequencing (#15): the three UR10 tests and text, Backspace and Enter interleaved in one refresh. While `failed`, every input gets `ui.input_refused {DISPLAY}` | Simple |
| **N23** Chrome replay | The real bundle in headless Chrome (SwiftShader WebGPU, real OPFS) replays one recorded input log with **scripted clocks**: `simple_port`'s `clock_now_ms` and `wall_now_utc` return each step's recorded stamp, refresh points come from the script, not rAF, and `ui.timing` carries the recorded values. Then the OPFS `raw.log` sha256 and every `ui.presented` digest equal native's, two runs give equal pixels, and there is no GPU or JS error. Forced device loss and a missing adapter must reach the CPU path as events | Simple (test), gate (rule later) |
| **N24** ladder tests | host.md's three wait tests; `a_mismatch_never_reshows_in_its_answer_step`; `a_long_drag_with_lagging_answers_never_faults` (frame runs of 10,000); **`a_drag_with_two_frames_in_flight_never_faults_on_digest`** (the answer for N handled after N+1 folded is checked against N's ring entry); an answer for a frame not in the ring changes nothing; the ring at cap and cap + 1; `a_tick_with_the_wait_open_posts_a_wake`; `a_restart_clears_wake_pending_and_the_first_show_posts_one`; `ui.fault {START}` leaves `failed` clear; the BI4 invariant `wait_open ⇒ wake_pending` after every step of every fuzz run | Simple |

### 2.5 Which side owns what **[P]**

Generic checks go to the gate, product-shaped ones to Simple. Every Simple test id is listed in the gate-owned
`expected-tests.json`, so it cannot be dropped.

| Gate (product-independent) | Simple (product-specific) |
|---|---|
| N1 `shaders` + `c_shader`, pinned naga and spirv-tools | WGSL, the generated tables, the shader lock |
| N2: `vulkan` in `system_libs`; the `symbols` rows and two source rules | the `lib/io/vkdev` module split |
| N3, N4 rules, with pinned Mesa, layers and the SC stack | the renderer, the reservation table |
| N6 generator; N7 judge, `ui-facts/1`, `c_ui_facts`, `ui-policy.toml` | `ui_caps.h`; `lib/ui/check`; screens and variants |
| N11 `c_proof` + CBMC; N12 `c_wasm_equal`, `--expect-import`, the `import_module` rule; N18 `js_driver_test` | harnesses, vectors, fakes, scripts |
| N16 `perf-delta`, budgets; N17 sizes | workloads V1–V4, S1–S7; budget values |
| G5 `events` (later) takes N21's rules | N5, N8–N10, N13–N15, N19–N24 as tests |

### 2.6 The interim merge check: `tools/ui-check.sh <base-rev>`, phase-staged **[P]**

**The rule** (beside ruling H1): it runs at every merge into `ui` whose diff touches `lib/ui`, `lib/mod/ui`,
`lib/io/vkdev`, `lib/io/surface`, `lib/drv/display` (one driver, input and display halves), `lib/drv/web`,
`systems/till`, `apps/uidemo`, `web/`, a WGSL file or `tools/ui-*`.

**Merge order (review-3 R3-M3).** `verify_w5.sh` is the wave-5 lead's script and stays unchanged.
1. `tools/wave5-check.sh`, as today.
2. `verify_w5.sh` builds the whole tree in release and san and checks the exact counts. It pushes when it passes
   (`verify_w5.sh:35` **[F]**), so the UI lead's routine runs it on a candidate branch (`ui-candidate`), not on `ui`.
3. `tools/ui-check.sh <base>` reads verify's outputs: the `ids` step reads its result files, the `perf` step takes
   the head binaries from its build. It never rebuilds the tree.
4. The UI lead's merge routine (a script on `ui`, proposed `tools/ui-merge.sh`) greps both pass lines, verify's
   `VERIFIED and pushed:` and ui-check's `k of k` line, and only then fast-forwards `ui` to the candidate.

**What the script guarantees.**
- Any exit but 0 blocks the merge. There is no "advisory" result and no skipped step: a step that cannot run (a
  missing pin, a lavapipe that does not start) exits 2, which is a FAIL.
- **Phase-staged.** The one-line file `tools/ui-check.phase` (UI lead) holds the phase (`A`, `B`, `C`, `D`). The
  script holds one table, phase → step set, and runs exactly that set. Its last line is
  `ui-check: k of k steps passed against <base> (phase X)`. So "k of k" is honest from the first merge: a step whose
  tools or inputs do not exist yet is not in the set, rather than skipped.
- The phase only moves forward, and a set only grows with the phase. A step leaves only by the gate rule below.
- Pins: tools live in `/data/simple-cache/ui-tools/` with `SHA256SUMS`; the `pins` step checks only the tools the
  phase's steps use. Each step runs under `timeout` and `flock -s /data/simple-cache/locks/tree.lock`; its wall
  time and `peak_anon_mb` go to `/data/simple-cache/ui-check/<head>.jsonl`.

| Step | From | What | Passes when | Time (estimate) |
|---|---|---|---|---|
| `pins` | A | sha256 of the phase's tools. A: node 22. B adds naga, spirv-val/dis, VVL, Mesa lavapipe, the SC stack. D adds Chrome for Testing | every sum matches | 1 s |
| `ids` | A | every id in the UI lead's `tools/ui-expected.txt` passed in verify's result files, both modes | all present and passed | 5 s |
| `syms` | A | `llvm-nm -u` of each UI object and source greps (N2, #16). A: `lib/ui` imports no `vk*`, no clock symbol, no `dl*`, includes no Vulkan header. B adds the `lib/io/vkdev` rows and the `ports_clock_t` rule. D adds the `import_module` rule | 0 findings | 10 s |
| `wasm` | A | N12: pure `lib/ui` modules through `c_wasm` (pinned lld) vs native over the V vectors in node, imports `[]`. D adds the app module: import section = the `simple_port` table | equal bytes, exact imports | 30 s; 1 min in D |
| `perf` | A | base vs head (§3.5), head binaries from verify's build: M1 per stage, M10 and M15 instructions, M8 sizes, M7 static memory, over V1–V4. C adds S1–S7 (M1, M6) | every §3.5 rule, or a signed `perf-accept` | 2 min; 4 min from C |
| `shaders` | B | N1: naga with `ReadZeroSkipWrite`, spirv-val, W1–W14, `ui-shaders.lock` grows only | 0 findings | 15 s |
| `vk` | B | N3, N13, N14 as `c_vk_test`s on lavapipe with VVL | exit 0; 0 messages; 0 live objects | 3 min |
| `gpueq` | B | N5 on lavapipe | 0 mismatches | 2 min |
| `sc` | B | N4 SC emulation | 0 messages, 0 faults | 2 min |
| `till` | C | S1–S7 replayed in `hostsim` with `simfs`: M9 bytes, M13 groups and syncs per tap and per minute, base vs head; N10 over the committed sessions | §3.5 rules; replay equal | 1 min |
| `js` | D | N18 in node with fakes | 0 errors; sizes under cap | 30 s |
| `chrome` | D | N23 with scripted clocks | digests and `raw.log` equal native; 0 errors | 1 min |

**Step counts and times:** phase A 5 steps, about 3 minutes; B 9, about 10 minutes; C 10, about 12; D 12, about
14. The cap is 25 minutes, itself a check. Phases E and F add nightly and release work, not steps.

**What each phase needs before its letter is set** (tasks as in `ui.md` §5, the one task table):
- **A** (U1, U2: pure C in `lib/ui`; prototype equality on ASCII scenes only, from vectors exported once from the
  Rust reference and committed with their sha256):
  - branch `ui`, cut from `wave5` (the plan branch is now `ui-plan`, so git accepts the name);
  - the `lib/ui` lines in `tools/evscopes.toml` (`module_may_use`, `driver_may_use`, `limits.checked`), written by the
    UI lead on `ui` and accepted by the wave-5 lead when `ui` merges into `wave5`;
  - `tools/ui-expected.txt`, `tools/ui-perf-budget.toml`, node's pin.
- **B** (U3: `lib/io/vkdev` with `pipetab` and the offscreen harness on lavapipe): the gate's phase-B items
  (`vulkan` in `system_libs`, headers, naga, macros) at Simple's gate pin, since the harness builds outside Buck2
  until then and is not merged; `lib/io/vkdev` and `lib/io/surface` in `limits.checked` (UI lead on `ui`); VVL,
  Mesa and the SC stack pinned. U3's C = GPU check needs U2's C bin, and its real-GPU run needs the owner's go.
- **C** (U4 `lib/mod/ui`, U5 `lib/drv/display`, U6 `systems/till` + `apps/uidemo` with its `[[application]]`): the
  BV1 and BI2 rulings; the committed S1–S7 sessions.
- **D** (U7 web root + `c_wasm` core, U8 JS drivers): the gate's phase-D items (`mbedtls:sha256`, `imports` and
  `--expect-import`, the import rule), the `evinbox` fix, Chrome pinned.

**How the merge routine greps it.** The routine, not the script, keeps the counts, `A=5 B=9 C=10 D=12`, so the
script cannot shrink its own set. With `ph` read from the candidate's `tools/ui-check.phase`:

```sh
tail -n 1 "$verify_log" | grep -q '^VERIFIED and pushed: '
want=${UI_STEPS[$ph]}
tail -n 1 "$ui_log" | grep -qx "ui-check: $want of $want steps passed against $base (phase $ph)"
```

Any other last line, phase or count blocks the merge. Retiring a step edits the script's table and the routine's
counts in one commit that cites the canary evidence.

**How a step moves into the gate.** A step is deleted only when all three hold:
1. Simple is registered at a gate pin that contains the matching gate item;
2. for `vk`, `gpueq` and `sc`, the farm image carries Vulkan (D4);
3. a planted defect fails both the script and a grade of the same commit, and a clean commit passes both.

Takeovers: `shaders` → N1; `ids` → `expected-tests.json`; `syms` → `symbols` rows and source rules; `vk`, `gpueq`,
`sc` → N3, N4, N5's ids; `wasm` → N12; `js` → N18; `chrome` → a gate rule for N23; `perf` and `till` → N16/N17 and
`perf`. `pins` goes last, with the final step. This is H1's pattern: "temporary and go when the gate takes them
over".

### 2.7 Enforcement pipeline

```mermaid
flowchart LR
  subgraph E[Edit: agent loop, under 1 s]
    e0[typed API + token enums: L0] --> e1[clang build -O0]
    e1 --> e2[ui check: lib/ui/check L1 + small L2 sweep]
  end
  subgraph M[Merge, every UI merge, lead]
    w5[tools/wave5-check.sh] --> vf[verify_w5.sh, unchanged: release + san, exact counts, on ui-candidate]
    vf --> uc
    subgraph uc[tools/ui-check.sh: reads verify's outputs; phase from tools/ui-check.phase, k of k, cap 25 min]
      pa[A: pins · ids · syms · wasm · perf on V1-V4] --> pb[B: + shaders N1 · vk N3 N13 N14 · gpueq N5 · sc N4]
      pb --> pc[C: + till: S1-S7 bytes, groups, syncs; replay N10]
      pc --> pd[D: + js N18 · chrome N23 scripted clocks; app import table]
    end
    uc --> mr[UI lead's merge routine: greps both pass lines, k of k for the phase; fast-forwards ui]
    mr -. after registration .-> gg[gate grade: symbols rows, structure, scopes, N1, tests, ui judge N7, fuzz, c_proof N11, N12, perf N16 N17]
  end
  subgraph N[Nightly]
    n1[real GPU under D7: N5, N14, GPU timestamps into ui.timing, worst frame]
    n2[full sweeps N8, fuzz 2M runs, CBMC larger N, sim 2000 seeds]
    n3[soak: VmHWM, object counts, JS heap; wall, wasm, WebGPU, eMMC bands]
  end
  subgraph R[Release]
    r1[tools/ui-release.sh: hard limits from the last nightly of this commit]
  end
  E --> M --> N --> R
  N -. regression issue .-> E
  uc -. a step moves when gate item + D4 + canary agree .-> gg
```
## 3. Performance measurement and tracking

### 3.1 What the probes say about measuring here **[F: `probes-enf/stability.txt`]**

At load 20.7 on the shared 7950X:
- user-mode instructions of one binary vary by 6 in 29.8 M (2×10⁻⁷);
- callgrind is exact;
- wall time ranges from 3.0 to 5.3 ms.

The gate saw the same tail on its Xeons: the drift grows with the window's duration, not with the count
(`gate:docs/perf.md:114`). So the metrics that gate merges are instructions, counts and bytes. Times are tracked.

### 3.2 Storage cost per tap: one set, `sf` §2.6's **[F where marked, else E]**

- **f** = 2.60 ms per fsync: this host's NVMe under shared load. 5.525 s for 2,126 syncs
  (`plan/wave5/perf.md:54`) **[F]**.
- **A committed group is 2 fsyncs** (ruling C1, `plan/wave5/perf.md:140`; `runtime.md:49-50`) **[F]**.
- **Per frame:** 1 group = 2 fsyncs = 5.2 ms here. A refresh's input steps and its vsync step share that group, so
  one discrete input per event adds events, not groups. Latency: last input → commit (5.2 ms) → present at the next
  vblank **[E `sf` §2.6]**.
- **Per tap: 3,208 B, 3 groups = 6 fsyncs = 15.6 ms of syncing**: the down (800 B, 1 group), the up (2,408 B,
  2 groups, one of them the burst's lone report group). Wait ticks add about 0.5 group a tap on average
  **[E `sf` §0, §2.6]**.
- **A drag frame:** 1,064 B, 1 group. **A minute label:** 1,064 B, 3 groups.
- **A demo day** (12 h model, `sf` §2.1): **21–35 MB, about 22,760 groups ≈ 45,520 fsyncs** **[E]**.
- **A 60 Hz drag for the whole 12 h day:** about 2.8 GB and 120 fsyncs/s (1,064 B × 60 × 43,200 s) **[E]**.
- **On eMMC/SD** (the target class): f is unmeasured; every time above scales by f_device / 2.60.
- M13 (counts under `simfs`, phase C) times M14 (f on the device) replaces these estimates. Other files quote
  "groups × 2 × f", never a fixed ms figure.

### 3.3 Metrics **[P]**

| Id | Metric | Definition | Measured by | Det. | Gate |
|---|---|---|---|---|---|
| M1 | `cpu.instr.<stage>` | User-mode instructions of one call, median of 7, per scripted frame. Stages: `lib/ui` layout, emit, hit, check, text, digest, C bin and CPU raster (V1–V4, phase A); from phase C also `screen.view` (build + diff), `ui.paint` (layout + emit + diff), `ui.pointer` (hit + decisions) and the `ui.table`/`ui.dlist` folds. Per session: sum, p50 and max | gate `ctest/perf` harness; callgrind if no PMU | yes | **merge** |
| M2 | `cpu.wall_ns.<stage>` | the same window, median and min of 7 | same | no | nightly band |
| M3 | `gpu.pass_ns.<pass>`, `gpu_raster_max_us` | GPU timestamps around bin and raster × `timestampPeriod` (BI2 reader 4); one query pool per swapchain image in the reservation. Values go only to `ui.timing.gpu_raster_max_us` and, nightly, per pass to the perf record | renderer; nightly real GPU | no | nightly band |
| M4 | frame interval and lateness | `ui.timing`'s `frames`, `interval_max_us` and `late` per record; p50/p99/max per session | `ui.timing` | no | tracked |
| M5 | `latency.input_present_us` | `ui.timing`'s `input_to_present_max_us`: OS event stamp (BI2 reader 3) → present (display monotonic port, reader 1) | `ui.timing` on the real GPU | no | nightly band |
| M6 | `startup.*` | Wall time per startup step (pipelines one by one) and instructions of the CPU path | harness, timestamps | instr yes | instr: **merge** |
| M7 | `mem.*` | `.data`+`.bss` per binary (`ram-budget`); the device memory total (generated constant); VmHWM after warm-up and after the soak; JS heap after a web soak | facts; `_Static_assert`; `/proc`; node | first two yes | first two: **merge**; growth: **release** |
| M8 | `size.*` | Native `.text`+`.rodata`; stripped `.wasm`; shipping SPIR-V (bin + raster only); pipeline cache; JS bundle | build outputs | yes | **merge** |
| M9 | `events.bytes_per_tap`, `events.bytes_per_ui_minute` | Bytes appended by the UI kinds per tap and per minute of scripted use: `ui.input`; the decisions (`ui.press`, `ui.focus`, `ui.caret`, `ui.scroll`, `ui.edit`, `ui.activate`, `ui.stale`, `ui.input_refused`); the table deltas (`ui.nodes`, `ui.strings`, `ui.tracks`, `ui.table_set`); the slot deltas (`ui.prims`, `ui.hits`, `ui.glyphs`, `ui.regions`); `ui.show`, `ui.presented`, `ui.shown`, `ui.fault`, `ui.surface`, `ui.surface_seen`; `ui.timing`, `ui.device`; the paint waits' `clock.*`. Simulated time | replay in `hostsim` (phase C) | yes | **merge** |
| M10 | `worst.gpu.instr`, `worst.gpu.ns` | V3, the full-capacity display list, at 2048×1280 and at the target size: CPU instructions to produce it; GPU bin + raster time | M1; M3 on the real GPU | instr yes | instr: **merge**; ns: **release** ≤ frame budget and ≤ fence deadline / 4 |
| M11 | `lvp.<pass>_ns` | M3 on lavapipe | N3 tests | no | tracked |
| M12 | complexity class | `perf` gate classes per stage: layout, emit, check and digest O(n); pointer O(n) per input; overlap O(siblings²); bin O(tiles × prims), declared | `perf` gate | yes | **merge** (exists) |
| **M13** | `groups_per_tap`, `syncs_per_tap`, `groups_per_ui_minute`, `syncs_per_ui_minute` (review M10a) | Groups committed and fsyncs issued from a tap's down to its `ui.shown`, and per minute of scripted use, lone report groups and paint-wait ticks included | `simfs` counting copy of the fs port (as P701's `perf_bench drive`) in `hostsim` over S1–S3 (phase C) | yes | **merge**: no growth without a signed accept |
| **M14** | `fsync_us.<device>` p50/p99/max (review M10b) | `fsyncbench` (C, about 100 lines [P]): 2,000 × (append 4 KiB, `fdatasync`) and the real group pattern (records + sync, COMMIT + sync), on each storage of the target class: eMMC, SD, USB SSD | target device (D8) | no | tracked; feeds the tap-latency estimate M13 × 2 × M14 |
| **M15** | `cpu_raster.worst.instr`, `cpu_raster.oos.instr`, `cpu_raster.worst_ms.<device>` (review M10c) | The last rung: the CPU rasteriser drawing M10's full-capacity list at the target size, and the baked out-of-service scene (#39) | M1 harness; wall time on the device | instr yes | instr: **merge** (delta + budget); ms: **release** — full capacity ≤ 100 ms (≥ 10 fps, degraded but usable) and out-of-service ≤ 16.7 ms on the target device [P budgets, to confirm in phase B] |
| **M16** | `wasm.wall_ns.<stage>`, `wasm_native_ratio` (review M10d) | `c_wasm` modules (layout, emit, check, C bin on V1–V2; `ui.paint` and `ui.pointer` on S1–S3 from phase D) under the pinned node, median of 7; ratio to native wall in the same quiet run | node runner (N12's) | no | nightly band on the ratio (> 10 % alert) |
| **M17** | `webgpu.frame_ns` p50/p99, `webgpu.pass_ns` (review M10d) | The web build in headless Chrome over S1 with **live** JS clocks (BI2 reader 5, into `ui.timing`), unlike N23's scripted run; WebGPU `timestamp-query` where the browser grants it [U], else frame-to-frame time only. Not compared with native | lang-bench's CDP tooling (`web/shot.py` pattern) | no | tracked nightly |

**`ui.timing`** (`EV_RECORDED_ONLY`, no handler, no fold row; N21 tests that). Its fields (`sf` §4): `first_frame`,
`frames`, `mono_ns`, `interval_max_us`, `late`, `os_stamp_ms`, `input_to_present_max_us`, `gpu_raster_max_us`,
`upload_bytes`; 96 B a record, at most one a second of activity, about 0.58 MB a day **[E `sf` §2.6]**. Readers 1,
3, 4 and 5 write it; reader 2, the fence deadline, writes `ui.device` instead. It rides in the group of the inputs it
precedes, so it costs bytes (M9) and no group of its own. M3, M4 and M5 read it; no module does. Field frame times
reach the lake through the product's own log.

### 3.4 Workloads **[P]** (review-1 m10: only screens the demo till has)

Every workload is committed with its sha256, bound in the gate's perf bundle (`gate:docs/perf.md` "The perf
bundle") and in `tools/ui-perf-budget.toml` until registration.

**Phases A and B: scene vectors** (no events, no till):

| Id | What | Used by |
|---|---|---|
| V1 | The prototype's demo scene and its defect scenes, ASCII, with the Rust reference outputs | M1, N5, N12 |
| V2 | The 201-width sweep of V1 | M1, N5, N8 |
| V3 | Full capacity: 4,096 nodes, 16,384 prims, every tile at 48 + overflow, 64 KiB text, at 2048×1280 and the target size | M10, M15 |
| V4 | Cyrillic and invalid-UTF-8 scenes (C only, the prototype being ASCII) | M1, N20 |

**From phase C: till sessions** (committed raw event files, simulated time, fixed seeds):

| Id | Session | Screen, viewport | Inputs |
|---|---|---|---|
| S1 | Order: browse categories, add 20 items, change quantities | order screen, 1280×800 | about 300 taps |
| S2 | Pay: open the pay panel, key a tendered amount, confirm, back; 20 times | pay panel, 1280×800 | about 200 taps and keys |
| S3 | Full bill: fill the bill to its line cap, scroll it, remove 10 lines | bill panel, 1280×800 and 800×1280 | about 150 taps, 300 scroll steps |
| S4 | A 30 s drag in the bill, longer than the 5 s deadline | bill panel | 1,800 coalesced moves |
| S5 | Cold start to the first presented frame, and a restart with a wait open | — | none |
| S6 | Category switches with a tap queued on the old grid | order screen | 100 switches |
| S7 | Out of service: the root reports `low_space` mid-S1, then recovery; held input refused as stale | order screen → baked scene | S1's first 50 taps |

A settings form or a long list gets a workload when that screen exists.

### 3.5 Merge rules and the exact `perf-delta` mechanism **[P]** (review M10e)

| Metric | Rule |
|---|---|
| M1, M6 instr, M10 instr, M15 instr | `head_median > base_median × 1.02 + 16` fails. Above the signed absolute budget also fails, so a series of +1.9 % steps hits the budget. A signed `perf-accept` (metric, reason) lets one change through |
| M12 | the existing `perf-class-exceeded` |
| M7 static, device | exact budget; growth needs a signed raise |
| M8 sizes | +2 % over base or over budget fails |
| M9 bytes | +5 % over base or over budget fails |
| M13 groups and syncs | any increase over base fails without a signed accept (they are small integers) |
| M2, M4, M11, M16, M17 | tracked: an alert issue when the nightly median is outside the median ± 3 × MAD of the last 14 quiet nightlies, and > 5 % (10 % for GPU, wasm and web) |
| M3, M5, M14 | tracked with the same band |

**In the gate (after registration):**
1. **Inputs.** `clone` already resolves B and H. The planner also assembles `<work>/tree-base` from B with the same
   layout rules and **the same gate checkout**, so the toolchain, flags, worker image and the gate-held perf drivers
   (`policy.toml` sources and the bundle) are identical. Only the product sources differ.
2. **Builds.** The generated `gate-perf/` package (`gate:docs/perf.md` "Judging") is built in release in both trees,
   giving `<name>@base` and `<name>@head`, two action outputs with digests.
3. **One run action, `perf_delta`.** Its declared inputs are exactly: the two binaries, the perf bundle
   (`perf_sha256`) and the gate's runner.
   - On its one worker, for every workload and size, it runs 7 interleaved pairs (A B A B …), each in a fresh
     child, with the existing counter windows.
   - It writes `perf-delta.jsonl`: both medians, the reps and `cpu`.
   - Its cache key is the digests of the two binaries, the bundle and the image: re-grading the same pair is a
     hit, and a new base rebuilds only the base.
4. **The judge `perf-delta`** reads that file, `perf-budget.toml` and the `perf-accept` approvals. Its findings are
   `perf-delta-exceeded`, `perf-over-budget` and `perf-base-unbuildable`. The last is info only: the base does not
   build under this gate, or it lacks the entry point, so only the absolute budget applies.

**Interim, in `ui-check.sh` steps `perf` and `till`:**
- **The base tree.** The base is checked out once per base sha:
  `git worktree add --detach /data/simple-cache/ui-check/base-<sha> <base>`.
  - If `git diff <base> <head> -- gate` is not empty, the base worktree's `gate` is checked out at the head's pin,
    so both use one toolchain.
- **The builds.** The base is built with the same `gate/tools/buck2 build --target-platforms
  toolchains//:linux_release` invocation as `verify_w5.sh` (under the tree lock). Its perf binaries are copied to
  `bin-<sha>/` and kept until the base moves. The head binaries come from verify's build.
- **The run.** A runner `tools/bench/ui/delta` (C, on the gate's `ctest/perf` harness) runs under
  `taskset -c <core>` and does the same 7 interleaved pairs.
- **Budgets and accepts** are in `tools/ui-perf-budget.toml`, signed by the lead's key (as with interim approvals)
  until the gate holds them.

### 3.6 Release: `tools/ui-release.sh <commit>` (review M10f) **[P]**

There is no gate nightly verdict for Simple yet. The lead runs this script before tagging a UI release, and a tag
without its PASS line is not a release. It exits 0 only when all of these hold:
1. **The merge check.** The `ui-check` record of `<commit>` shows `k of k` for the phase in its `tools/ui-check.phase`.
2. **The nightly records.** The perf store has records for `<commit>`, `quiet=true`, under 48 h old. They show:
   - M10 GPU worst ≤ budget and ≤ fence deadline / 4;
   - N5 on the real GPU: 0 mismatches;
   - N14 self-test: pass;
   - the soak: VmHWM, object counts and JS heap growth all 0.
3. **The target device.** M15 on the device is within its budget. If there is no device yet (D8), the script stops
   unless the lead records a named waiver in the release note.
4. **D7.** If the owner has not allowed unattended real-GPU runs, step 2's GPU records must come from a run started
   with the owner's go; the script shows their run ids.

It then appends a `ui.release_checked` record to the perf store and prints `ui-release: PASS <commit>`. It goes
when the gate's nightly verdict covers Simple (#33: "only a nightly verdict releases").

### 3.7 Records and storage **[P]**

**One record per (run, workload, metric):**
- the commits: `commit`, `base_commit`, `gate_sha`;
- the machine: `machine_id` (first 16 hex of the sha256 of `/etc/machine-id`), `cpu_model`, `kernel`, `storage`;
- the GPU: `driver_id`, `driver_info`, `conformance_version`, `mesa`, `browser` (for M17);
- the build and workload: `toolchain_sha`, `ui_check_phase`, `workload`, `workload_sha256`;
- the measurement: `metric`, `value`, `unit`, `reps`, `min`, `median`;
- the run conditions: `load1_before`, `load1_after`, `quiet`, `ts`.

**The stores:**
- **The merge decision** lives in the gate verdict metadata later, and in `/data/simple-cache/ui-check/<head>.jsonl`
  now.
- **History** is a `perf.measured` catalog kind, appended to `/data/simple-perf/events.raw`. Simple's lake writer
  turns it into Parquet per kind and day for DuckDB. An append-only `history.jsonl` mirrors it until the writer
  handles the kind.
- **Budgets:** gate-owned and human-signed `products/simple/perf-budget.toml` later (the `ram-budget.toml` and #35
  shape); `tools/ui-perf-budget.toml` with the lead's signature now.

### 3.8 Keeping the machine's load out of the numbers **[P; facts in §1.5]**

1. **What gates does not depend on load:** instructions, groups, syncs, bytes and sizes.
2. **Pin and repeat:** `taskset`, 7 interleaved pairs, median and min.
3. **A quiet window** for wall-clock, GPU, wasm and web runs (nightly only):
   - take `flock /data/simple-cache/locks/perf-quiet.lock`, then wait ≤ 60 min for `loadavg1 < 4` with no `buck2d`
     or farm job;
   - on timeout, record `quiet=false`, which never enters a band;
   - agents' long jobs take the lock shared.
4. **CPU weight:** `systemd-run --user --scope -p CPUWeight=10000`. cpuset is not delegated (D5).
5. **The GPU** is measured only in the quiet window, with the display idle; the record notes the compositor.
6. **A cgroup meter** (lang-bench `m` style) wraps every run: peak memory, and a starved run shows as `cpu_s` well
   below `wall_s`.
7. **The target device** (M14, M15) is idle by construction: nothing else runs there.

### 3.9 Report **[P]**

`tools/perfreport` (Python stdlib) reads the lake or the JSONL and writes one static HTML page. It has a row per
(workload, metric), a sparkline over commits, the budget line and band, and the last change with its commit. It is
regenerated nightly.

### 3.10 Performance data flow

```mermaid
flowchart LR
  subgraph merge[Merge: ui-check steps perf and till, later the gate]
    bb[base worktree at base sha, head's gate pin] --> bbin[base perf binaries, cached per sha]
    hb[head build in verify_w5] --> hbin[head perf binaries]
    bbin --> act[one run: pinned core or one worker, 7 interleaved pairs, bundle sha pinned]
    hbin --> act
    vv[V1-V4 scene vectors, phase A] --> act
    sim[hostsim + simfs replay of S1-S7, phase C] --> cnt[M9 bytes, M13 groups and syncs per tap]
    act --> dec{instr ≤ base × 1.02 + 16 and ≤ budget? classes, sizes, bytes, groups ok?}
    cnt --> dec
    dec -- no --> fail[merge blocked, or signed perf-accept]
    dec -- yes --> pass[merge]
  end
  subgraph night[Nightly, quiet lock]
    gpu[real GPU under D7: M3 M5 M10, N5, N14, soak]
    web[node wasm M16, headless Chrome WebGPU M17]
    dev[target device D8: fsyncbench M14, CPU raster M15]
  end
  act --> rec[record: commit, machine, cpu, storage, driver, workload sha, metric, reps, load, quiet]
  cnt --> rec
  gpu --> rec
  web --> rec
  dev --> rec
  ft[ui.timing in product logs: BI2 readers 1, 3, 4, 5] --> lake
  rec --> raw[(perf raw event file)] --> lake[(lake: Parquet per kind/day)]
  rec -. until lake handles the kind .-> jsonl[(history.jsonl)]
  lake --> band{outside band?}
  jsonl --> band
  band -- yes --> issue[issue opened]
  lake --> rel{tools/ui-release.sh: hard limits for this commit}
  rel -- fail --> norel[no release tag]
  rel -- pass --> tag[release tag + ui.release_checked]
  lake --> rep[perfreport HTML]
  budget[(budgets + accepts: lead-signed now, gate-owned human-signed later)] --> dec
  budget --> rel
```

## 4. Order **[P]** (phases and tasks as in `ui.md` §5; the `ui-check` sets as in §2.6)

1. **Phase A** (U1, U2), on branch `ui` with its `lib/ui` scope lines:
   - N6, N9, N11 harnesses (when CBMC is pinned) and N20 on the C modules; V1–V4 committed;
   - `ui-check` steps `pins`, `ids`, `syms`, `wasm`, `perf`; `tools/ui-expected.txt`; instruction baselines.
2. **Tool builds and pins** under `/data/simple-cache/ui-tools/` (§5 memory rule): VVL from Khronos source, Mesa
   lavapipe, the SC stack, naga, spirv-tools, a CBMC release binary.
3. **Phase B** (U3: `lib/io/vkdev`, `pipetab`, the offscreen harness): N2 rows, N13, N14, steps `shaders`, `vk`,
   `gpueq`, `sc`; M3, M10, M15; M14 on the target device (D8) **before D1 and D2 are answered**.
4. **Phase C** (U4, U5, U6, after the BV1 and BI2 rulings): N10, N15, N19, N21, N22, N24; S1–S7 and step `till`
   (M9, M13); N8 with Money's menu names.
5. **Phase D** (U7, U8): N12's app import table, N18, N23, steps `js` and `chrome`; M16, M17; D9's composition test.
6. **Phase E** (U9): nightly once D7 is answered: real-GPU rows, the soak, the bands, `ui-release.sh`, the report.
7. **Into the gate** as items land and Simple is registered: N1, N2 rows, N3/N4 (needs D4), N7, N11, N12, N16, N17,
   N18; G5 absorbs N21. Each `ui-check` step is retired by the §2.6 rule.

## 5. Blockers and decisions

| Item | Kind | Needs |
|---|---|---|
| `lib/ui` scope lines in `tools/evscopes.toml`; later `lib/io/vkdev`, `lib/io/surface` in `limits.checked`; the `[[application]]` for `uidemo` (U6) | **UI lead** writes them on `ui`; the **wave-5 lead** accepts them when `ui` merges into `wave5` | Phase A merges on `ui` with the `lib/ui` lines; `lib/io` is limits-exempt today (`tools/evscopes.toml:41`), and risk 4 relies on the limits |
| The integration branch | **UI lead** | `ui`, cut from `wave5`; the plan branch was renamed `ui-plan`, so git accepts `ui` (review-3 R3-M1) |
| The gate's phase-B items: `vulkan` in `system_libs`, sysroot members, headers, naga, macros; Simple's gate pin move (BR1) | gate, wave-5 lead | Before any Vulkan code merges (U3); N2's rows depend on it |
| BV1 with every driver behaviour | **owner + wave-5 lead** | Confirm `sf` §R.2's ten behaviours of `lib/drv/display` (copy, full upload through the D1 reader, digest, fixed GPU program, pacing, baked out-of-service list, capped re-seal, CPU raster, input framing, clock reads). U5 waits for it |
| BI2 with five readers | **wave-5 lead** | `sf` §R.3: display monotonic port, fence/acquire deadline (→ `ui.device`), OS stamps, GPU timestamps, JS clocks behind `simple_port`. #16, M3–M5, M17 and U5 depend on it |
| D22's dead-host reading | **wave-5 lead** | On `POISONED`, `REFUSALS`, `IO` or closed the driver holds and reads nothing, and the OS queue goes with the process; is that not a drop (`sf` §5.3)? #39 and N19 follow the answer |
| D9 browser durability (review-2 N-M6) | **owner** | The browser build stays a test and demo target until links and server acks exist (#47) |
| `imports`/`import_root` on `c_wasm`, `--expect-import` and the import rule; `mbedtls:sha256`; the `evinbox` fix (M6) | gate; wave-5 lead | Before phase D (U7) |
| Plain VVL missing | tool | **Build from Khronos source** at a pinned tag with its pinned dependencies, not the LunarG SDK; `json_gen` from VulkanSC-pcutil (already built in `vksc/`) |
| CBMC missing | tool | A pinned release binary; `~/bin/cbmc-gcc-shim` stays off PATH |
| naga, spirv-tools only under `/data/simple-ui` | tool | Pinned copies in `/data/simple-cache/ui-tools/` now, gate toolchain later |
| Memory and disk for source builds (review-1 m12) | rule | Everything on `/data`, `TMPDIR` on `/data` (`/tmp` is tmpfs and counts against the agents' cap), under `flock /data/simple-cache/locks/tree.lock`, one build at a time. VVL `cmake --build -j 4` (the SC layer built at `VVL_J=4`, `vksc/build_stack.sh:50`; the SC stack took 3–4 min and 701 MB on disk); naga `cargo install -j 4`. Under the meter; above 3 GB `peak_anon_mb`, halve `-j`. The 8 GB per-command cap is never raised |
| Vulkan in the farm image (D4) | **owner** | Until then `vk`, `gpueq` and `sc` stay in `ui-check.sh` |
| The 295-glyph atlas (review-3 §2) | UI lane | Done: re-run gives 295 glyphs, 0 missing, 23,896 B, sha256 92226763… (`build.md` §4); #13 verified |
| Simple's registration (BR2) | gate session, lead | Before any step can leave `ui-check.sh` |
| D7: unattended nightly real-GPU runs | **owner** | Yes: GPU rows in the quiet window, a fault can take the desktop down. No: each run needs a go, and `ui-release.sh` shows the run ids |
| D8: a target-class device | **owner** | A Pi 5 (or the till hardware) with eMMC, SD and USB SSD, reachable by ssh for `fsyncbench`, M15 and the S1 replay; before D1/D2 are final |
| Exclusive CPUs (D5) | owner, root | Optional; instructions gate merges without it |
| perf counter inside RE containers | [U] | Fallback: callgrind (exact, about 50× slower) |

## 6. Discrepancies noticed

- **Bounds policy.** `shaders/run.sh:53` still emits with `Restrict`; W12 rejects it, so `run.sh` must change.
- **Contrast.** The prototype uses the nearest filled ancestor (`shaders/README.md:309`); N7 uses the composited
  background.
- **The gate's perf doc.** Its Zen 4 counter note (`gate:docs/perf.md:72`) is stale for this host.

## 7. Changes in revision 4

| Review-3 item or lead instruction | Where |
|---|---|
| R3-B1: lagging answers and the digest | #5, N6 and N24: answers checked against a (frame, digest) ring of unanswered frames; test `a_drag_with_two_frames_in_flight_never_faults_on_digest` |
| UR12 (N-M1) | #5, #43, N21: `ui.fault {START}` only, no wake from paint's `rt.started` handler; `screen.view`'s `rt.started` handler writes the table; exactly one show in the start step |
| UR14 (N-M3) | #5, N22, N24: every input refused while `failed`; `sf`'s test names |
| UR15 (N-M5) | #39, N19, §5: hold per D22, push later, refuse as stale; the dead-host question; ten driver behaviours |
| UR16 (N-M7) | #16, M3, M5, M17, §3.3, §5: five readers with `sf`'s numbers; the fence deadline writes `ui.device` |
| R3-M1, R3-M2 | §2.6, §5: branch `ui` (plan branch `ui-plan`); the UI lead writes the scope lines on `ui`, the wave-5 lead accepts them at merge-back |
| R3-M3 | §2.6, §2.7: wave5-check → `verify_w5.sh` (unchanged, on a candidate branch) → `ui-check.sh` reading verify's outputs → the UI lead's routine greps both pass lines |
| Figures (m1, N-M9) | §0, §3.2, #44: 3,208 B, 3 groups, 6 fsyncs a tap; 21–35 MB, about 45,520 fsyncs a day; a 12 h drag 2.8 GB; bounds with `C(rt.started)` = 1,475,528 the largest; inbox 40 |
| m2, m3, m14 | §3.3 `ui.timing` fields with `gpu_raster_max_us`; N12 and N23 port names as `bd` §6.0; #49 and N19 "a want or an input" |
| Tasks (m13) | §2.6, §4: harness U3, `uidemo` U6, U7 in phase D; U3's C = GPU check waits for U2 |
| Header, §6 | rev-2 lines and the three stale §6 bullets deleted |

Revision 3 answered review 2 (phase-staged `ui-check.sh`, N2 by `symbols` rows, N19–N24); revision 2 answered
review 1 (`ui-check.sh`, M13–M17, `ui-release.sh`, rows 39–46).
