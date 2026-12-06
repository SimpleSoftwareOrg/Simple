# Simple UI: enforcement map and performance tracking

*2026-12-06 · revision 2 · planning analysis, read-only except the probes in `/data/simple-ui/plan/probes-enf/` ·
for the lead*

**Revision 2** answers review 1 (`plan/ui/review-1.md`): M9, M10, M8, M11's text classes, the enforcement parts of
B2, B3, B5, M1, M2, M5 and M12, and minors m1–m3, m7, m8, m10–m12. It also follows the lead's design changes:
- a pure module `ui.paint` emits stored display-list deltas `ui.prims`; the display driver runs no layout or emit;
- frames are paced by the driver input `ui.vsync`;
- `ui.pointer`'s handler hit-tests and emits decision records;
- timings go to the recorded-only kind `ui.timing`;
- one bounds policy, `ReadZeroSkipWrite`; validation layers are built from Khronos source;
- shipping WGSL is bin + raster only, and layout, emit, hit and check WGSL are test-only.

What changed is listed in §7.

**Tags.** **[F]** a fact, with `file:line`, a commit or the command output in the probes directory. **[P]** a
proposal. **[U]** unverified. Paths are as follows:
- `shaders/…`, `research/…`, `vksc/…` are under `/data/simple-ui`;
- `plan/…`, `tools/…`, `lib/…` are Simple's tree at wave5 `838159d6`;
- `gate:` is `Mivr/c-rigor-gate` main at `eb59ec7a`, read through `/data/gate-wt/lane1-main` with `git show`.

Mivr/rigor-c was archived on 2026-12-05 after its C moved into the gate, so new judges go into the gate.

## 0. Short answer

- **Most classes can be removed before the first run.**
  - The gate already owns the C-side checks: purity, static memory, RAM budget, recursion, limits, sanitizers,
    fuzzing, complexity classes and replay oracles. The UI needs only new *settings* for them.
  - The gate needs ten new product-independent pieces: N1, N3, N4, N6, N7, N11, N12, N16, N17 and N18.
  - Simple needs its own tests: N5, N8–N10, N13–N15 and N19–N22.
- **No Vulkan check is advisory** (review M9).
  - Until Simple is registered and the farm image carries Vulkan, the lead runs `tools/ui-check.sh <base>` at every
    UI merge, as `tools/wave5-check.sh` is run today: 10 steps, about 13 minutes, a 25-minute cap (§2.6).
  - Each step moves into the gate by a stated rule.
- **Performance gates on deterministic numbers.**
  - Instruction counts: on this host they vary by at most 6 in 29.8 M, against σ ≈ 15 % for wall time.
  - Syncs and groups per tap, and event bytes, both counted under `simfs`.
  - Sizes and static memory.
  - Base and head run in **one action** on one machine (§3.5).
  - Wall time, GPU, wasm/WebGPU and target-storage fsync times are tracked nightly with noise bands.
  - Hard limits (worst GPU frame, worst CPU-raster frame, memory growth) are enforced by a release checklist script,
    `tools/ui-release.sh`, until the gate's nightly verdict exists for Simple (§3.6).
- **What blocks it:**
  - tools: the plain validation layer and CBMC are missing;
  - owner decisions: Vulkan in the farm image, cpuset delegation, unattended nightly runs on the real GPU (D7), and
    a target-class device for eMMC/SD measurements (D8).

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
**[F]**.

### 2.2 The map (class → mechanism → where → when)

| # | Class (catalog id) | Removed or detected by | Where | When |
|---|---|---|---|---|
| 1 | OOM at run time, our allocations (vksc #1) | Static memory table; creates only through the startup-phase table (N2); SC emulation counts objects against the reservation (N4) | M-gate; M-ui | M |
| 2 | Driver allocation failure mid-frame (#2, UI-05) | Nothing is created per frame (N2); the fault-injection table returns every `VK_ERROR_OUT_OF_*` from submit, acquire and present, and each must become its event (N13) | tests | M |
| 3 | Shader compile or stall at run time (#3, UI-06) | Offline SPIR-V embedded and hash-checked; pipelines created only in the startup phase (N2); startup self-test (N14) | M-gate; M-ui | M |
| 4 | Driver shader-compiler bug (#4, UI-14) | Small feature surface (N1); only bin and raster ship (W13); self-test at every boot (N14); GPU bin vs C bin on the real GPU (N5) | M; N; boot | M, N |
| 5 | Device lost or hang (#5) | Fence timeout below the kernel watchdog. An injected `DEVICE_LOST` walks the ladder as events (N13). Retries leave through `clock.wake` with a capped count, never by re-emitting the outlet in the answer step (review M2). `ui.health` carries the BI4 predicate and its three wait tests. Worst-case frame timed (M10) | tests; N | M, N |
| 6 | Unbounded shader loop (#6, UI-02) | W7 (constant bounds), W8 (work budget per invocation) | N1 | M (E) |
| 7 | Out-of-bounds access (#7, MEM-01/02) | Source clamps first (W14). Then naga `ReadZeroSkipWrite` pinned (W12), `robustBufferAccess`, GPU-AV (N3). C side: ASan/UBSan, fuzz, CBMC (N11). Browsers' Tint clamps instead, so out-of-bounds behaviour differs on the web; W14 makes that unreachable | N1; M-ui | M |
| 8 | Resource leaks (#8, MEM-16) | Destroy and free only in the shutdown-phase table (N2); live objects at `vkDestroyDevice` fail (N3); the SC ICD counts objects | M-ui | M |
| 9 | Swapchain or present errors, resize after the seal (#9; review M4) | A fixed-size window (min = max size hints) with letterboxing, **or** a named re-seal rung that re-runs startup steps 8–11 with its own N2 table and test. The lead picks one; N2 and N13 cover either | tests; N2 | M |
| 10 | Float differences across GPUs (#10, UI-14) | No float in logic WGSL (W6). Pixels: until coverage is integer, the pinned CPU rasteriser is the only pixel check (review m11); then C = GPU pixels | N1; tests | M |
| 11 | Nondeterministic ordering (#11) | W1–W3; every scene runs twice with equal bytes | N1; tests | M |
| 12 | Synchronisation hazards (#12) | Command buffers recorded once; sync validation on that fixed stream; any message fails (N3) | M-ui | M |
| 13 | Font and glyph failures (#13, UI-15, TXT-12) | Font baked as `const` data covering **Latin + Cyrillic** (review M11); a generated test draws every glyph and the missing-glyph path; N8 sweeps `bg` with real menu names | tests | M |
| 14 | Layout cycles, runaway trees (#14) | `parent < index` by construction; CBMC for bounded trees (N11); fuzz | M-gate; N11 | M, N |
| 15 | Input races (#15, UI-08) | Input is a logged batch. `ui.pointer`'s **handler** hit-tests and emits decision records (`ui.pressed`, `ui.focused`, `ui.caret`, `ui.scrolled`, `ui.text`); its fold folds only those (AE1). Replay (N10) | tests | M |
| 16 | Clock read outside the list (TIM; review B5) | `symbols` rows: the clock port is importable only by the clock driver and by the readers on the BI2 list, once the lead rules on that list (display monotonic for `ui.vsync`, OS input stamps, GPU timestamps as a device clock). Pure UI modules import no clock; animation uses `ui.vsync`'s stamped time. All readers use the replaceable port, so `hostsim` gives deterministic `ui.timing` | M-gate (G2 rows); M-ui (meanwhile, an `nm` check in step 3) | M |
| 17 | Missing feature or wrong driver (#17) | The feature checklist is generated from the reservation table; a miss is a startup event; lavapipe and SC emulation run the checklist | M-ui | M |
| 18 | Driver update changes behaviour (#18, HW-24) | Self-test goldens at boot; the driver id and version are on every self-test and perf record; nightly diff | boot; N | N |
| 19 | Token violations (L0) | Typed C API with token enums; gate `magic-literal` (O2b, #269); W9 for WGSL; check bit `token` | compile; M-gate; N1; N7 | E, M |
| 20 | Overflow at any capacity | Designed behaviour per cap; generated cap-fill tests (N6) | tests | M |
| 21 | Containment, viewport, overlap, uneven, empty (L1, UI-11) | `lib/ui/check` in debug builds (E); the gate's `ui` judge with gate-owned thresholds (N7) | E; N7 | E, M |
| 22 | Contrast (A11Y-03) | Integer contrast table against the **composited** background; swept over themes | N7 | E, M |
| 23 | Tap size (A11Y-04) | Gate-owned minimum, 44×44 px at scale 1 | N7 | E, M |
| 24 | Text overflow, translated text (UI-16, TXT-14) | `text-overflow` over the locale × data sweeps (N8) | N7, N8 | M |
| 25 | Focus order, focus indicator (A11Y-07/08) | Reading order unless a gate-reviewed override; a visible focus state; the Tab walk (N15) | N7; tests | M |
| 26 | No accessibility tree, missing name (A11Y-01/02) | The table exports role, name and state; a name is required on every interactive node | N7 | M |
| 27 | Nondeterministic frame | Same state gives the same `ui.prims` bytes, run twice and in a fresh process | tests | M |
| 28 | Replay mismatch | Verifying replay re-runs `ui.paint` and `ui.pointer` and compares their outputs with the stored `ui.prims` and decision records. `ui.presented` carries `dlist_digest`, compared against the folded display list (N10) | tests (gate `oracle` shape) | M |
| 29 | Shader/C divergence | Shipping path: GPU bin vs C bin, tile lists byte-equal. The test-only WGSL layout/emit/hit/check stay as a bulk differential against the C (N5) | M-ui (lavapipe); N (real GPU) | M, N |
| 30 | Validation-layer messages | Core + sync + GPU-AV + thread safety + live objects; any message fails (N3) | M-ui | M |
| 31 | SC rule breaks | SC variant: SC layer + `pcconvk` + Emulation ICD on lavapipe; any fault or message fails (N4) | M-ui | M |
| 32 | wasm vs native divergence | The same vectors through `c_wasm` (node) and native give equal bytes (N12). The browser runs the same C `ui.paint` in wasm and only bin + raster on WebGPU; `mapAsync` read-back exists only in tests (review m9) | M-ui → M-gate | M |
| 33 | Perf regression (PERF-12, UI-04, UI-12) | §3: instruction delta in one action, signed budgets, complexity classes | M-ui → M-gate | M; N tracked |
| 34 | Memory growth (MEM-16) | `mutable-data`, `ram-over-budget`; the device memory total is a generated constant checked by `_Static_assert`; soak: VmHWM flat, object counts flat; JS heap flat on the web | M-gate; N; R | M, N, R |
| 35 | Slow start (UI-19, PERF-11) | Startup instructions gated; device and pipeline wall time tracked | M; N | M, N |
| 36 | Input-to-display latency (UI-07, UI-17) | Groups per tap gated (M13); fsync time on the target storage (M14) and present latency (M5) tracked | M; N | M, N |
| 37 | Flashing and motion (A11Y-10) | Over a replayed session, luminance flips per second per region ≤ 3 | tests | M (later) |
| 38 | Aesthetic regressions (L7, L8) | Vision judge with a checklist, on a sample; owner review | outside the gate | sampled |
| 39 | **Screen freezes when the host stops** (review M8) | The display driver owns a constant **out-of-service scene**, drawn by the CPU raster. It is drawn when the loop reports a stopped host (`LOW_SPACE`, `FULL`, the refusal limit, `POISONED`, closed) for N turns. While it shows, taps are dropped and counted, not queued. One test per cause (N19) | tests | M |
| 40 | **Invalid UTF-8** (TXT-02) | The `ui.table` fold validates every string. A bad sequence becomes U+FFFD and sets check bit `bad-text`; a fuzz target feeds raw bytes to the fold (N20) | tests; M-gate `fuzz` | M |
| 41 | **Keyboard layouts** (TXT-01, INP) | The input driver maps XKB keysym → UTF-8 and stores the result, so replay never re-maps. A table test covers us, bg phonetic, bg BDS, dead keys and compose; unmapped keysyms are counted (N20) | tests | M |
| 42 | **Stale taps** (UI-08) | The input batch carries the number of the last presented frame. The pointer's handler hit-tests against the regions as of that frame; if the target's region epoch moved since, it emits `ui.stale` and no activate. Tests change the table between present and tap (N22) | tests | M |
| 43 | **Two frames in one step** (review B2) | By construction: only `ui.paint` emits `ui.prims`, it handles only `ui.vsync`, and the vsync input is `most = 1` per step. The `ui.table` fold assigns frame numbers. A test over the evplan cascade graph pins "`ui.prims` reachable only from `ui.vsync`, once" (N21); later the gate `events` judge (G5) | tests → M-gate | M |
| 44 | **Step bound overflow** (review B3) | The input driver closes a batch after each up and each activating key, so `ui.activate` is `most = 1`. `evplan_step_bound` figures for every Till start kind are pinned by a test, under `EV_MAX_STEP_BYTES` and the system's `step_bytes` (N21); later G5 `step-budget-exceeded` | tests → M-gate | M |
| 45 | **Hit and paint disagree** (review M1) | `ui.table` holds the viewport, scale and tracks, and any change moves `cover_frame`. The digest is over a canonical form. A test checks the pointer's rects equal `ui.paint`'s rects for every frame of S1–S5 (N22) | tests | M |
| 46 | **JS driver failures** (review M12) | WebGPU, OPFS, input and scheduler drivers run under node against fakes, from a recorded script; any uncaught exception, rejected promise or `onuncapturederror` fails; JS size capped (N18) | M-ui → M-gate | M |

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
| W4 | any texture or sampler type or builtin (font and icons are `const` arrays) |
| W5 | `dpdx*`, `dpdy*`, `fwidth*` |
| W6 | `f16`/`f32` in a module tagged logic (bin; test-only layout, emit, check, hit); in SPIR-V, an `OpTypeFloat` (none in 8/8 logic modules today) |
| W7 | `loop`, `while`; a `for` other than `for (var i = <expr>; i < <C>; i++ \| i += 1u)` with C a module-scope integer `const`; the loop variable assigned in the body |
| W8 | the product of nested loop bounds above the entry's declared budget (reported as `work_per_invocation`) |
| W9 | a numeric literal other than 0, 1, −1 outside the generated `const` tables; a colour outside the palette table |
| W10, W11 | a binding, struct, group, access or workgroup size not in the generated interface table; push constants; dynamic offsets |
| W12 | SPIR-V version > 1.5; a capability outside {`Shader`}; an extension outside {`SPV_KHR_storage_buffer_storage_class`}; `OpAtomic*`, `OpControlBarrier`, `OpMemoryBarrier`, `OpGroupNonUniform*`, `OpImage*`, `OpSampledImage`, `OpDPd*`, `OpFwidth*`; a size above budget; a bounds policy other than `ReadZeroSkipWrite` |
| W13 | the shipping pipeline table naming an entry other than `bin_tiles`, `summarise_bins`, `fullscreen_vertex`, `shade_pixel`. Test-only modules are built and linted the same way but cannot enter the shipping table |
| W14 | a storage-buffer index that is neither a loop variable bounded by that buffer's capacity constant nor the result of the clamp helper. This makes the bounds policy, and Tint's clamping on the web, unreachable |

Each module's sha256 goes into an append-only shader catalog lock (G3's shape). The judge reads the WGSL text and
`spirv-dis` output with no GPU, so it is cacheable on RE. There is one canary per rule.

### 2.4 The other checks **[P]**

| Check | What it does | Owner |
|---|---|---|
| **N2** phase-typed Vulkan tables (review M5) | The renderer reaches Vulkan through `dlopen`, so no `vk*` symbol is imported and `symbols` cannot see the calls. The calls are split into **one function-table type per phase**: <br>• startup: create, allocate, bind, record; <br>• frame: only `vkWaitForFences`, `vkResetFences`, `vkAcquireNextImageKHR`, `vkQueueSubmit`, `vkQueuePresentKHR`, `vkGetQueryPoolResults`; <br>• re-seal (only if #9 picks it); <br>• shutdown: destroy, free. <br>The frame module receives only the frame table, so it cannot name a create function. Two gate rows back this: <br>• `symbols` allows `dlopen`/`dlsym` only in the loader module; <br>• a source rule: a table type's members are used only by the modules its policy row names. <br>Also: `dl` (or a gate-pinned loader stub) goes on the G list (`gate:docs/product-checks.md:199-201`). Property structs go in static or caller storage (`-Wframe-larger-than=512`). A non-NULL `pAllocator` is recorded by N13 | gate (rows, source rule), Simple (tables) |
| **N3** `c_vk_test` | Runs a test under pinned lavapipe and a Vulkan-ValidationLayers build **from Khronos source** at a pinned tag: core, sync, GPU-AV and thread safety on; best practices off. `VK_ICD_FILENAMES` is pinned to `lvp_icd.json`, and any other adapter is refused. Any message at warning or above, or a live object at `vkDestroyDevice`, fails. One clean sync run covers every frame, because the command buffers never change | gate |
| **N4** `c_vksc_test` | The SC seam build. `pcconvk` turns the JSON from `VK_LAYER_KHRONOS_json_gen` (VulkanSC-pcutil, already built in `vksc/`) into the cache. The Emulation ICD runs with `VKSC_EMU_VK_ICD_FILENAMES` pinned and the SC layer on. Any message, reservation fault or `vkGetFaultData` record fails | gate |
| **N5** C vs GPU bytes | Shipping: the GPU bin output equals the C bin (tile counts, overflow flags, entries, summary) for the display lists of S1–S5, 201 widths and 1,000 fuzz scenes. Test-only: WGSL layout, emit, hit and check outputs equal the C modules on the same set. The first difference names the buffer, the index and the node. lavapipe at merge; the real GPU nightly | Simple |
| **N6** cap-fill generator | `ui_caps.h` (`CAP(name, value, overflow_kind)`) generates the WGSL `const`s, the reservation counts, and two tests per row: at `value` and at `value + 1`. The `+ 1` test checks the designed overflow, with its counter equal to the excess. Rows: nodes, prims per node, depth, tracks, track lists, text bytes, tile list, input records per batch, viewport, `ui.prims` per frame | gate (generator), Simple (table) |
| **N7** frame invariants | Simple's `lib/ui/check` runs in debug builds and in `ui check`. Independently, the gate's `ui` judge reads `ui-facts/1` from a gate-held driver (`c_ui_facts`, the `c_perf` pattern) that links `ui.paint`'s layout, with screens, variants and thresholds in the gate-owned `ui-policy.toml` (tap 44 px; contrast 4.5:1, or 3:1 for large text; token sets). Bits: the 8 prototype bits plus `offscreen`, `uneven`, `focus-order`, `name-missing`, `focus-indicator` and `bad-text`. Findings are baselinable, shrink-only | Simple (library), gate (judge) |
| **N8** sweeps | Widths 320..2048 × heights {600, 800, 1280} × scales {1, 2, 3} × locales {bg, en, longest pseudo-locale} × 1,000 data seeds from catalog ranges (Money's real menu names included). At merge: every width at scale 1 + 100 seeds; nightly: everything | Simple |
| **N9** metamorphic | (a) Appending a node never moves an earlier rect. (b) Translating the origin translates every rect. (c) A text change moves no rect. (d) Layout is idempotent. (e) Removing a subtree changes nothing outside it. (f) Splitting an input batch with `hit_state` carried gives the same decisions. All also run inside the fuzz target as oracles | Simple |
| **N10** replay | Verifying replay of the committed sessions: `ui.paint`'s and `ui.pointer`'s re-run outputs must equal the stored `ui.prims` and decision records, and each `ui.presented.dlist_digest` must equal the folded display list's digest. The first difference names the causing input. The gate binds the logs' sha256s, half of them hidden (`--oracle` shape) | Simple (test), gate (binding) |
| **N11** CBMC | Rule `c_proof`; one harness each for layout, hit, check, paint and the bin twin. Bounds: N = 8 nodes, depth ≤ 4, tracks ≤ 4 at merge; larger nightly. It proves no UB, termination, rects inside the parent's clip, no `NODE_BAD_ORDER` when `parent < index`, and a hit inside the hovered rect | gate (rule, CBMC pin), Simple (harnesses) |
| **N12** wasm equal | `c_wasm_equal(module, vectors)`: the native binary and `c_wasm` under a pinned node give equal bytes. The probe passed only with the host's `wasm-ld-22`; identity with the gate's pinned lld must be re-shown through Buck2 (review m8) | gate |
| **N13** fault-injection table | Each phase table can be replaced by a scripted one. For every frame-loop call × every `VkResult` the spec lists for it (from `vk.xml`): the mapped event and the next ladder rung. It also records a non-NULL `pAllocator` and any call after the seal | Simple (kit), gate (ids) |
| **N14** startup self-test | Each boot, before input: a full-capacity display list is binned and rastered. Bin buffers are compared with C golden hashes, and the frame is timed against the budget and the fence timeout. The result is an event with the driver id; a mismatch refuses GPU mode | Simple (run time) |
| **N15** focus walk | Tab and Shift-Tab over every screen: each focusable node is reached exactly once, in reading order; focus visibly changes prims; no focus lands off-screen without a scroll | Simple |
| **N16, N17** | Perf delta and budgets, size budgets (§3.5) | gate |
| **N18** `js_driver_test` | Runs the web drivers under a pinned node, with fake WebGPU, OPFS and scheduler, from a recorded script. Any uncaught exception, rejected promise, `onuncapturederror` or error-scope result fails. Size cap per driver; banned-API lint | gate (rule), Simple (fakes, scripts) |
| **N19** out-of-service tests | For each stop cause (`LOW_SPACE`, `FULL`, refusal limit, `POISONED`, closed), the simulated loop reports it for N turns. The CPU raster must show the constant scene, with taps dropped and counted. The scene's frame is within M15's out-of-service budget | Simple |
| **N20** text input tests | UTF-8 fold validation (valid, truncated, overlong, surrogate, > U+10FFFF), plus a fuzz target over the strings part; XKB table tests (#41) | Simple |
| **N21** cascade tests | Over the evplan graph of every Till start kind: `ui.prims` is reachable only from `ui.vsync`, once; every emitter of `ui.activate` and of the paint trigger has `most = 1`; `evplan_step_bound` ≤ `step_bytes` ≤ `EV_MAX_STEP_BYTES`, with the figures pinned | Simple → gate G5 |
| **N22** hit/paint tests | Pointer rects = `ui.paint` rects for every frame of S1–S5; stale-tap sessions (#42) | Simple |

### 2.5 Which side owns what **[P]**

Generic checks go to the gate, product-shaped ones to Simple. Every Simple test id is listed in the gate-owned
`expected-tests.json`, so it cannot be dropped.

| Gate (product-independent) | Simple (product-specific) |
|---|---|
| N1 `shaders` + `c_shader`, pinned naga and spirv-tools | WGSL, the generated tables, the shader lock |
| N2 rows and the table-member source rule; `dl` or a loader stub | the phase tables, the policy rows' values |
| N3, N4 rules, with pinned Mesa, layers and the SC stack | the renderer, the reservation table |
| N6 generator; N7 judge, `ui-facts/1`, `c_ui_facts`, `ui-policy.toml` | `ui_caps.h`; `lib/ui/check`; screens and variants |
| N11 `c_proof` + CBMC; N12 `c_wasm_equal` + node; N18 `js_driver_test` | harnesses, vectors, fakes, scripts |
| N16 `perf-delta`, budgets; N17 sizes | workloads S1–S6; budget values |
| G5 `events` (later) takes N21's rules | N5, N8–N10, N13–N15, N19–N22 as tests |

### 2.6 The interim merge check: `tools/ui-check.sh <base-rev>` (review M9) **[P]**

**The rule** (to add beside ruling H1): the lead runs it at **every merge that touches `lib/ui`, `lib/io/vkdev`,
`lib/drv/display`, `lib/drv/input`, `systems/till`, `apps/uidemo`, `web/` or a shader**.
- It runs after `tools/wave5-check.sh` and before `verify_w5.sh`.
- `verify_w5.sh` greps its last line, as it greps wave5-check's: `ui-check: 10 of 10 steps passed against <base>`.
- Any other exit blocks the merge. There is no "advisory" result, and no step may be skipped. A step that cannot
  run (a missing tool, or a lavapipe that does not start) exits 2, and that is a FAIL.
- Pinned tools live in `/data/simple-cache/ui-tools/` with a `SHA256SUMS` file that step 0 checks.
- Each step runs under `timeout` and `flock -s /data/simple-cache/locks/tree.lock`.
- Each step's wall time and `peak_anon_mb` are appended to `/data/simple-cache/ui-check/<head>.jsonl`.

| Step | What | Passes when | Time (estimate, basis) |
|---|---|---|---|
| 0 | Tool pins: naga, spirv-val/dis, VVL, Mesa version string, node, the SC stack | every sha256 matches | 1 s |
| 1 | Shaders (N1): naga with `ReadZeroSkipWrite`, spirv-val, the W1–W14 lint, `ui-shaders.lock` grows only | 0 findings | 15 s (run.sh's naga pass is seconds) |
| 2 | UI test ids: every id in `tools/ui-expected.txt` (lead-owned) passed in both of verify_w5's modes; no id missing | all present and passed | 5 s (reads result files) |
| 3 | Phase and clock rows (N2, #16): `llvm-nm` of each UI object. `dlopen`/`dlsym` only in the loader; no `clock_gettime`/`time` outside the listed readers | 0 findings | 10 s |
| 4 | `c_vk_test` set (N3, N13, N14) on lavapipe with VVL | every test exits 0; messages 0; live objects 0 | 3 min (the prototype suite is 11 s of tests + 2 s device; the C suite is larger) |
| 5 | C vs GPU (N5) on lavapipe: S1–S5, 201 widths, 1,000 fuzz scenes | 0 mismatches | 2 min (prototype: fuzz 4.6 s, widths 1.4 s, at load > 100) |
| 6 | SC emulation (N4) | 0 messages, 0 faults | 2 min (`hello_sc` edit-build-run 0.55 s; the full set is larger) |
| 7 | wasm (N12): `c_wasm` modules vs native on N6/N8 vectors under node | equal bytes | 1 min |
| 8 | JS drivers (N18) under node with fakes | 0 uncaught errors; sizes under cap | 30 s |
| 9 | Perf (§3.5): base and head perf binaries, interleaved on one pinned core: M1, M6, M10, M15 instructions, M8 sizes, M9 bytes, M13 groups and syncs | every rule of §3.5 holds, or a signed `perf-accept` names the metric | 4 min (base binaries cached per base sha; 7 × 2 runs per workload) |

**Total:** about 13 minutes at load ≤ 50; cap 25 minutes. The cap is itself a check, so a step that slows down is
seen, not skipped.

**How each step moves into the gate.** A step is deleted from the script only when all three hold:
1. Simple is registered at a gate pin that contains the matching gate item;
2. for steps 4–6, the farm image carries Vulkan (D4);
3. one canary per step (a planted defect) fails both the script and a grade of the same commit, and a clean commit
   passes both.

Which gate item takes over each step:
- step 1 → N1;
- step 2 → `expected-tests.json` (`tests-*`);
- step 3 → `symbols` rows (G2);
- steps 4–6 → N3, N4 and N5's ids;
- step 7 → N12;
- step 8 → N18;
- step 9 → N16/N17 and the `perf` gate.

This is H1's own pattern: "temporary and go when the gate takes them over".

### 2.7 Enforcement pipeline

```mermaid
flowchart LR
  subgraph E[Edit: agent loop, under 1 s]
    e0[typed API + token enums: L0] --> e1[clang build -O0]
    e1 --> e2[ui check: lib/ui/check L1 + small L2 sweep]
  end
  subgraph M[Merge, every UI merge, lead]
    w5[tools/wave5-check.sh] --> uc
    subgraph uc[tools/ui-check.sh: mandatory, 10 steps, cap 25 min]
      u1[0-3: tool pins, shaders N1 W1-W14, test ids, phase and clock rows] --> u2[4: c_vk_test N3 + fault table N13 + self-test N14, lavapipe, any message fails]
      u2 --> u3[5: C vs GPU N5 + 6: SC emulation N4]
      u3 --> u4[7: wasm equal N12 + 8: JS drivers N18]
      u4 --> u5[9: perf-delta base vs head, budgets, groups per tap, sizes, bytes]
    end
    uc --> vf[verify_w5.sh: release + san, exact counts incl. N5-N22 tests]
    vf -. after registration .-> gg[gate grade: symbols rows, structure, scopes, N1, tests, ui judge N7, fuzz, c_proof N11, perf N16 N17]
  end
  subgraph N[Nightly]
    n1[real GPU under D7: N5, N14, GPU timestamps, worst frame]
    n2[full sweeps N8, fuzz 2M runs, CBMC larger N, sim 2000 seeds]
    n3[soak: VmHWM, object counts, JS heap; wall, wasm, WebGPU, eMMC bands]
  end
  subgraph R[Release]
    r1[tools/ui-release.sh: hard limits from the last nightly of this commit]
  end
  E --> M --> N --> R
  N -. regression issue .-> E
  uc -. step moves when gate item + D4 + canary agree .-> gg
```

## 3. Performance measurement and tracking

### 3.1 What the probes say about measuring here **[F: `probes-enf/stability.txt`]**

At load 20.7 on the shared 7950X:
- user-mode instructions of one binary vary by 6 in 29.8 M (2×10⁻⁷);
- callgrind is exact;
- wall time ranges from 3.0 to 5.3 ms.

The gate saw the same tail on its Xeons: the drift grows with the window's duration, not with the count
(`gate:docs/perf.md:114`). So the metrics that gate merges are instructions, counts and bytes. Times are tracked.

### 3.2 Storage cost per tap: one consistent set (review m1) **[F where marked, else E]**

- **f** = 2.60 ms per fsync: this host's NVMe under shared load. 5.525 s for 2,126 syncs
  (`plan/wave5/perf.md:54`) **[F]**.
- **A committed group is 2 fsyncs** (ruling C1, `plan/wave5/perf.md:140`; `runtime.md:49-50`), so **5.2 ms here**
  **[F]**.
- **Per frame:** the paint step's group (`ui.prims`) must be synced before the driver may draw it (outlets after
  COMMIT). The frame after a tap therefore waits for 1 group (5.2 ms) when the deciding input step and the
  `ui.vsync` paint share a group. It waits for 2 groups (10.4 ms) when they do not **[E]**.
- **Per tap:** the down and up steps, each with its paint, come to up to **4 groups = 8 fsyncs = 20.8 ms** of
  syncing **[E]**.
- **Lone groups:** `ui.presented` and `ui.timing` may wait. A burst's last report costs a lone group after
  1,000 ms (`rulings.md:1650-1656`), and so does each minute label.
- **On eMMC/SD** (the Pi 5 target): f is unmeasured. Every figure above scales by f_device / 2.60.
- These estimates are replaced by the counts of M13 (deterministic, under `simfs`) times M14 (measured on the
  device). Other plan files should quote "groups per tap × 2 × f" rather than a fixed ms figure.

### 3.3 Metrics **[P]**

| Id | Metric | Definition | Measured by | Det. | Gate |
|---|---|---|---|---|---|
| M1 | `cpu.instr.<stage>` | User-mode instructions of one call, median of 7, per scripted frame. Stages: `ui.table` fold, view, `ui.paint` (layout + emit → `ui.prims`), `ui.pointer` (hit + decisions), check, C bin. Per session: sum, p50 and max | gate `ctest/perf` harness; callgrind if no PMU | yes | **merge** |
| M2 | `cpu.wall_ns.<stage>` | the same window, median and min of 7 | same | no | nightly band |
| M3 | `gpu.pass_ns.<pass>` | `vkCmdWriteTimestamp` around bin and raster × `timestampPeriod`. One query pool per swapchain image, added to the reservation table (0 queries today, `research/vulkan-sc.md:230`; SC `queryPoolRequestCount` exists) | renderer, recorded once | no | nightly band |
| M4 | frame p50/p99/max | CPU: `ui.vsync` dequeued → submit; GPU: first to last timestamp; per session | `ui.timing` records | no | tracked |
| M5 | `latency.input_present_us` | Input stamp → present completed (`VK_KHR_present_wait` [U], else the present fence), on readers of the BI2 list only (#16) | `ui.timing` on the real GPU | no | nightly band |
| M6 | `startup.*` | Wall time per startup step (pipelines one by one) and instructions of the CPU path | harness, timestamps | instr yes | instr: **merge** |
| M7 | `mem.*` | `.data`+`.bss` per binary (`ram-budget`); the device memory total (generated constant); VmHWM after warm-up and after the soak; JS heap after a web soak | facts; `_Static_assert`; `/proc`; node | first two yes | first two: **merge**; growth: **release** |
| M8 | `size.*` | Native `.text`+`.rodata`; stripped `.wasm`; shipping SPIR-V (bin + raster only); pipeline cache; JS bundle | build outputs | yes | **merge** |
| M9 | `events.bytes_per_ui_minute` | Bytes appended by the UI kinds (`ui.input`, decision records, `ui.prims`, `ui.presented`, `ui.timing`) per minute of scripted use, simulated time | replay in `hostsim` | yes | **merge** |
| M10 | `worst.gpu.instr`, `worst.gpu.ns` | The full-capacity display list (16,384 prims, every tile at 48 + overflow, 64 KB text) at 2048×1280 and at the target size: CPU instructions to produce it; GPU bin + raster time | M1; M3 on the real GPU | instr yes | instr: **merge**; ns: **release** ≤ frame budget and ≤ fence timeout / 4 |
| M11 | `lvp.<pass>_ns` | M3 on lavapipe | N3 tests | no | tracked |
| M12 | complexity class | `perf` gate classes per stage: paint and check O(n); pointer O(inputs × n); overlap O(siblings²); bin O(tiles × prims), declared | `perf` gate | yes | **merge** (exists) |
| **M13** | `groups_per_tap`, `syncs_per_tap`, `groups_per_ui_minute`, `syncs_per_ui_minute` (review M10a) | Groups committed and fsyncs issued from a `ui.input` that activates to its `ui.presented`, and per minute of scripted use, lone report groups included | `simfs` counting copy of the fs port (as P701's `perf_bench drive`) in `hostsim` over S1–S3 | yes | **merge**: no growth without a signed accept |
| **M14** | `fsync_us.<device>` p50/p99/max (review M10b) | `fsyncbench` (C, about 100 lines [P]): 2,000 × (append 4 KiB, `fdatasync`) and the real group pattern (records + sync, COMMIT + sync), on each storage of the target class: eMMC, SD, USB SSD | target device (D8) | no | tracked; feeds the tap-latency estimate M13 × 2 × M14 |
| **M15** | `cpu_raster.worst.instr`, `cpu_raster.oos.instr`, `cpu_raster.worst_ms.<device>` (review M10c) | The last rung: the CPU rasteriser drawing M10's full-capacity list at the target size, and the out-of-service scene (#39) | M1 harness; wall time on the device | instr yes | instr: **merge** (delta + budget); ms: **release** — full capacity ≤ 100 ms (≥ 10 fps, degraded but usable) and out-of-service ≤ 16.7 ms on the target device [P budgets, to confirm in phase B] |
| **M16** | `wasm.wall_ns.<stage>`, `wasm_native_ratio` (review M10d) | `c_wasm` modules (`ui.paint`, pointer, check, C bin) per frame of S1–S3 under the pinned node, median of 7; ratio to native wall in the same quiet run | node runner (N12's) | no | nightly band on the ratio (> 10 % alert) |
| **M17** | `webgpu.frame_ns` p50/p99, `webgpu.pass_ns` (review M10d) | The web build in headless Chrome over S1, with WebGPU `timestamp-query` where the browser grants it [U]; otherwise frame-to-frame time only | lang-bench's CDP tooling (`web/shot.py` pattern) | no | tracked nightly |

**`ui.timing`** (recorded-only, the lead's design) carries `cpu_us`, `gpu_us`, `lag_us` and the frame number, never
read by a module. Its bytes count in M9 and its lone groups in M13. Field frame times reach the lake through the
product's own log. The record's size is set in `simple-fit.md`; this file quotes none (review m2).

### 3.4 Workloads **[P]** (review m10: only screens the demo till has)

Every workload is a committed raw event file: fixed inputs, simulated time, fixed seeds. Its sha256 is bound in the
gate's perf bundle (`gate:docs/perf.md` "The perf bundle"), and in `tools/ui-perf-budget.toml` until registration.

| Id | Session | Screen, viewport | Inputs |
|---|---|---|---|
| S1 | Order: browse categories, add 20 items, change quantities | order screen (product grid, bill, header), 1280×800 | about 300 taps |
| S2 | Pay: open the pay panel, key a tendered amount, confirm, back; 20 times | pay panel, 1280×800 | about 200 taps and keys |
| S3 | Full bill: fill the bill to its line cap, scroll the bill panel, remove 10 lines | bill panel, 1280×800 and 800×1280 | about 150 taps, 300 scroll steps |
| S4 | Full capacity (M10, M15), static | stress scene, 2048×1280 and the target size | 64 input records, one batch |
| S5 | Width sweep 320..2048 step 8 of S1's final state | order screen | none |
| S6 | Cold start to the first presented frame | — | none |
| S7 | Out-of-service: the host reports `LOW_SPACE` mid-S1 | order screen → constant scene | S1's first 50 taps |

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

**Interim, in `ui-check.sh` step 9:**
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
1. **The merge check.** The `ui-check` record of `<commit>` shows 10 of 10.
2. **The nightly records.** The perf store has records for `<commit>`, `quiet=true`, under 48 h old. They show:
   - M10 GPU worst ≤ budget and ≤ fence timeout / 4;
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
- the build and workload: `toolchain_sha`, `workload`, `workload_sha256`;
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
  subgraph merge[Merge: ui-check step 9, later the gate]
    bb[base worktree at base sha, head's gate pin] --> bbin[base perf binaries, cached per sha]
    hb[head build in verify_w5] --> hbin[head perf binaries]
    bbin --> act[one run: pinned core or one worker, 7 interleaved pairs, bundle sha pinned]
    hbin --> act
    sim[hostsim + simfs replay of S1-S7] --> cnt[M9 bytes, M13 groups and syncs per tap]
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
  ft[ui.timing in product logs] --> lake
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

## 4. Order **[P]**

1. **Phase A, nothing new needed:**
   - `lib/ui` goes into `tools/evscopes.toml`: `limits.checked`, `module_may_use`, `driver_may_use`, and an
     `[[application]]` for `uidemo` (review m5; the lead edits the scope file, or `evlimits` blocks the merge);
   - N6 and N9 on the C modules;
   - N20's UTF-8 tests;
   - `ui-check.sh` steps 0–3, 7 and 9 (instructions, M9 and M13 under `simfs`), from the first `lib/ui` merge;
   - `tools/ui-expected.txt`.
2. **Tool builds and pins** under `/data/simple-cache/ui-tools/` (§5 memory limits): VVL from Khronos source,
   naga, spirv-tools, node, and a CBMC release binary.
3. **Phase B (renderer):** N2 phase tables, N13, N14, steps 4–6 (N3, N5, N4), M3, M10, M15, S7/N19. The phase-B
   measurement adds M14 on the target device (D8) **before D1 and D2 are answered**.
4. **Phase C (Till):** N21, N22, N10, N15, M13 per tap on S1–S3, N8 with Money's menu names.
5. **Web:** N18, M16, M17 with the web build. N12 is re-proven with the gate's lld through Buck2.
6. **Nightly**, once D7 is answered: real-GPU rows, the soak, bands; then `ui-release.sh`.
7. **Into the gate** as items land and Simple is registered: N1, N3/N4 (needs D4), N7, N11, N12, N16, N17, N18; G5
   absorbs N21. Each `ui-check.sh` step is retired by the §2.6 rule.

## 5. Blockers and decisions

| Item | Kind | Needs |
|---|---|---|
| Plain VVL missing | tool | **Build from Khronos source** (Vulkan-ValidationLayers at a pinned tag, with its pinned glslang/SPIRV-Tools/headers), not the LunarG SDK. The same goes for the `json_gen` layer, from VulkanSC-pcutil (already built in `vksc/`) |
| CBMC missing | tool | A pinned release binary (no source build); `~/bin/cbmc-gcc-shim` stays off PATH |
| naga, spirv-tools only under `/data/simple-ui` | tool | Pinned copies in `/data/simple-cache/ui-tools/` now, gate toolchain later |
| **Memory and disk for source builds** (review m12) | rule | Everything is on `/data`, with `TMPDIR` on `/data` (`/tmp` is tmpfs and counts against the agents' cap), under `flock /data/simple-cache/locks/tree.lock`, and one build at a time. <br>• VVL: `cmake --build -j 4`. The SC layer built at `VVL_J=4` (`vksc/build_stack.sh:50`) inside the cap; the whole SC stack took 3–4 min and 701 MB on disk. <br>• naga: `cargo install -j 4` (run.sh used `-j 8`). <br>Both run under the meter. If `peak_anon_mb` passes 3 GB (the per-command brief limit), halve `-j`. The 8 GB per-command cap is never raised |
| Vulkan in the farm image (D4) | **owner** | Until then steps 4–6 of `ui-check.sh` are the binding check |
| Simple's registration, gate pin move | gate session, lead (BR1, BR2) | Before any step can leave `ui-check.sh` |
| **D7: unattended nightly real-GPU runs** (review m7) | **owner** | Yes: nightly GPU rows run in the quiet window, and a fault can take the desktop down. No: each real-GPU run needs a go, and `ui-release.sh` shows the run ids. Proposed for `plan/ui.md` §6 |
| **D8: a target-class device** (review M10b) | **owner** | A Pi 5 (or the venue's actual till hardware) with eMMC, SD and USB SSD, reachable by ssh for `fsyncbench`, M15 and the S1 replay. Needed before D1/D2 are answered. Proposed for `plan/ui.md` §6 |
| Exclusive CPUs (D5) | owner, root | Optional; instructions gate merges without it |
| BI2 reader list (review B5) | lead ruling | #16's rows and M5 depend on it |
| Fixed-size window or re-seal rung (#9, review M4) | lead | N2 and N13 rows follow the choice |
| `dl` in `system_libs`, or a loader stub (N2) | gate item | Before the renderer can pass a grade |
| perf counter inside RE containers | [U] | Fallback: callgrind (exact, about 50× slower) |

## 6. Discrepancies noticed

- **Bounds policy.** `shaders/run.sh:53` still emits with `Restrict`; the lead's choice is `ReadZeroSkipWrite`. W12
  rejects the old policy, so `run.sh` must change, and `build.md:101` with it. Browsers clamp (Tint), so W14 makes
  out-of-bounds indices unreachable rather than relying on either policy.
- **Fragment shader wording.** The prototype's "bilinear glyph sampling" reads a `const` array, not a sampler,
  so W4 already holds.
- **Contrast.** The prototype uses the nearest filled ancestor (`shaders/README.md:309`); N7 uses the composited
  background.
- **The gate's perf doc.** Its Zen 4 counter note (`gate:docs/perf.md:72`) is stale for this host.
- **`plan/ui.md`.** It still says "release gate" (§4), "2 fsyncs per tap (about 5 ms)" (D2) and `cpu_ns`. This
  file's §3.2, §3.6 and `ui.timing` replace them.

## 7. Changes in revision 2

| Review item | Where |
|---|---|
| M9: Vulkan checks advisory | §2.6 `ui-check.sh`: mandatory, 10 steps, pass line, times, how each step moves into the gate; §2.1, §2.7 |
| M10a–f | M13 (groups and syncs per tap, `simfs`), M14 + D8 (eMMC/SD), M15 (CPU raster worst + out-of-service budgets), M16/M17 (wasm, WebGPU), §3.5 the exact `perf-delta` inputs, builds and run, §3.6 `ui-release.sh` |
| M8, M11, B2, B3, M1, M2, M4, M5, M12, B5 (enforcement parts) | map rows 39–46, rows 5, 9, 13, 15, 16; N2 rewritten for `dlopen`; N18–N22 |
| Lead's design | `ui.paint` and `ui.prims` (rows 27–29, N5, N10), `ui.vsync` (row 43, M4), pointer decisions (row 15), `ui.timing` (§3.3), `ReadZeroSkipWrite` (W12, W14), VVL from source (§5), shipping WGSL bin + raster only (W13, N5) |
| m1 fsync figures | §3.2, one set: f, 2 per group, per frame, per tap, lone groups |
| m2 names, m3 bounds, m7 GPU runs, m8 lld, m9 browser path, m10 workloads, m11 pixels, m12 builds | §3.3 note; W12/W14; D7; N12; row 32; §3.4; row 10; §5 |
| Removed | "M-ci" (Simple has no CI job), "blocks release" with no mechanism, the S2/S3 screens that do not exist |
