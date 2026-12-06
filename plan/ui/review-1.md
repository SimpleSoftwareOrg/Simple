# Review 1 of the UI plan (`plan/ui.md` and `plan/ui/*.md`)

*2026-12-06 · independent, read-only · branch `ui/plan` at 4a114962 (wave5 838159d6) · gate read at `origin/main`
eb59ec7a through `/data/gate-wt/lane1-main` (`git show`). Paths are relative to `/data/simple-wt/UIPLAN` unless
they start with `gate:` (gate main) or `/data`.*

**Verdict.** The direction is sound and most gate facts check out, but the event design of the frame path does not
work as written: the input fold, the redraw cascade and the static step bound break wave-5 rules. A rendering
display driver and new clock readers also need rulings that the plan says it does not need. 5 blockers, 12 major,
12 minor, 5 sequencing risks.

**Checked and correct:** the gate has 26 gates (`gate:gate/order.txt`); catalog families UI 19, A11Y 17, PERF 17,
TXT 15 (`gate:docs/problem-classes/catalog.csv`); registered products are annas-c, business-apps and selftest; `scopes`
is not wired (`gate:docs/scopes.md:7`); sim seeds 200/2,000 (`gate:docs/grade.md:217`); perf bound `16 + max/32768`
(`gate:docs/perf.md:114`); the 9 wasm string functions (`gate:toolchains/wasm/include/string.h`); Simple's gate pin
225280d already has `c_wasm`; Money has 5 subsystems; the caps in `lib/rt/evdecl/evdecl.h:19-42`; the arithmetic of
simple-fit §2.4. Production `lib/rt` code calls only `memcpy memset memcmp memmove strlen strncmp strcmp`, all
among the nine; `stdio.h` and `stdlib.h` appear only in tests.

## 1. Blockers

**B1. `ui.pointer` folds `ui.input` into press, capture, focus, caret and text buffers.** This breaks three rules.
- *Evidence:* `plan/ui/simple-fit.md:213` ("folds `ui.input` into `ui.interact` (press, capture, scroll, focus,
  caret, text buffers)"), and `:415` (hit test on `ui.table` inside the pointer).
- *Rule (a):* "the fold of an input records only that the input was seen" (`plan/wave5/host.md:108`, ruling AE1).
- *Rule (b):* "a fold never re-derives a decision that needs anything outside its own selector's part"
  (`host.md:108`). A press needs a hit test against `ui.table`, and a fold sees no other selector (the plan says so
  itself at `simple-fit.md:43`).
- *Rule (c):* `screen.view` (subsystem `screen`) must read `ui.interact` (subsystem `ui`) to draw press, focus, caret
  and the typed text. That read is `read-outside-subsystem` (`plan/wave5/runtime.md:4423`, decision 2 at `:61`).
- *Fix:*
  - The pointer's **handler** hit-tests and emits its decisions as its own records (`ui.pressed`, `ui.focused`,
    `ui.caret`, `ui.scrolled`, plus `ui.text`). Its fold folds only those records.
  - Put the part the view must draw in a **fold-only shared** instance (`ui.interact` as `systems/till/shared`) that
    folds those records, so every subsystem may read it.
  - Recount §2.4: tap down then gains a pointer record and a `ui.redraw`, which the table leaves out today.

**B2. `ui.redraw` makes two frames in one step, both with the same number.** The second diff is taken against a
stale base.
- *Evidence:* the plan's own tap emits two redraws: the pointer's "press cleared" and `bill.lines`'
  (`simple-fit.md:416-418`; `ui.md:117-121`).
- *Why:* the cascade is breadth first (runtime decision 1). The order is `input, activate, redraw_a, line_added,
  redraw_b, nodes_a, frame_a, …`.
  - `redraw_b`'s handler sees `line_added` folded but **not `nodes_a`**. So the view diffs against the old table and
    emits `nodes_b` and `frame_b`.
  - Both frames take `ui.table.frame + 1`, so the frame numbers (and the region epochs keyed by them) are not unique.
  - A row that `nodes_a` changed and B's state sets back to its old value is left out of `nodes_b`. The table then
    differs from `frame_b.digest`, the driver reports a false `DIGEST` defect and draws nothing.
  - The claim "the second one finds the digest unchanged" (`simple-fit.md:121`) is false.
- *Fix (pick one, by lead ruling):*
  - (a) A runtime "end of cascade" delivery (for example `rt.step_end` to subscribed handlers). This changes `lib/rt`,
    against `ui.md:327`.
  - (b) A static rule checked over the evplan cascade graph: `ui.redraw` has `most = 1` and is reachable at exactly
    one depth per start kind.
  - (c) The view builds frames only in its own step, triggered by a display-pushed input. This adds a group per frame.
  - In every case the **`ui.table` fold assigns frame numbers**, not the view.

**B3. The static step bound of a `ui.input` step blows past every cap.**
- *The formula:* `C(k) = rec(k) + Σ most × C(j)` (`runtime.md:4446-4451`).
- *The inputs:*
  - a batch carries up to 64 records (`simple-fit.md:286`), so the pointer may emit many `ui.activate`;
  - each `ui.activate` → `bill.*` → `ui.redraw` → a full table: at least 8 `ui.nodes` of up to 64 KiB, about 525 KB.
- *The result:* `most` = 32 gives about 16.8 MB, above `EV_MAX_STEP_BYTES` (16,777,216, `evdecl.h:39`). The plan
  would fail `step-budget-exceeded`, or would need a group of over 16 MB.
- *Two more facts against it:*
  - every step reserves its whole `step_bytes` (ruling BN3);
  - the push mark needs `reserve_bytes ≥ inbox_inputs × step_bytes` (`host.md:100`).
- *Wrong claim:* "Till's largest step … about 460 KB" (`simple-fit.md:341`).
- *Fix:*
  - The input driver closes a batch after each up and each key that can activate. Then the pointer emits at most
    one `ui.activate` (`most` = 1).
  - Every emitter of `ui.redraw` has `most` = 1.
  - Put `evplan_step_bound` figures for every Till start kind in the plan, and add a test that pins them.

**B4. The display driver renders, and the plan says it needs no ruling** (`simple-fit.md:90-94`).
- *What it does:* it runs layout, emit, bin and raster (`ui.md:124`, `simple-fit.md:215`).
- *Why that needs a ruling:*
  - BV1 names "a driver that renders" as against "a driver parses nothing and decides nothing" and the borders
    (`plan/wave5/rulings.md:1724-1726`; `docs/architecture.md:701`).
  - Reading a selector is beyond the "one shape" of a driver (`architecture.md:699`). D1 (`host.md:119`) is a
    precedent only for the edge's key check.
- *The plan also contradicts its approved direction.* "The GPU only turns a display list into pixels" (`ui.md:10-11`,
  `options.md` "The GPU side"), yet the plan runs **emit and bin on the GPU** (`ui.md:89,124`; `simple-fit.md:215`).
  That keeps the C/GPU divergence class (#29) and float/logic risk in the per-frame path.
- *Fix:*
  - Ask the lead for an explicit ruling. It permits one generic driver that applies only pure `lib/ui` functions to
    a stored selector, with pixels as the only unstored output.
  - Move emit and bin into C, where they are already planned as twins. The GPU then rasterises an uploaded display
    list, and the WGSL emit/bin stay as a bulk checker.
  - Store a `dlist_digest` in `ui.presented`, so R10 and N10 can compare display lists. Today only the table
    digest is stored (`simple-fit.md:297`), so "replay compares display-list digests" (`ui.md:131,148`) cannot hold.

**B5. New clock readers without the BI2 list and ruling.**
- *The rule:* BI2 says that "only the clock driver reads the real clock" and that the design names every other
  reader for a lead ruling **before code changes** (`rulings.md:1271-1275`). BQ2 admitted only socket, HTTPS and TLS
  deadlines (`:1611-1612`).
- *The readers the plan adds:*
  - the display: pacing, animation, `cpu_us`, `gpu_us` and `lag_us` (`simple-fit.md:297`);
  - the input driver: `span_us`, `dt_us` (`:286`);
  - M5 (`enforce-perf.md:302`).
- *The contradictions:*
  - UR2 is "ruled" (`ui.md:307`) while D3, the clock question it depends on, is still open (`ui.md:318`);
  - enforce-perf #16 cites BI2 as the very mechanism (`enforce-perf.md:151`).
- *Fix:*
  - Write the BI2 reader list: display monotonic, OS event stamps, GPU timestamps (a device clock, not the port).
  - All readers use the same replaceable port, so `hostsim` gives deterministic figures.
  - Get the ruling before phase B. Withdraw UR2 until then.

## 2. Major

**M1. The two layouts agree only if every layout input is pinned in `ui.table`.**
- *Same table?* `evhost_run` commits each group before it returns (`runtime.md:5146-5155`). So the driver reads
  committed state that matches the latest `ui.frame`, and the pointer reads the table as of its step. The pointer's
  table can be newer than the shown frame; the region epochs cover that.
- *What is not pinned:*
  - **The viewport.** The pointer needs it, but `ui.table` does not keep it (`simple-fit.md:105-106`). The driver
    may use the swapchain extent instead.
  - **Track lists.** `ui.tracks` (`:290`) moves rects but bumps no epoch.
  - **Resizes.** `ui.surface` bumps no `cover_frame`.
  - **The digest.** It is computed by the view over its scratch arena and by the driver over the folded arena, which
    holds holes from replaced texts.
- *Fix:*
  - `ui.table` holds the viewport, the scale and the tracks. Any change to them moves `cover_frame`.
  - The digest is over a canonical form (rows, then texts by node index), never raw arena bytes.
  - Test: the pointer's rects equal the driver's rects for every frame of S1–S5.

**M2. The fallback ladder and its waits break the host rules.**
- *Re-emitting the outlet:* `ui.health` emits `ui.mode` again in the step that handles `ui.mode_set`
  (`simple-fit.md:344`). That breaks "a step that handles a driver's answer … never emits that outlet to repeat the
  same work; a repeat leaves in a `clock.tick` step" (`host.md:108,2538`), at least for "device rebuild, up to N times".
- *Open waits:* an open mode attempt is a wait for a driver's answer. It needs a seconds-left count, a wake and
  settling at `rt.started` (`host.md:111`, BI4 at `rulings.md:1282`).
- *`DIGEST`:* no recovery path (`simple-fit.md:108-109`). The CPU rung reads the same table and fails again.
- *Fix:* retries go through `clock.wake` with a capped count. `ui.health` gets the BI4 predicate and the three wait
  tests. On `DIGEST`, the view emits a `RESET` frame, once per wake.

**M3. Catalog `ui.nodes` is not expressible, and the size figures are wrong.**
- *The tail:* rows plus text in one tail (`simple-fit.md:289`) is `EVCAT_TAIL`: records with a part role are
  refused (`runtime.md:757`).
- *The offsets:* `text_at`/`text_bytes` are u16, but the arena is 65,536 B
  (`/data/simple-ui/shaders/README.md:75`).
- *The event count:* the payload is 65,504 B (`lib/rt/evcontract/evcontract.h:13-14`), so 682 rows fit an event.
  4,096 rows need 7 events plus at least 1 for the text, not "k ≤ 6" or "426 KB" (`simple-fit.md:84,103`).
- *Fix:* two entries, `ui.nodes` (records) and `ui.strings` (text). Make the text arena 65,535 B or use u32
  offsets. Fix the figures.

**M4. Resizing contradicts R5 and N2.**
- *What the plan has:* phase 1 is a resizable X11 window (`ui.md:192`, `build.md:321`), and `ui.surface` carries
  size changes (`simple-fit.md:287`).
- *What a resize does:* a new size means `OUT_OF_DATE`. Then the swapchain, the image views and the framebuffers are
  recreated, and the command buffers are re-recorded, all after the seal.
- *Against:* R5 ("recorded once"), N2 ("create only in the startup module") and the research's fixed-mode
  assumption (`vulkan-sc.md` #9 "no resize").
- *Fix:* a fixed-size window (min = max size hints) and letterboxing. Or name "re-seal" as one ladder rung that
  re-runs startup steps 8–11, with N2 rows for that one path and a test.

**M5. N2 cannot see Vulkan calls through `dlopen`.**
- *The design:* the renderer reaches Vulkan through `dlopen` and a function table (`build.md:326-328`; N13
  `enforce-perf.md:223`). Then no `vk*` symbol is imported, so the "link-level fact" (`:212`) sees nothing.
- *Also missing:*
  - `system_libs` allows only `pthread` and `X11` (`gate:docs/product-checks.md:199-201`). `dlopen` on glibc 2.31
    needs `-ldl`, and neither the gate items nor phase G list that change.
  - `VkPhysicalDeviceProperties` (about 824 B) on the stack fails `-Wframe-larger-than=512`.
- *Fix:*
  - One table type per phase: the frame-phase struct has only the 6 frame calls, so the frame module cannot name a
    create function.
  - A gate source rule on table member use.
  - Add `dl` to the G list, or link the loader through a gate-pinned stub.
  - Use caller or static storage for property structs.

**M6. The wasm host core cannot build today.**
- *The chain:* `evhost`, `evstep`, `evlink` and `evreplay` → `lib/rt/evcat` (BUCK deps) → `gate//third_party/mbedtls`.
  That target is the whole TLS library with `MBEDTLS_PLATFORM_C`, and `gate_platform.c` includes `<errno.h>` and
  `<sys/random.h>` (`gate:third_party/mbedtls/gate_platform.c:3-5`).
- *The rule:* under `c_wasm` any such header is "file not found" (`gate:docs/toolchain.md:279-283`).
- *The contradiction:* the plan both calls this "unverified" (`simple-fit.md:356`) and says nothing in `lib/rt`
  changes (`ui.md:327`). It cannot be both.
- *Fix:* a gate-owned SHA-256-only target that builds freestanding (mbedTLS `sha256.c` with a minimal config, or a
  vetted standalone), cross-tested byte for byte against mbedTLS. `evcat` switches to it, by lead ruling. Probe
  `c_wasm` of `evhost` + `drvloop` in phase A, not D.

**M7. The wasm port model is self-contradictory, and OPFS does not meet "stored before any reply".**
- *Imports:* `build.md:230` says "C never calls JS (zero imports)". `simple-fit.md:355` says "trampolines into
  imported JS". `evhost_run` calls the `kfs`, wall, monotonic and lock ports synchronously, mid-run
  (`lib/base/ports/ports.h:193-202`).
- *What OPFS sync handles offer:* read, write, truncate, flush and getSize. `list`, `remove`, atomic `replace` (the
  `.cut` file) and `free_bytes` are async or missing.
- *Durability:* the rule is "stored before any reply" (`plan/wave5.md:56`). `flush()` durability, best-effort
  eviction and "clear site data" are browser policy.
- *Fix:*
  - Declare a fixed synchronous import table: the ports, nothing else.
  - Pre-open every file handle before `evhost_open`, and design `replace` over two pre-opened slots.
  - Take `free_bytes` from a quota read between turns, documented as approximate.
  - Refuse to open without `persist()` granted, or classify the browser stream as a copy that counts only once the
    server has it (`architecture.md` §8.1).

**M8. Missing class: the host stops and the screen freezes.** Under `LOW_SPACE`/`FULL`, the refusal limit,
`POISONED` or a closed host (`drvloop` README "Low space") no step runs and no frame comes: the till keeps showing the
last bill and swallows taps. None of the 38 classes (`enforce-perf.md:134-173`) or ladder rungs covers it. *Fix:* a
driver-owned constant "out of service" scene drawn by the CPU raster when the loop reports a stopped host or low
space for N turns; one test per cause.

**M9. The merge-time Vulkan checks have no enforcement point.** Validation layers, SC emulation and C = GPU run
"outside the gate's verdict" (`ui.md:203`); `wave5-check.sh` "gains nothing" (`enforce-perf.md:245`); Simple has no
CI job. Until D4 they are advisory. *Fix:* add them, with exact counts, to the lead's pre-merge script (H1's
interim form, like `verify_w5.sh`) until the worker image carries Mesa.

**M10. Performance tracking gaps.**
- *Syncs and storage:*
  - No metric counts syncs or groups per tap or UI minute, though they set latency (2 groups a tap). They are
    deterministic under `simfs`.
  - The target storage (Pi eMMC/SD) is in no matrix row (D2 asks for it).
- *Coverage:*
  - No metric for the CPU raster's worst-case frame, though it is the last rung of the ladder.
  - Nothing for wasm or WebGPU run time.
- *Mechanism:*
  - How the base binary enters the `perf-delta` action is unspecified.
  - "Blocks release" has no release gate behind it: Simple is not registered.
- *Fix:* gate M9b `syncs_per_ui_minute`. Add M13 `cpu_raster.instr` at full capacity, with a budget. Track node and
  Chrome times nightly. Name the action inputs. Schedule an eMMC measurement before D1/D2 are answered.

**M11. Text: an ASCII-only font for a Bulgarian venue.**
- *What the plan has:* risk 5 is "monospace ASCII at first" (`ui.md:337`). N8 sweeps the `bg` locale
  (`enforce-perf.md:218`), and the till shows Money's menu.
- *Effect:* every Cyrillic name hits the missing-glyph path.
- *Also missing:* invalid UTF-8 in the text arena, and keyboard layout or XKB text input, as defect classes.
- *Fix:* Latin + Cyrillic in the phase-A atlas, UTF-8 validated in the `ui.table` fold (T1), and XKB keysym → UTF-8
  in the input driver, tested.

**M12. The JS drivers are barely checked.** WebGPU, OPFS, input and scheduler, about 500+ lines [U]
(`build.md:221`), get only `node --check` and a banned-API lint (`build.md:234`). Uncaught exceptions, promise
ordering, uncaptured WebGPU errors and `mapAsync` races are uncovered. *Fix:* run the drivers in node against fake
WebGPU, OPFS and scheduler under a recorded-script test; any `device.onuncapturederror` or error scope fails CI;
cap the JS size.

## 3. Minor

- **m1. fsync figures disagree.** "Inside one system it costs 2, about 5.2 ms" (`ui.md:103`): 2 groups is 10.4 ms,
  1 group 5.2 ms. D2 says "2 fsyncs per tap" (`ui.md:317`); §2.4 has 2 input steps a tap, so 4. *Fix:* state both
  "per frame" and "per tap".
- **m2. Names and sizes disagree.** `frame.presented` (`enforce-perf.md:162,311`) vs `ui.presented`; `cpu_ns`
  (`ui.md:279`) vs `cpu_us`; "64 bytes a record" (`enforce-perf.md:315`) vs 80 B (`simple-fit.md:297`). *Fix:* one name.
- **m3. Three bounds policies:** `ReadZeroSkipWrite` (UR1, R7), `Restrict` (`build.md:101`), "open"
  (`enforce-perf.md:451`). Tint clamps, so native and web differ out of bounds. *Fix:* pin one (`Restrict`, as
  Tint); source clamps stay first.
- **m4. UR3 vs `build.md`.** UR3 builds the validation layers from source; `build.md:75,404` still uses the LunarG
  SDK, and json_gen needs "the LunarG tree" (`:164`). *Fix:* update `build.md`.
- **m5. Scope lines.** `lib/drv` is already in `limits.checked` (`tools/evscopes.toml:38`), so `simple-fit.md:197`
  overstates. Missing: an `[[application]]` for `uidemo`; `lib/ui` in `module_may_use` and `driver_may_use`.
- **m6. Lone reports.** A lone `ui.presented` is ready after 1,000 ms (`rulings.md:1650-1656`), so each burst's last
  frame and every minute label add a group; §2.4 counts none. *Fix:* recount.
- **m7. GPU runs.** The nightly real-GPU row (`ui.md:201`) reads as unattended; `build.md:353` and the owner's
  standing rule want a go per run. *Fix:* add D7, unattended nightly GPU yes or no.
- **m8. Toolchain behind "wasm = native".** The probe linked with the host's `wasm-ld-22` (`build.md:87-89`), so
  identity with the gate's lld is unproven. *Fix:* re-run through Buck2/RE.
- **m9. Two browser display paths.** "Reads results back with `mapAsync`" (`build.md:221`) means GPU logic in the
  browser, while native runs C layout; N12 covers modules only. *Fix:* say which path the browser uses.
- **m10. Workloads without screens.** S2 and S3 (a settings form, a 1,000-row list) do not exist in the demo till.
  *Fix:* add the screens to phase C or replace the workloads.
- **m11. Pixel equality.** C = GPU pixels need integer coverage (`enforce-perf.md:145`); until then R10's CPU
  rasteriser is the only pixel check. *Fix:* say so in R10.
- **m12. Source builds.** The validation layers (C++) and naga (cargo, 67 crates) build from source. *Fix:* set `-j`
  to stay under the 8 GB per-command cap, on `/data`, under the tree lock.

## 4. Sequencing risks

1. **Scope file.** Any `lib/ui` file on a wave5-based branch is an `evlimits` finding ("a C file … in neither list",
   `tools/evscopes.toml:34-35`) until the lead edits the scope file. Phase A can develop, but not merge.
2. **Gate pin.** The new macros (`c_shader`, `c_pipelines`, `web_bundle`) and `perf-delta` need the gate pin moved,
   from 225280d, 294 commits behind gate main. BR1 lets only the lead move it, on the gate session's word
   (`rulings.md:1634-1638`). Plan phase B and E dates on that, not on phase A's end.
3. **File format.** B2 (file format 2) is pending with the owner and changes every byte figure. Hold the phase-C
   owner checkpoint (D1) until B2 is answered.
4. **Clock.** The ladder's wakes and B5's ruling depend on the clock after P751 and BQ3. Phase C must also carry the
   BI4 proofs for `ui.health`.
5. **Shared machine and gate.** The 4 agents and the 20 GB memory cap are shared with wave-5 lanes. The gate items
   N1–N17 queue behind five gate lanes. Phase G is not "in parallel" in practice: put a date or an owner on D6.
