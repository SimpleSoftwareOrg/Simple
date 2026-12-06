# UI plan: C on Vulkan under Vulkan SC rules, with a wasm/WebGPU build

*2026-12-06 · status: plan for owner review · branch `ui/plan`, based on `wave5` at 838159d6*

## Owner decisions so far

- "We do not care for certification we do care for the reliability though we will be running on commodity
  hardware, the goal is to remove as many classes of problems as we can before we even start the program once."
- "I approve the direction of design and the use of the real GPU. Let's use the Simple repo for the code."
  Approved: C on plain Vulkan 1.2, written under Vulkan SC's rules; view, layout, hit testing and frame checks as C
  pure code on the CPU; the GPU only turns a display list into pixels.
- "Wasm build is also going to be needed. Performance must be measured and tracked."

Background, in this folder:

| File | What it holds |
|---|---|
| `ui/options.md` | the options compared and why this one |
| `ui/principles.md` | Simple's rules carried into UI |
| `ui/c-ui-libraries.md` | survey of C/C++ UI libraries |
| `ui/vulkan-sc.md` | Vulkan SC deep dive and the defect-class table |
| `ui/simple-fit.md` | placement, frame data path, catalog, host integration |
| `ui/build.md` | toolchains, shaders, the pipeline table, wasm, the CI matrix |
| `ui/enforce-perf.md` | enforcement map (38 defect classes) and performance tracking |

The prototypes these are based on are outside the repo, in `/data/simple-ui`:

| Prototype | Path | What it proves |
|---|---|---|
| WGSL library | `shaders/` | byte-equal to a CPU reference over 201 widths and 1,000 fuzzed scenes |
| Vulkan SC stack | `vksc/` | Khronos stack built from source; `hello_sc` passes on lavapipe and on the real GPU |
| Probes | `plan/probes*` | wasm equals native byte for byte; the same WGSL compiles in Chrome's WebGPU |

## Short answer

- **Rules:**
  - The UI is pure C over a fixed-capacity node table, laid out top-down on an integer grid.
  - Nodes are stored parent-first, so layout has no cycles and needs no fixpoint.
  - Input becomes UI events through a pure fold, so every frame and every tap replays from the log.
- **Rendering:**
  - One renderer driver draws the display list with plain Vulkan 1.2.
  - Everything is created at startup, from one generated pipeline table.
  - Command buffers are recorded once, nothing is freed, and there is no runtime shader compilation.
  - When the GPU fails, the same display list goes to a CPU fixed-point rasteriser.
- **The browser build** compiles the same C to freestanding wasm32, which the gate already supports, and
  draws with WebGPU from the same WGSL source through a small JS driver.
- **Enforcement:**
  - Most of it sits in the gate as new judges and rules: shaders, Vulkan validation with "any message fails",
    the Vulkan SC emulation run, cap-fill tests, the UI geometry judge, CBMC, wasm = native, and perf budgets.
  - Simple holds the product tests: C = GPU equality, sweeps, metamorphic and replay tests, fault injection.
- **Performance** is gated on instruction counts, which are deterministic: +2 % fails a merge. Wall-clock and
  real-GPU times are tracked nightly within noise bands. Results are stored as events and land in the lake.

## 1. Architecture

### 1.1 Runtime

```mermaid
flowchart LR
    subgraph DRV["Drivers (I/O only, decide nothing)"]
        INP["input<br/>OS / DOM events → ui.input batch"]
        DIS["display<br/>Vulkan · WebGPU · CPU blit"]
        CLK["clock (existing)"]
    end
    subgraph CORE["Host core"]
        SEQ["sequencer"]
        RAW[("raw event file")]
        SEL["selector state<br/>ui.table · ui.interact · till.menu · bill"]
    end
    subgraph MODS["Pure modules (system till)"]
        PTR["ui.pointer<br/>hit · focus · text → ui.activate / ui.value / ui.text"]
        VIEW["screen.view<br/>state → node-table diff → ui.nodes + ui.frame"]
        BILL["bill.lines · bill.pay"]
        HLT["ui.health<br/>presented · faults · fallback ladder"]
    end
    subgraph LIB["lib/ui (stateless libraries)"]
        LAY["layout"] --- HIT["hit"] --- CHK["check"] --- EMIT["emit/bin"] --- RAS["raster (CPU)"]
    end
    INP -->|ui.input| SEQ
    SEQ --> RAW
    SEQ <--> MODS
    MODS --> SEL
    SEQ -->|ui.frame request| DIS
    DIS -->|ui.presented / ui.device_lost| SEQ
    DIS -. reads ui.table .-> SEL
    PTR -.-> LIB
    VIEW -.-> LIB
    DIS -.-> LIB
    DIS --> GPU["GPU: emit → bin → raster<br/>(SPIR-V or WGSL, built offline)"]
    DIS -->|device lost| RAS
    CLK <--> SEQ
```

| Unit | Kind | Purpose | Detail |
|---|---|---|---|
| `lib/ui/*` | library, pure | node rows, builder, layout, hit, check, emit/bin, CPU raster, font | `ui/simple-fit.md` §3 |
| `lib/mod/ui/{table,pointer,health}` | generic modules | node-table selector; input fold; fallback ladder | §3.2 |
| `lib/drv/display`, `lib/drv/input` | drivers | display: frame request in, `ui.presented` out; input: OS events in, `ui.input` out | |
| `lib/io/vkdev`, `lib/io/surface` | I/O adapters | Vulkan under SC rules; the surface (X11 from the pinned sysroot first, `VK_KHR_display` later) | |
| `systems/demo_till` in `apps/uidemo` | first application, own root | the POS demo; `ui`, `screen` and `bill` are 3 of its 5 subsystems | |

- **Not in the Money or Front systems.** Money is already at its cap of 5 subsystems. A tap that crossed
  systems would cost 3 committed groups, about 15.6 ms of fsync; inside one system it costs 2, about 5.2 ms.

### 1.2 One tap, end to end

```mermaid
sequenceDiagram
    participant OS as input driver
    participant H as host core (sequencer + raw file)
    participant P as ui.pointer
    participant B as bill.lines
    participant V as screen.view
    participant D as display driver
    OS->>H: ui.input (batch: tap at x,y, stamped)
    H->>P: ui.input
    P->>H: ui.activate(node key "product 17")
    H->>B: ui.activate
    B->>H: bill.line_added, ui.redraw
    H->>V: ui.redraw
    V->>H: ui.nodes (changed rows only), ui.frame(digest)
    Note over H: group commit (fsync) before anything leaves
    H->>D: ui.frame
    D->>D: read ui.table, check digest, C layout, upload, GPU emit/bin/raster, present
    D->>H: ui.presented(frame, digest, cpu_ns, gpu_ns) — may wait for the next group
```

- **Data path:** node-table deltas as events (`ui/simple-fit.md` §2).
  - Estimated cost: 10–18 MB/day for a typical day, and up to about 2.3 GB/day for an all-day 60 fps drag.
  - An idle screen costs 0 bytes and 0 syncs.
  - The display list is never stored; replay rebuilds it and compares digests.
- **Geometry never animates.** Only paint does (colour, opacity, progress), timed from the stamp of the step that
  started it. So hit tests and checks never depend on time.

### 1.3 Rules every UI change follows (fixed)

| # | Rule | Removes |
|---|---|---|
| R1 | Nodes are stored parent-first (`parent < index`). A violation marks the subtree invalid; it never hangs | layout cycles |
| R2 | Sizes flow top-down only: a rect is a function of the parent's rect, its grid and the node's slot. Overflow is clipped or marked | relayout loops, content-driven surprises |
| R3 | Integer pixels in everything logic can see: layout, hit, check, binning | cross-device divergence in logic |
| R4 | Every capacity is a named constant with designed behaviour at cap and cap + 1 | runtime exhaustion |
| R5 | Every Vulkan object, buffer and pipeline is created at startup from one generated table. Nothing is freed until shutdown, and command buffers are recorded once | allocation failure, leaks, runtime compiles |
| R6 | Shaders are built offline from WGSL. Logic shaders use no floats; no shader uses atomics, barriers, workgroup memory or textures; every loop bound is a constant | nondeterminism, hangs, OOB |
| R7 | Bounds policy `ReadZeroSkipWrite` in naga, plus `robustBufferAccess2` where the device has it (lead ruling, below) | out-of-bounds effects |
| R8 | Input and time enter only as logged events; animation is paint-only | replay drift |
| R9 | A GPU failure is an event, with a ladder: swapchain → device → CPU raster. Fence timeout below the kernel watchdog | silent hangs, dead screens |
| R10 | Replay compares display-list digests, never pixels. Pixels are compared only on the pinned CPU rasteriser | false alarms from GPU float rounding |

## 2. Build system

```mermaid
flowchart LR
    subgraph SRC["Sources"]
        C["C: lib/ui, lib/mod/ui, drivers, systems"]
        W["WGSL: emit · bin · raster"]
        T["pipeline table (C rows)"]
        F["font TTF + generator"]
    end
    subgraph TC["Pinned toolchains (gate)"]
        CL["clang 19 + bullseye sysroot"]
        NG["naga 31 (built from pinned Rust + locked crates)"]
        SV["spirv-val"]
        SC["Vulkan SC stack: pcconvk, emulation ICD, SC layer"]
        VL["Vulkan validation layers (built from Khronos source)"]
    end
    F --> FG["font.c / font.wgsl (generated)"]
    W --> NG --> SPV["SPIR-V"] --> SV
    W --> WA["assembled WGSL (browser)"]
    T --> PT["lib/ui/pipetab: C create-infos + pipeline JSON (one source)"]
    PT --> SC --> PC["pipeline cache (SC CI)"]
    C --> CL --> NAT["native binary (dlopen Vulkan)"]
    C --> CL --> WASM["wasm32 freestanding (c_wasm)"]
    SPV --> NAT
    FG --> NAT
    WA --> WEB["web bundle: wasm + JS drivers + WGSL"]
    WASM --> WEB
    NAT --> TST["tests: lavapipe + VL · SC emulation · goldens"]
    WEB --> TWB["tests: node (wasm = native) · headless Chrome WebGPU"]
```

- **Everything runs through Buck2 and the gate's macros.**
  - The new macros are `c_shader`, `c_pipelines` and `web_bundle`, each with a twin in the gate's
    `buckfiles` check.
  - The existing `c_wasm` already builds freestanding wasm32. The wasm probe of a wave-5 module was
    byte-identical to native.
- **Simple stays Rust-free.** naga is a build tool, compiled offline in a Buck2 action from pinned sources.
- **Shaders:** one WGSL source gives two outputs. SPIR-V goes to Vulkan; the assembled WGSL goes to the
  browser, not naga's rewritten WGSL.
- **No link-time loader:** the renderer `dlopen`s Vulkan. The SC seam is an `#ifdef`; SC and plain Vulkan have
  the same signatures.
- **The window:** X11 through Xwayland works with the pinned sysroot, so nothing needs installing.
  `VK_KHR_display` is supported on this GPU and comes later, for kiosk tills.

**CI matrix (proposed):**

| When | Runs | Approx. time |
|---|---|---|
| Every change, gate grade | C rules and limits, `shaders` judge, cap-fill, CBMC on bounded layout, wasm = native, perf delta (instructions) | minutes |
| Every change, Simple CI on this host | lavapipe + validation layers (core, sync, GPU-AV), "any message fails"; SC emulation through `pcconvk`; C = GPU byte equality; replay digests; headless Chrome WebGPU | minutes |
| Nightly (quiet window) | the real GPU: C = GPU equality, the startup self-test, GPU timestamps, frame p50/p99, worst-case full-capacity frame, an hour-long soak; long fuzz; full sweeps | about 1 h |

Until the farm's worker image has Mesa and the Vulkan layers (owner decision D4), the Vulkan rows run here,
outside the gate's verdict.

## 3. Enforcement

```mermaid
flowchart TB
    subgraph EDIT["Edit (agent loop, < 1 s)"]
        E1["ui check: frame invariants, grouped findings"]
        E2["naga + spirv-val on touched WGSL"]
    end
    subgraph MERGE["Merge (gate grade + Simple CI)"]
        G1["existing judges: symbols (imports, mutable data, RAM), structure, layering, fuzz, sim, oracle replay, perf"]
        G2["new: shaders judge W1–W12"]
        G3["new: Vulkan import rows (only startup may create or allocate)"]
        G4["new: cap-fill tests from one CAP table"]
        G5["new: ui geometry judge + ui-policy.toml"]
        G6["new: CBMC on layout/hit, bounded"]
        G7["new: wasm = native bytes"]
        G8["new: perf-delta + signed budgets + size budgets"]
        S1["Simple: C = GPU equality, sweeps, metamorphic, replay digests, fault injection, focus walk"]
        S2["Simple CI: lavapipe + validation layers, SC emulation"]
    end
    subgraph NIGHT["Nightly"]
        N1["real GPU: equality, self-test, timestamps, worst-case frame, soak"]
        N2["long fuzz, full sweeps"]
        N3["perf report"]
    end
    EDIT --> MERGE --> NIGHT
```

- **The full map is in `ui/enforce-perf.md` §2:** 38 classes, each named by mechanism, place and time.
- **The split follows the owner's leaning.** Product-independent rules go to the gate; product tests stay in
  Simple and are named in the gate-owned `expected-tests.json`, so they cannot be dropped silently.
- **The shaders judge rules (W1–W12):**
  - no atomics, workgroup memory, barriers, subgroups, textures, samplers or derivatives;
  - no float type in the logic SPIR-V;
  - loops only as `for (…; i < CONST; i++)`, with a work budget per invocation;
  - literals only from the generated token tables;
  - bindings and workgroup sizes equal to the generated interface table;
  - SPIR-V checks: version ≤ 1.5, only the `Shader` capability, an opcode deny list, `spirv-val`, and the module
    hash in an append-only shader lock.
- **Defence in depth for Vulkan.** The `symbols` judge restricts which module may import which `vk*` calls.
  The validation layers then confirm usage on every recorded command buffer, which is exhaustive because each is
  recorded once.

## 4. Performance: measured and tracked from the first library

```mermaid
flowchart LR
    W["workloads S1–S6: committed input logs (sha256-bound)"] --> R["runs: instructions (perf stat / callgrind), wall, GPU timestamps"]
    R --> EV["perf.measured events → perf event file"]
    EV --> LK[("lake: Parquet, DuckDB")]
    EV --> J["perf-delta judge: base vs head in one action"]
    B["budgets (gate-owned, owner-signed)"] --> J
    J -->|"> +2 % instructions or any static-memory growth"| FAIL["merge fails"]
    LK --> REP["nightly HTML report: sparklines, noise bands"]
```

| Metric | Gates a merge | Tracked |
|---|---|---|
| Instructions per stage (view, layout, hit, check, display list) per workload | yes: > +2 % + 16, plus an absolute budget | yes |
| Static and device memory totals | yes: exact | yes |
| Native, wasm and SPIR-V sizes | yes: +2 % | yes |
| Event bytes per minute of UI use | yes: +5 % | yes |
| Complexity class (n vs 4n) | yes (existing `perf` judge) | |
| Wall time, lavapipe pass times | no | nightly, noise bands |
| Real GPU: per-pass time, frame p50/p99/max, input-to-present latency, startup | release gate only | nightly |
| Worst-case frame with all caps full | release gate: within the frame budget and ¼ of the fence timeout | nightly |
| Resident memory over a soak | release gate: no growth | nightly |

- **Why instruction counts.** At load 20 on this machine, `perf stat` instruction counts varied by at most 6 in
  29.8 M over 7 runs, and callgrind gave the same count twice. Wall time varied by about 15 %.
- **Initial targets (proposed, to confirm after phase B measures them):** input to present p99 ≤ 33 ms on the
  RX 6700 XT including the group commit; the worst-case full-capacity frame within 16.7 ms on that GPU;
  startup ≤ 1 s with the pipeline cache warm.
- **`ui.presented` carries `cpu_ns` and `gpu_ns`** (lead ruling below), so field frame times are queryable in the
  lake for about 8 bytes a frame.

## 5. Phases

Each task runs in its own worktree on its own branch off `ui/plan` (later off `wave5` or `main`), never in the
wave-5 worktree. Agents run on Opus for design-heavy work and on Sonnet for mechanical work. At most four agents
are shared with the wave-5 lanes, and every Buck2 build runs under the tree lock with `buck2 kill` after.

| Phase | Tasks | Exit check |
|---|---|---|
| **A. Pure core** (starts now) | U1 `lib/ui/{node,build,layout,hit,check}` ported from the Rust reference, fuzzed, CBMC-ready. U2 `lib/ui/{emit,bin,raster,font}`, CPU raster goldens. U3 `lib/ui/pipetab` (C create-infos + pipeline JSON from one table, checked against `hello_sc`'s hand-written JSON). P0 perf records for U1/U2 from the first commit | C = Rust reference = GPU prototype, byte for byte, over the sweep and 1,000 fuzz scenes; cap-fill tests at cap and cap + 1; instruction baselines recorded |
| **G. Gate tooling** (in parallel, gate lead) | Pins for naga, spirv-tools, Vulkan validation layers (from source), the SC bundle and CBMC. `c_shader`, `c_pipelines`, `web_bundle`. Judges: `shaders`, Vulkan import rows, cap-fill generator, `perf-delta` | each rule has a canary that fails |
| **B. Renderer** | U4 `lib/io/vkdev` + `lib/io/surface` (X11), U5 `lib/drv/display` + `lib/drv/input` on the driver loop. Fault-injection table for every VkResult, startup self-test with golden hashes | lavapipe + validation layers clean; SC emulation clean; C = GPU equality on lavapipe, then on the real GPU; first on-screen frame; phase-B measurements |
| **C. Events** | U6 `lib/mod/ui` catalog + `table` + `pointer` + `health`. U7 `systems/demo_till` + `apps/uidemo` with a Money stand-in. Replay test (log → frames → digests) | replay digests equal; a tap commits 2 groups; **owner checkpoint: measured bytes and syncs per day, node deltas vs option (d)** |
| **D. Wasm** | U8 `c_wasm` of the host core + UI modules; node test wasm = native. U9 JS drivers in one Worker: WebGPU (same WGSL), input, OPFS storage, clock. Headless Chrome on SwiftShader in CI, real-GPU Chrome nightly | same input log gives the same digests in native, node and Chrome |
| **E. Tracking** | perf catalog, workloads S1–S6, `perfreport` HTML, nightly real-GPU job, the soak | the report shows every metric of §4 with history |
| **F. Product** | text (one atlas per size, proportional font with integer advances, top-down wrap), scroll containers, accessibility export, focus order, `VK_KHR_display` kiosk mode; a real till linked to Money once links between machines exist | per feature |

Phase A, phase G and the first part of U4 (the Vulkan harness against the fixed display-list format) do not wait
for wave 5. Phase C waits for the UI catalog's dependencies on the clock driver after P720/P751 settle.

## 6. Decisions

**Lead rulings (mine, can be overturned):**
- UR1 bounds policy `ReadZeroSkipWrite`: an out-of-bounds read gives zero and a write is dropped, which is more
  predictable than `Restrict`'s clamping. Indices are also checked in the source; the policy is the second line.
- UR2 `ui.presented` carries `cpu_ns` and `gpu_ns` (storage is cheaper than blind spots).
- UR3 the Vulkan validation layers are built from the Khronos sources, the same trust model as the SC stack,
  rather than downloading the 288 MB LunarG SDK.
- UR4 the POS demo is its own system (`till`) in its own application (`apps/uidemo`). Front gets a `ui`
  subsystem later, for its own admin screens.

**For the owner:**

| # | Question | Recommendation |
|---|---|---|
| D1 | Data path after the phase-C measurement: node deltas (10–18 MB/day estimated) or option (d), which stores input and digests only (about 6 MB/day) but rebuilds the table inside the driver, against ruling BV1 | node deltas unless the measurement is far above the estimate |
| D2 | Every UI step waits for a group commit: 2 fsyncs per tap (about 5 ms here; unmeasured on eMMC/SD), up to 120 fsyncs/s during a drag | accept; coalesce pointer moves per frame; measure on the target device in phase B |
| D3 | The display needs a monotonic reading for paint animation and pacing; rulings BI/BQ allow one clock reader with 1-second wakes | a display-only monotonic reading that never enters module logic, stamped into `ui.presented` |
| D4 | Mesa lavapipe + Vulkan layers + the SC stack in the farm's worker image, so the Vulkan checks are part of the gate verdict | yes, after phase B proves the set |
| D5 | Exclusive CPU cores for wall-clock runs need root (`Delegate=cpuset` or `isolcpus`) | optional; instruction counts carry the merge gate without it |
| D6 | The gate work order: the G-phase items queue behind the current gate plan | the gate lead decides; phase A does not need them |

**Coordination:**
- **The wave-5 lead** must accept `lib/ui` as a library family and add the UI lines to `tools/evscopes.toml`.
  Until then the limits check flags every new file.
- **The gate session** must queue the G-phase items.
- **Nothing in `lib/drv/loop`, `lib/drv/clock` or `lib/rt` changes for the UI.**

## 7. Risks

1. Fsync latency per UI step on slower storage (D2).
2. Storage per day if dragging is common (D1).
3. Vulkan code under the 20-line, 4-parameter limits. The generated create-info table is what makes it
   realistic; `lib/io` is exempt today, but the goal is to bring it under the limits.
4. Collisions with wave 5 in flight: the scope file, the BUCK form, the loop and clock changes up to P751, and
   file format 2.
5. Text quality: monospace ASCII at first. Shaping and bidirectional text are out of scope by design.
6. A GPU fault takes the desktop down. Real-GPU runs come only after lavapipe and a timeout, in the quiet window.
