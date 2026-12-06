# Simple UI: enforcement map and performance tracking

*2026-12-06 · planning analysis, read-only except the probes in `plan/probes-enf/` · for the lead*

**Tags.** **[F]** a fact, with `file:line`, a commit or the command output in `plan/probes-enf/`. **[P]** a proposal.
**[U]** unverified. "Gate" means `Mivr/c-rigor-gate`; its `main` was read at `eb59ec7a` (2026-12-05 23:57) through
`/data/gate-wt/lane1-main` with `git show`. `Mivr/rigor-c` was archived on 2026-12-05 after its C moved into the
gate, so a new judge goes into the gate, not into rigor-c **[F: memory gate-five-lanes]**. There is no checkout at
`~/sw_projects/rigor-c` **[F: ls]**.

## 0. Short answer

- **Most classes can be removed before the first run with checks that already have a home.**
  - The gate already owns the C-side ones: purity, static memory, RAM budget, recursion, limits, sanitizers,
    fuzzing, complexity classes and replay oracles. The UI only needs new *settings* for them.
  - Shaders, Vulkan and UI geometry need nine new gate pieces, all product-independent: N1, N3, N4, N6, N7,
    N11, N12, N16, N17 (§2.3). N2 is new settings in `symbols`.
  - Seven more are Simple's tests (N5, N8–N10, N13–N15), because they know its screens, node table and events.
- **Performance gates on instruction counts and on deterministic sizes.**
  - On this machine `perf stat -e instructions:u` varies by at most 6 in 29.8 M and callgrind not at
    all, while wall time has σ ≈ 15 % at load 20 **[F: stability.txt]**.
  - So instructions decide merges. They are measured as base against head in one action on one machine,
    which removes cross-machine drift.
  - Wall time, GPU timestamps and lavapipe times are only tracked, nightly, with noise bands. One exception is
    a hard absolute limit on the worst-case frame on the real GPU.
- **What blocks it:**
  - Missing tools: the plain Khronos validation layer and CBMC are not installed; naga and spirv-tools exist only
    in `/data/simple-ui`.
  - CPUs cannot be isolated: cpuset is not delegated to the user's systemd.
  - Vulkan in the RE worker image is the owner's decision.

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
| clang 22 wasm32, `/usr/lib/llvm-22/bin/wasm-ld`, node 22.23 | Native and wasm32 builds of the probe layout give the same hash `4249a815` |
| naga 31 | Only `/data/simple-ui/cache/tools/bin/naga` |
| spirv-val, spirv-dis, pcconvk, vkscpcinfo | Only in `/data/simple-ui/vksc/install/bin`. `spirv-val --target-env vulkan1.2` passes `bin_tiles.spv` |
| `VK_LAYER_KHRONOS_validation` (plain Vulkan) | **Missing.** Only the SC layer `vksc/install/.../VkSCLayer_khronos_validation.json` exists |
| lavapipe (Mesa 26.2.4, LLVM 22.1.2) | `timestampComputeAndGraphics`, period 1 ns, 64 valid bits, `VK_EXT_calibrated_timestamps`, `robustBufferAccess2`, `pipelineStatisticsQuery` |
| CBMC, Kani | **Missing** (only `~/bin/cbmc-gcc-shim`) |
| `emcc`, `wasmtime`, `wasm-opt`, `bloaty`, `stress-ng`, `cset`, `numactl` | Missing (none needed) |
| GPU | One AMD card (`0x1002`, `card1`); not touched by these probes |

## 2. Enforcement map

### 2.1 Where and when

Where:
- **E (edit):** the agent's own loop. `ui check` runs locally in under a second (L0–L2 at small breadth,
  grouped text findings).
- **M (merge):**
  - **M-gate:** a gate grade on the RE farm, the product's merge verdict.
  - **M-ci:** a Simple CI job on this host that needs Vulkan: lavapipe and SC emulation. It stays outside RE
    until the worker image has Mesa (§5).
- **N (nightly):** the real GPU, long fuzz, CBMC over larger bounds, soak, wall clock.

Catalog ids are the gate's `docs/problem-classes/catalog.csv`, which already has UI-01..19, A11Y-01..17,
PERF-01..17 and TXT-01..15 **[F]**.

### 2.2 The map (class → mechanism → where → when)

| # | Class (catalog id) | Removed or detected by | Where | When | State |
|---|---|---|---|---|---|
| 1 | OOM at run time, our allocations (vksc #1) | Static memory table; the `symbols` allowlist gives `vkAllocateMemory` and `vkCreate*` to the startup module only (N2); SC emulation counts objects against the reservation (N4) | gate `symbols`; M-ci | M | N2, N4 new |
| 2 | Driver allocation failure mid-frame (#2, UI-05) | Nothing is created per frame (N2). A fault-injection dispatch table returns every `VK_ERROR_OUT_OF_*` from submit, acquire and present, and each must become its event (N13) | gate `tests-*` | M | new |
| 3 | Shader compile or stall at run time (#3, UI-06) | Offline SPIR-V embedded, hash-checked; pipelines created only in the startup module (N2); the startup self-test (N14) | gate; M-ci | M | new |
| 4 | Driver shader-compiler bug (#4, UI-14) | Small feature surface (N1); self-test against C goldens at every boot (N14); GPU logic buffers vs the C twin on the real GPU (N5) | N1 gate; N5 nightly | M, N, boot | new |
| 5 | Device lost or hang (#5) | Fence timeout below the kernel watchdog; injected `DEVICE_LOST` walks the ladder to the CPU rasteriser as events (N13); worst-case frame timed (§3) | gate tests; nightly GPU | M, N | new |
| 6 | Unbounded shader loop (#6, UI-02) | WGSL rule W7 (constant bounds), W8 (work budget per invocation) | gate N1 | M (E via `ui check`) | holds today, unchecked |
| 7 | Out-of-bounds access (#7, MEM-01/02) | naga bounds policy pinned (W12); `robustBufferAccess`; GPU-AV (N3); C side: ASan/UBSan `tests-san`, fuzz, CBMC (N11) | gate; M-ci | M | partly exists |
| 8 | Resource leaks (#8, MEM-16) | `symbols` denies `vkDestroy*` and `vkFree*` outside the shutdown path; the validation layer reports live objects at `vkDestroyDevice` (N3); the SC ICD counts objects | gate; M-ci | M | new |
| 9 | Swapchain or present errors (#9) | Fixed mode; fault injection (N13) | gate tests | M | new |
| 10 | Float differences across GPUs (#10, UI-14) | W6: no float in logic modules (holds today); integer fixed-point coverage, then exact pixels against the CPU rasteriser (L5) | gate N1; tests | M | W6 new; pixels after renderer step 4 |
| 11 | Nondeterministic ordering (#11) | W1–W3 (no atomics, barriers or subgroups); run every scene twice, bytes equal | gate N1; tests | M | holds today, unchecked |
| 12 | Synchronisation hazards (#12) | Command buffers recorded once; sync validation on that fixed stream; any message fails (N3) | M-ci | M | new |
| 13 | Font and glyph failures (#13, UI-15, TXT-12) | Font baked as a `const` table; a generated test draws every glyph id and the missing-glyph path | gate tests | M | new |
| 14 | Layout cycles, runaway trees (#14) | `parent < index` by construction in the view builder; CBMC proves termination and the invariants for bounded trees (N11); fuzz | gate `fuzz`, N11 | M (N for larger bounds) | new |
| 15 | Input races (#15, UI-08) | Input is a logged batch event; the replay test (N10); the hit fold carries `hit_state` across batches | gate tests/oracle | M | prototype only |
| 16 | Clock nondeterminism (#16, TIM) | View, layout, hit and check modules may not import clock calls (G2 purity rows; ruling BI2: only the clock driver reads time) | gate `symbols`/G2 | M | G2 not built |
| 17 | Missing feature or wrong driver (#17) | The feature checklist is generated from the same table as the reservation; a startup failure is an event; lavapipe and SC emulation run the checklist | M-ci | M | new |
| 18 | Driver update changes behaviour (#18, HW-24) | Self-test goldens at boot; driver id and version stored on every perf and self-test record; nightly diff | boot; nightly | N | new |
| 19 | Token violations (L0) | Typed C API: token enums, palette and spacing indices only; gate `magic-literal` (O2b, #269) on view code; W9 for WGSL; the check bit `token` | compile; gate `structure`, N1, N7 | E, M | O2b pending |
| 20 | Overflow at any capacity | Each capacity has a designed behaviour; generated cap-fill tests (N6); `check` reports it | gate tests | M | new |
| 21 | Containment, viewport, overlap, uneven, empty (L1, UI-11) | The frame-invariant library in debug builds (E); the gate `ui` judge with gate-owned thresholds (N7) | E; gate N7 | E, M | prototype bits |
| 22 | Contrast (A11Y-03) | Integer contrast table; the check uses the **composited** background (fix to `README:309`); swept over themes | N7 | E, M | partly |
| 23 | Tap size (A11Y-04) | Gate-owned minimum (44×44 px at scale 1) checked per focusable node and per width | N7 | E, M | exists in prototype |
| 24 | Text overflow, translated text (UI-16, TXT-14) | `text-overflow` check over locale × data sweeps (N8): longest translation, longest real value, worst-case glyph widths | N7 + N8 | M | new |
| 25 | Focus order, focus indicator (A11Y-07/08) | Focus order = reading order (row-major by rect, ties by index) unless a gate-reviewed override; every focusable node has a visible focus state (state bit changes ≥ 1 prim); a scripted Tab walk reaches every focusable node exactly once (N15) | N7 + tests | M | not built |
| 26 | No accessibility tree, name missing (A11Y-01/02) | The node table exports role, name and state; the check requires a name on every interactive node | N7 | M | new |
| 27 | Nondeterministic frame | Same state → same node table, display list and logic bytes, run twice and on a fresh process; display-list hash in `frame.presented` | tests, N10 | M | prototype |
| 28 | Replay mismatch | Log → frames → display-list hashes equal to the stored ones (N10) | gate `oracle` style | M | new |
| 29 | Shader/C divergence | Byte equality of every logic buffer, GPU against the C modules, over the fixed scenes, sweeps and 1,000 fuzz scenes (N5) | M-ci (lavapipe), N (real GPU) | M, N | prototype (Rust) |
| 30 | Validation-layer messages | Core + sync + GPU-AV + object lifetimes; any message fails (N3) | M-ci | M | layer missing |
| 31 | SC rule breaks | SC build variant through the SC layer + `pcconvk` + Emulation ICD on lavapipe; any fault or message fails (N4) | M-ci | M | hello_sc only |
| 32 | wasm vs native divergence | The same vectors through `c_wasm` (node) and native: outputs byte-equal (N12) | gate (new) | M | probe passes |
| 33 | Perf regression (PERF-12, UI-04, UI-12) | §3: instruction delta in one action; signed budgets; complexity classes (`perf` gate) | gate `perf` + N16 | M; N tracked | partly exists |
| 34 | Memory growth (MEM-16) | Static memory (`mutable-data`, `ram-over-budget`); device memory total is a generated constant with a `_Static_assert` against the budget; nightly soak: VmHWM after warm-up == at end, and the SC object counts unchanged | gate `symbols`; nightly | M, N | RAM budget exists |
| 35 | Slow start (UI-19, PERF-11) | Startup instructions gated; device + pipelines wall time tracked (§3) | N16; nightly | M, N | new |
| 36 | Input-to-display latency (UI-07, UI-17) | Measured on the real GPU (§3 M5); tracked against a budget | nightly | N | new |
| 37 | Flashing and motion (A11Y-10) | Animation is a function of the logged time; a check over a replayed session counts luminance flips per second per region (≤ 3) | tests | M | later |
| 38 | Aesthetic regressions (L7, L8) | Vision judge with a checklist, on a sample; the owner's review | outside the gate | sampled | later |

Not removable, accepted:
- Pixel differences across GPUs while coverage is float. They go away when integer coverage lands
  (`REPORT.md:70`).
- Compiler bugs on inputs no test covers (vksc #4 N).

### 2.3 The new checks, concretely **[P]**

**N1. `shaders` judge and `c_shader` rule (gate).**
- The rule compiles WGSL with a pinned naga (fetched by sha256 like the LLVM). It emits one SPIR-V module per
  entry point.
- It runs `spirv-val --target-env vulkan1.2` and writes the facts the judge reads.

The judge's rules:

| Rule | Rejects |
|---|---|
| W1 | `atomic<…>` and every `atomic*` builtin |
| W2 | `var<workgroup>`, `workgroupBarrier`, `storageBarrier`, `textureBarrier`, `workgroupUniformLoad` |
| W3 | subgroup and quad builtins; any `enable` directive |
| W4 | any texture or sampler type or builtin. The font and the icons are `const` arrays, as today; no exception for the font |
| W5 | `dpdx*`, `dpdy*`, `fwidth*` |
| W6 | `f16`/`f32` in a module tagged logic (layout, emit, bin, check, hit). In SPIR-V: `OpTypeFloat` present (true of 8/8 logic modules today) |
| W7 | a `loop` or `while`; a `for` that is not `for (var i = <expr>; i < <C>; i++ \| i += 1u)` with C a module-scope integer `const`; the loop variable assigned in the body |
| W8 | per entry point, the product of nested loop bounds (by the constants) above its declared budget. Reported as `work_per_invocation`, which feeds the worst-case frame |
| W9 | a numeric literal other than 0, 1 or −1 outside the generated `const` tables (capacities, tokens, palette, contrast); a colour constructor outside the palette table (the #269 rule, applied to WGSL) |
| W10 | a binding, struct, group or access that is not in the generated interface table; push constants; dynamic offsets; any group but 0 |
| W11 | a workgroup size not taken from the table |
| W12, SPIR-V | version > 1.5; a capability outside {`Shader`}; an extension outside {`SPV_KHR_storage_buffer_storage_class`}; the opcodes `OpAtomic*`, `OpControlBarrier`, `OpMemoryBarrier`, `OpGroupNonUniform*`, `OpImage*`, `OpSampledImage`, `OpDPd*`, `OpFwidth*`; a module above its size budget; a bounds policy other than the pinned one |

Each module's sha256 is appended to a shader catalog lock, the same shape as G3's lock. A changed module is a
new entry. The judge works on the WGSL text plus `spirv-dis` output: no GPU, so it is cacheable on RE. Canaries:
one bad shader per rule.

The other checks, each in one row:

| Check | What it does | Owner |
|---|---|---|
| **N2** Vulkan import rows in `symbols` | Settings in the existing judge, per-module allowlists in `policy.toml`. Startup module: `vkCreate*`, `vkAllocate*`, `vkBind*`, `vkBeginCommandBuffer`, `vkCmd*`. Frame module: only `vkWaitForFences`, `vkResetFences`, `vkAcquireNextImageKHR`, `vkQueueSubmit`, `vkQueuePresentKHR`, `vkGetQueryPoolResults` (memory is mapped once; timestamp writes are in the command buffers recorded once). `vkDestroy*`, `vkFree*`: shutdown module only. No other module imports `vk*`. This replaces the "no create after seal" lint (`vulkan-sc.md:212`) with a link-level fact | gate (mechanism exists), Simple (rows) |
| **N3** `c_vk_test` rule | Runs a `c_test` under a pinned Mesa lavapipe and a pinned Vulkan-ValidationLayers build: core, synchronization, GPU-AV and thread safety on, best practices off. `VK_ICD_FILENAMES` is pinned to `lvp_icd.json`, and any other adapter is refused (as `shaders/run.sh` does). Any message at warning or above, or a live object at `vkDestroyDevice`, fails. Command buffers are recorded once, so one clean sync run covers every frame (`vulkan-sc.md:190`) | gate |
| **N4** `c_vksc_test` rule | The same test, built with the SC seam. `pcconvk` builds the cache from the JSON that `VK_LAYER_KHRONOS_json_gen` captured from the plain build. The Emulation ICD runs on lavapipe with `VKSC_EMU_VK_ICD_FILENAMES` pinned (the ICD clears `VK_ICD_FILENAMES`), with the SC layer on. Any message, reservation fault or `vkGetFaultData` record fails | gate |
| **N5** C vs GPU bytes | An N3 test. It runs the GPU logic passes on the fixed scenes, 201 widths and 1,000 seeded fuzz scenes, and `memcmp`s every output buffer with the C modules. The first difference names the buffer, the index and the node. lavapipe at merge, the real GPU nightly (after lavapipe passes). Pixels compare exactly once coverage is integer, against the CPU rasteriser | Simple |
| **N6** cap-fill generator | One C table `ui_caps.h` (`CAP(name, value, overflow_kind)`) generates the WGSL `const`s, the reservation counts, and per row two tests: a scene at exactly `value` (valid, no flag) and at `value + 1` (the designed overflow; the counter equals the excess). Rows today: `MAX_NODES`, `PRIMS_PER_NODE`, `MAX_DEPTH`, `MAX_GRID_TRACKS`, `MAX_TRACK_LISTS`, `MAX_TEXT_BYTES`, `TILE_LIST_CAP`, `MAX_INPUT_EVENTS`, the viewport. This is the generic half of G6 | gate (generator), Simple (table) |
| **N7** frame invariants | Simple's `lib/ui/check` runs as debug assertions each frame and in `ui check`: the 8 prototype bits + `offscreen`, `uneven`, `focus-order`, `name-missing`, `focus-indicator`. The gate's `ui` judge is the independent second copy. It reads `ui-facts/1`, canonical JSON per screen × variant: node id, parent, role, name, state, rect, clip, text extent, foreground and **composited** background RGB, text px, focusable, focus index. The facts are made by a gate-held driver (rule `c_ui_facts`, the `c_perf` pattern) that links the product's view and layout, with the screens, variants and thresholds from the gate-owned `products/simple/ui-policy.toml`: tap 44 px; contrast 4.5:1, or 3:1 for large text and UI parts; token sets. Findings are baselinable, shrink-only | Simple (library), gate (judge, rule, thresholds) |
| **N8** sweeps | Widths 320..2048 at every integer × heights {600, 800, 1280} × text scale {1, 2, 3} × locales {bg, en, longest pseudo-locale} × 1,000 data seeds from the catalog's field ranges (longest names, maximum counts, empty lists). Every variant satisfies N7. Cost: 45–75 µs a case in C (lang-bench), so 2–3.5 s per screen without the data axis. Merge: all widths at scale 1 + 100 seeds; nightly: everything | Simple |
| **N9** metamorphic | On the C layout, also inside the fuzz target as extra oracles: (a) appending a node never moves an earlier rect; (b) translating the origin translates every rect exactly; (c) changing only a text changes no rect; (d) layout is idempotent; (e) removing a subtree changes nothing outside it; (f) splitting an input batch with `hit_state` carried gives the same UI events (tested in the prototype already) | Simple |
| **N10** replay | A recorded session's raw event file is folded. Each `frame.presented` is rebuilt (node table, display list) and its stored hash compared. The first unequal frame names its causing input. The gate binds the logs' sha256s, half hidden from the implementer, as with `--oracle` | Simple (test), gate (binding) |
| **N11** CBMC | Rule `c_proof`. One harness per pure module (layout, hit, check): nondeterministic tables up to N nodes (N = 8, depth ≤ 4, tracks ≤ 4 at merge; larger nightly), viewport in [0, 2048]. It proves no UB, termination (`--unwinding-assertions` on the constant bounds), every valid rect inside its parent's clip, no `NODE_BAD_ORDER` when `parent < index`, and the hit result inside the hovered rect. "Every width" comes free, as in VizAssert | gate (rule, pinned CBMC), Simple (harnesses) |
| **N12** wasm equal | Rule `c_wasm_equal(module, vectors)`: the same vectors (N6, N8, fuzz corpus) through the native binary and the `c_wasm` module under a pinned node must give equal bytes. The probe already passes. This makes `c_wasm` graded evidence instead of an artifact (`docs/toolchain.md:308`) | gate |
| **N13** fault-injection table | The renderer calls Vulkan through one function table, which the test kit replaces with a script. For every call of the frame loop × every `VkResult` the spec lists for it (generated from `vk.xml`), the mapped event and the next ladder step (swapchain, device, CPU rasteriser) are required. The table also records a non-NULL `pAllocator` and any call after the seal | Simple (kit), gate (ids) |
| **N14** startup self-test | Each boot, before input: a full-capacity scene, logic buffers against golden hashes made by the C modules at build time, timed against the budget and the fence timeout. The result is an event with the driver id and version; a mismatch refuses GPU mode | Simple (run time) |
| **N15** focus walk | A scripted Tab/Shift-Tab session per screen: every focusable node reached exactly once, in reading order (row-major by rect, ties by index, unless a gate-reviewed override); the focused node's prims differ; no focus outside the viewport without a scroll event | Simple (test), N7 (judge) |
| **N16, N17** | Perf delta and budgets, and size budgets: §3.5 | gate |

### 2.4 Which side owns what **[P]**

The owner leans to the gate. The rule used here is generic in the gate, product-shaped in Simple, and every
Simple test named in gate-owned `expected-tests.json`.

| Gate (product-independent) | Simple (product-specific) |
|---|---|
| N1 `shaders` judge + `c_shader` rule + pinned naga and spirv-tools | WGSL library, generated `const` tables, shader catalog lock content |
| N2 the mechanism (`symbols` rows, already there) | the rows in `policy.toml` (gate-owned file, product's values) |
| N3 `c_vk_test`, N4 `c_vksc_test`, pinned Mesa + layers + SC stack | the renderer driver, its tests, the reservation table |
| N6 cap-fill generator | `ui_caps.h` values and overflow kinds |
| N7 `ui` judge, `ui-facts/1` schema, `c_ui_facts` rule, thresholds in `ui-policy.toml` | `lib/ui/check` (debug and `ui check`), screens, variant lists |
| N11 `c_proof` rule + pinned CBMC | harnesses per module |
| N12 `c_wasm_equal` rule + pinned node | vectors |
| N16 `perf` extensions: `perf-delta`, signed budgets; N17 size budgets | workloads (sessions), budgets' values |
| expected-tests binding, baselines, approvals (exist) | N5, N8, N9, N10, N13, N14, N15 as tests |

Simple's `wave5-check.sh` gains nothing for the UI. Every UI check lands directly in the gate or in Simple's
tests, so nothing temporary is added.

### 2.5 Enforcement pipeline

```mermaid
flowchart LR
  subgraph E[Edit: agent loop, under 1 s]
    e1[clang build -O0] --> e2[ui check: lib/ui/check L1 + small L2 sweep]
    e2 --> e3[grouped findings, cropped PNG on request]
    e0[typed API + token enums: compile-time L0] --> e1
  end
  subgraph M[Merge]
    subgraph MG[gate grade on RE]
      g1[contract, suppressions, buckfiles] --> g2[symbols: purity, Vulkan import rows N2, RAM budget]
      g2 --> g3[layering, decoupling, scopes, structure, magic-literal]
      g3 --> g4[shaders N1: WGSL W1-W11, SPIR-V W12, catalog lock]
      g4 --> g5[tests-release/san/msan: cap-fill N6, sweeps N8, metamorphic N9, replay N10, fault table N13, focus N15]
      g5 --> g6[ui judge N7 on ui-facts]
      g6 --> g7[fuzz with N9 oracles, c_proof N11 small bounds, wasm equal N12]
      g7 --> g8[perf: classes + perf-delta + budgets N16, sizes N17]
      g8 --> g9[mutants, witness]
    end
    subgraph MC[Simple CI on this host: Vulkan]
      c1[c_vk_test N3 on lavapipe: core+sync+GPU-AV, any message fails] --> c2[C vs GPU bytes N5 on lavapipe]
      c2 --> c3[c_vksc_test N4: pcconvk + Emulation ICD + SC layer]
    end
  end
  subgraph N[Nightly]
    n1[real GPU: N5 bytes, self-test N14, GPU timestamps, worst-case frame]
    n2[full sweeps N8, fuzz 2M runs, CBMC larger N, sim 2000 seeds]
    n3[soak: VmHWM flat, object counts flat, wall-clock perf in quiet window]
  end
  E --> M --> N
  N -. regression issue .-> E
```

## 3. Performance measurement and tracking

### 3.1 What the probes say about measuring here **[F: `stability.txt`]**

At load 20.7 on the shared 7950X:
- user-mode instructions of the same binary vary by 6 in 29.8 M (2×10⁻⁷);
- callgrind is exact;
- wall time varies from 3.0 ms to 5.3 ms.

The gate measured the same tail on its Xeon workers: the drift grows with the window's duration, not with the count
(`docs/perf.md:114`). So instruction counts are the primary metric; wall time is secondary and noisy by nature here.

### 3.2 Metrics **[P]**

| Id | Metric | Definition | Measured by | Deterministic | Gates merge |
|---|---|---|---|---|---|
| M1 | `cpu.instr.<stage>` for view, layout, hit, check, dlist | User-mode retired instructions (`instructions:u`, exclude kernel/hv) of one call of the stage, median of 7, per scripted frame; reported per session as sum, p50, max | the gate's `ctest/perf` harness (perf_event_open), callgrind when the PMU is unavailable | yes, within `16 + c/32768` | **yes**, delta and budget |
| M2 | `cpu.wall_ns.<stage>` | Wall time of the same window, median and min of 7 | same harness | no | no; nightly band |
| M3 | `gpu.pass_ns.<pass>` | `vkCmdWriteTimestamp` at each pass boundary × `timestampPeriod`, per frame | one timestamp query pool (2 × passes + 2 per swapchain image), added to the reservation table, which has 0 queries today (`vulkan-sc.md:230`); SC field `queryPoolRequestCount` exists | no | no; nightly band; absolute limit for M10 |
| M4 | `frame.cpu_ns`, `frame.gpu_ns`, p50/p99/max | CPU: batch dequeued → submit returned. GPU: first to last timestamp. Over a scripted session | M2, M3 per frame in a static ring, summarised per session | no | no |
| M5 | `latency.input_present_ns` | Input event's host stamp (monotonic clock port) → present completed (`VK_KHR_present_wait` if present [U], else the present fence) | real GPU only | no | no; nightly band |
| M6 | `startup.<step>_ns`, `startup.instr` | Wall time per startup step 1–11 (`vulkan-sc.md:236-247`, pipelines one by one) and CPU instructions of the startup path | harness + timestamps | instr yes, wall no | instr yes |
| M7 | `mem.static_bytes`, `mem.device_bytes`, `mem.rss_hwm` | `.data`+`.bss` per binary (gate `ram-budget`); the device memory table total (generated constant); VmHWM after warm-up and after the soak | `symbols` facts; `_Static_assert`; `/proc/self/status` | first two yes | first two yes; `rss_hwm` growth must be 0 nightly |
| M8 | `size.<artifact>` | Native `.text`+`.rodata` (llvm-size), stripped `.wasm` bytes, SPIR-V bytes per module (325,536 total now), pipeline cache bytes | build outputs | yes, per toolchain pin | yes (N17) |
| M9 | `events.bytes_per_ui_minute` | Bytes the UI's kinds append to the raw event file (input batches, UI events, `frame.presented`) per minute of scripted use, under simulated time | replay of the workload in `hostsim` | yes | yes |
| M10 | `worst.frame.instr`, `worst.frame.gpu_ns` | The full-capacity scene: 4,096 nodes, 16,384 prims, every tile at 48 + overflow, 256 inputs, 64 KB of text, at 2048×1280 | M1 harness; M3 on the real GPU | instr yes | instr yes; GPU: nightly **hard** limit ≤ frame budget (16.6 ms at 60 Hz) and ≤ fence timeout / 4 |
| M11 | `lvp.<pass>_ns` | M3 on lavapipe | N3 tests | no | no; CI proxy, tracked only |
| M12 | complexity class per stage | `perf` gate classes: layout O(n), hit O(inputs × n) declared, check O(n) plus overlap O(siblings²) declared, bin O(tiles × prims) declared | `perf` gate | yes | yes (exists) |

`frame.presented` already carries the display-list hash. **[P]** It also carries `cpu_ns` and `gpu_ns`.
- They are driver outputs, records of what happened, like an input's time stamp. They never feed state.
- Real-world frame times then reach the lake for free.
- Cost: frames are drawn on demand, not continuously. At 2 frames a second of interaction and at most 64 bytes a
  record, that is about 7.7 KB per minute of use. M9 counts it.

### 3.3 Workloads **[P]**

All workloads are committed raw event files: deterministic inputs, simulated time, fixed seeds. Each is replayed
by the same driver for M1, M9 and N10.

| Id | Session | Screen(s), viewport | Inputs |
|---|---|---|---|
| S1 | POS order: browse categories, add 20 items, edit quantities, pay | order screen, 1280×800 | about 300 taps, 40 keys |
| S2 | Form: fill a 12-field form with the longest locale strings, tab through, submit | settings form, 800×1280 portrait | about 200 keys, 30 Tabs |
| S3 | Long list: scroll 1,000 rows, select 50 | list screen, 1280×800 | about 500 scroll steps |
| S4 | Full capacity (M10), static | stress scene, 2048×1280 | 256 inputs, one batch |
| S5 | Width sweep 320..2048 step 8 of S1's final state | order screen | none |
| S6 | Cold start to the first presented frame | — | none |

The logs and their sha256s live in the gate's perf bundle (`--perf DIR`, `docs/perf.md` "The perf bundle"). So the
product cannot edit the workload that judges it.

### 3.4 Records and storage **[P]**

**One record per (run, workload, metric):** `commit`, `base_commit`, `gate_sha`; `machine_id` (first 16 hex of
the sha256 of `/etc/machine-id`), `cpu_model`, `kernel`; `driver_id`, `driver_info`, `conformance_version` (from
`VkPhysicalDeviceDriverProperties`), `mesa`; `toolchain_sha`, `workload`, `workload_sha256`; `metric`, `value`,
`unit`, `reps` (all 7), `min`, `median`; `load1_before`, `load1_after`, `quiet`, `ts`.

**Two stores, each for one job:**
1. **Gate verdict metadata** (exists for `perf`) carries the merge decision. Base and head are measured together
   (§3.5), so no history is needed and the result is reproducible from the action cache.
2. **A perf raw event file → the lake.** The nightly and CI runners append a small catalog kind `perf.measured`
   (the record as fixed part + tail) to `/data/simple-perf/events.raw`. Simple's lake writer turns it into Parquet
   per kind and day, and DuckDB queries it: Simple's own path, no new format. Until the lake writer handles the
   kind, an append-only `history.jsonl` beside it is the mirror. It is data, not committed source.

**Budgets** are gate-owned and signed: `products/simple/perf-budget.toml`, the same shape and signing as
`ram-budget.toml` and the shrink-only baselines (#35). Raising one needs the human key.

### 3.5 Rules: what fails a merge **[P]**

| Metric | Rule | Gate |
|---|---|---|
| M1, M6 instr, M10 instr | **perf-delta**: base and head binaries built and run **in the same action** (same worker, same CPU model), interleaved A B A B…, 7 each. Fails if `head_median > base_median × 1.02 + 16`. A signed approval (`perf-accept`, with a reason) lets one change through. Also fails if above the absolute signed budget, so a series of +1.9 % steps hits the budget | merge |
| M12 | Existing `perf-class-exceeded` | merge |
| M7 static, device | Exact budget; any growth needs a signed budget raise | merge |
| M8 sizes | +2 % over base or above the budget fails; a smaller size is reported as a shrink opportunity | merge |
| M9 | +5 % over base or above the budget fails (bytes are exact, so the margin is for design latitude, not noise) | merge |
| M2, M4, M11 (wall, lavapipe) | Tracked. An alert opens an issue when the nightly median is outside its band: the median ± 3 × MAD of the last 14 quiet nightlies, and > 5 % | nightly, no fail |
| M3, M5 (real GPU) | Tracked with a band as above, alert at > 10 % | nightly, no fail |
| M10 GPU, M7 `rss_hwm` growth | **Hard**: worst-case frame ≤ budget and ≤ fence timeout / 4; HWM growth = 0 bytes over the soak | nightly red status, blocks release (as `#33`: "only a nightly verdict releases") |

**Why base and head in one action:**
- Raw counts are comparable only within one CPU model (`docs/perf.md` "The rule").
- A stored history from yesterday's worker is not.
- Measuring both in one action makes the delta valid on any worker, needs no stored baseline, and stays cacheable
  per (base, head) pair. The gate's own bound (`16 + c/32768`) is 3,000 times smaller than the 2 % margin.

### 3.6 Keeping the machine's load out of the numbers **[P; facts in §1.5]**

1. **The metrics that gate do not depend on load:** instructions, bytes, sizes (§3.1).
2. **Pin and repeat:** `taskset -c <core>`, 7 reps, A/B interleaved, median and min kept (P701 already pins).
3. **A quiet window for wall-clock and GPU runs (nightly only):**
   - `flock /data/simple-cache/locks/perf-quiet.lock`, then wait up to 60 min for `loadavg1 < 4` with no `buck2d`
     or farm job running. A timed-out wait records `quiet=false`, and such records never enter a band.
   - Agents' long jobs take the lock shared (`flock -s`), so the two wait for each other.
4. **CPU weight:** `systemd-run --user --scope -p CPUWeight=10000`. The cpu controller is delegated, cpuset is not;
   exclusive cores need the owner (§5).
5. **The GPU** is shared with the compositor: GPU numbers come only from the quiet window, with the display idle,
   and the record says whether a compositor was running.
6. **The cgroup meter** (lang-bench `m` style: `wall_s`, `cpu_s`, `peak_anon_mb`) wraps each perf command. It gives
   peak memory for free and shows a starved run (`cpu_s` well below `wall_s` on a single thread).

### 3.7 Report **[P]**

`tools/perfreport` (Simple, Python stdlib) reads the lake (DuckDB) or the JSONL mirror. It writes one static HTML
page:
- one row per (workload, metric), with a sparkline over commits;
- the budget line and the band;
- the last value and the last change, with the commit.

Merge-time numbers are in the gate verdict and need no page. The page is regenerated nightly; publishing it as a
private artifact is optional.

### 3.8 Performance data flow

```mermaid
flowchart LR
  subgraph run[Runs]
    pr[merge: gate perf action, base+head interleaved, same worker] --> v[verdict metadata: counts, ratio, limit]
    ci[merge: Simple CI lavapipe N3 tests] --> rec
    ni[nightly: real GPU, quiet lock, taskset, 7 reps] --> rec
    rec[record: commit, machine, cpu, driver, workload sha, metric, reps, load, quiet]
  end
  v --> dec{perf-delta ≤ 2 %? under signed budget? class ok? sizes, bytes ok?}
  dec -- no --> fail[merge FAIL, or signed perf-accept]
  dec -- yes --> pass[merge PASS]
  v --> rec
  rec --> raw[(perf raw event file)]
  raw --> lake[(lake: Parquet per kind/day)]
  rec -. until lake catalog .-> jsonl[(history.jsonl)]
  lake --> band{nightly: outside band or hard limit?}
  jsonl --> band
  band -- hard limit --> red[nightly red: blocks release]
  band -- band --> issue[issue opened, tracked]
  lake --> rep[perfreport: static HTML, sparklines, budgets]
  budget[(perf-budget.toml, gate-owned, human-signed)] --> dec
  budget --> band
```

## 4. Order **[P]**

1. **Before the C renderer exists** (needs nothing new):
   - Simple's UI modules go into the scope file;
   - `symbols` rows for purity (G2-style settings);
   - the gate's `perf` classes on the C layout, hit and check once ported;
   - N6 cap-fill tests and N9 metamorphic tests on the C modules;
   - the test ids go into `expected-tests.json`.
2. **Gate tooling pins:** naga, spirv-tools, CBMC and a Vulkan-ValidationLayers build go into the gate's toolchain
   fetch-by-sha256. Then the N1 `shaders` judge, with a canary per rule.
3. **The renderer milestones** (REPORT next steps 1–2) bring N2 rows, N13 and N3. Then N5 on lavapipe, then N4.
4. **N7:** `ui-facts/1`, the `ui` judge, `ui-policy.toml`, then N8, N15.
5. **N16:** `perf-delta`, budgets, the perf bundle with S1–S6; the perf catalog + JSONL; `perfreport`.
6. **Nightly real GPU:** N5, N14, M3, M5, M10, the soak, wall-clock bands.
7. **N10 replay, N11 CBMC, N12 wasm equal**, as the event wiring and the wasm/WebGPU host land.

## 5. Blockers and decisions

| Item | Kind | Needs |
|---|---|---|
| Plain `VK_LAYER_KHRONOS_validation` missing | tool | Build Vulkan-ValidationLayers from source (Apache-2.0), like `vksc/build_stack.sh` |
| CBMC missing | tool | Fetch a pinned release into the gate toolchain; `~/bin/cbmc-gcc-shim` must not be on PATH for real builds (memory: toolchain quirks) |
| naga and spirv-tools only under `/data/simple-ui` | tool | Pin them in the gate (sha256), not on the host |
| Vulkan (Mesa lavapipe + layers + SC stack) on RE workers | **owner** | A worker image change on the farm. Until then N3/N4/N5 run as Simple CI on this host, and their results are not part of a gate verdict |
| Exclusive CPUs for wall-clock runs | **owner, root** | `Delegate=cpuset` for `user@1000.service`, or `isolcpus` on a reserved pair. Without it: §3.6 items 1–4 |
| Real-GPU nightly | owner approved for UI work (memory, 2026-12-06) | Keep dispatches short; shaders pass N3 on lavapipe first; a fault can take the desktop down, so nightly runs only in the quiet window |
| Gate-side work order | gate lead | N1, N3, N4, N6, N7, N11, N12, N16, N17 are new gate items. They queue behind C4/C1/E-items in `gate-plan-2026-12.md`; `perf-delta` touches the `perf` judge (after D3b) |
| perf counter inside RE containers | [U] | The gate doc says the counter is not readable on the Zen 4 workstation; on the host it is now (paranoid 2). The fallback is callgrind (exact, about 50× slower) |
| Which bounds policy | decision | `shaders/run.sh:53` uses `Restrict`; `vulkan-sc.md:185,275` says `ReadZeroSkipWrite`. W12 pins one |
| `frame.presented` carrying timings | decision | Adds about 8 bytes a frame to the log; it makes field frame times queryable in the lake |

## 6. Discrepancies noticed

- **Bounds policy:** naga's bounds policy differs between the build script and the research (above).
- **Fragment shader wording:** the prototype says the fragment shader does "bilinear glyph sampling"
  (`README.md:154`), but from a `const` array, not a sampler. So W4 (no textures at all) already holds.
- **Contrast:** the prototype's contrast uses the nearest filled ancestor (`README.md:309`), which can pass text
  drawn over a sibling's fill. N7 uses the composited background.
- **The gate's perf doc:** its Zen 4 counter note (`docs/perf.md:72`, measured 2026-11-10) is stale for this host.
- **The brief:** it calls T521b "the bench kit"; T521b is `lib/rt/evtest` (the module test kit). The performance
  bench is P701's `tools/bench/perf` and `tools/bench/phase3`.
