# UI plan: C on Vulkan under Vulkan SC rules, with a wasm/WebGPU build

*2026-12-06 · revision 2, after the independent review in `ui/review-1.md` · status: plan for owner review ·
branch `ui/plan`, based on `wave5` at 838159d6*

## Owner decisions so far

- "We do not care for certification we do care for the reliability though we will be running on commodity
  hardware, the goal is to remove as many classes of problems as we can before we even start the program once."
- "I approve the direction of design and the use of the real GPU. Let's use the Simple repo for the code."
  Approved: C on plain Vulkan 1.2 under Vulkan SC's rules; view, layout, hit testing and frame checks are C pure
  code on the CPU; the GPU only turns a display list into pixels.
- "Wasm build is also going to be needed. Performance must be measured and tracked."

The background documents are in `plan/ui/`:

| File | What it holds |
|---|---|
| `options.md` | the options compared |
| `principles.md` | Simple's rules carried into UI |
| `c-ui-libraries.md` | the C/C++ library survey |
| `vulkan-sc.md` | Vulkan SC and the defect-class table |
| `simple-fit.md` (rev 2) | placement, frame path, catalog, ladder, wasm port model |
| `build.md` (rev 2) | toolchains, shaders, the pipeline table, wasm, CI |
| `enforce-perf.md` (rev 2) | 46 defect classes mapped to checks, the merge check, performance tracking |
| `review-1.md` | the review this revision answers (5 blockers, 12 majors) |

Prototypes outside the repo, in `/data/simple-ui`:
- `shaders/`: the WGSL library with a Rust reference, byte-equal over 201 widths and 1,000 fuzz scenes;
- `vksc/`: the Khronos Vulkan SC stack built from source; `hello_sc` passes on lavapipe and on the real GPU;
- `plan/probes*`: the probes behind the build and enforcement plans.

## Short answer

- **The screen is state.**
  - A view writes a fixed-capacity node table as delta events.
  - A pure paint module lays it out on an integer grid, top-down and parent-first, so there are no cycles.
  - It writes the display list as delta events into fixed primitive slots. The display list is stored, so
    replay knows exactly what was sent to the screen.
- **The display driver only does I/O.** It uploads the changed slots, runs one fixed GPU program (bin + raster)
  and presents. A failed GPU falls back to a CPU rasteriser over the same stored display list.
- **Input is decided by a pure handler** against the hit rows of the frame the user saw.
- **Everything on the GPU is created at startup** from one generated table: no runtime shader compilation, no
  freeing, command buffers recorded once.
- **The browser build** runs the same C as freestanding wasm32, with a small JS driver for WebGPU, input and OPFS.
- **Enforcement:**
  - In the gate: new judges and rules.
  - In Simple: tests, plus a mandatory merge script `tools/ui-check.sh` until Simple is registered in the gate.
- **Performance:** merges are gated on deterministic counts (instructions, syncs per tap, bytes, sizes, memory);
  wall-clock and GPU times are tracked nightly.

## 1. Architecture

### 1.1 Runtime

```mermaid
flowchart LR
    subgraph DRV["Driver lib/drv/display (I/O only)"]
        IN["input half: OS events → ui.input / ui.text<br/>stamped with the last presented frame"]
        OUT["display half: upload dirty slots → GPU bin + raster → present<br/>out-of-service scene when the host stops"]
    end
    subgraph CORE["Host core"]
        SEQ["sequencer + raw event file"]
        SEL[("selectors: ui.table · ui.dlist · ui.interact · till.bill · till.menu")]
    end
    subgraph TILL["System till: pure modules"]
        PTR["ui.pointer (handler)<br/>hit rows → ui.press / ui.activate / ui.stale ..."]
        VIEW["screen.view<br/>on ui.vsync: ui.nodes / ui.strings deltas → ui.table_set"]
        PAINT["ui.paint<br/>on ui.table_set: C layout + C emit → ui.prims / ui.hits deltas → ui.show"]
        BILL["bill.lines · bill.pay"]
    end
    LIB["lib/ui: layout · emit · hit · check · text · CPU raster"]
    IN -->|"ui.input, ui.text, ui.vsync"| SEQ
    SEQ <--> TILL
    TILL --> SEL
    SEQ -->|"ui.show (outlet)"| OUT
    OUT -->|"ui.presented (digest of what it uploaded)"| SEQ
    OUT -. "full upload: reads ui.dlist (D1 reader)" .-> SEL
    IN -. "timings → ui.timing (recorded-only)" .-> SEQ
    PTR -.-> LIB
    PAINT -.-> LIB
    OUT -. "CPU path" .-> LIB
```

### 1.2 A tap, end to end

```mermaid
sequenceDiagram
    participant D as display driver
    participant H as host core
    participant P as ui.pointer
    participant B as bill.lines
    participant V as screen.view
    participant A as ui.paint
    D->>H: ui.input {frame = last presented, tap at x,y}
    H->>P: handler hit-tests ui.dlist hit rows (epoch check)
    P->>H: ui.activate(key "product 17")
    H->>B: ui.activate
    B->>H: bill.line_added
    Note over H: group commit, then the outlet ui.frame_wanted
    D->>H: ui.vsync (next refresh)
    H->>V: ui.vsync: diff state vs ui.table
    V->>H: ui.nodes, ui.strings, ui.table_set
    H->>A: ui.table_set: layout + emit, diff vs ui.dlist
    A->>H: ui.prims, ui.hits, ui.show {frame, digest}
    Note over H: group commit before the outlet leaves
    H->>D: ui.show
    D->>D: upload dirty slots, bin + raster, present
    D->>H: ui.presented {frame, digest it computed} (may wait for the next group)
```

**Placement.** The demo till is its own system `till` in its own application `apps/uidemo`:
- **subsystem `ui`:** the generic `ui.paint` and `ui.pointer`;
- **subsystem `screen`:** `view`, `nav` and `clock`;
- **subsystem `bill`:** `lines` and `pay`;
- **shared fold-only instances:** `ui.table`, `ui.dlist`, `ui.interact`, `till.bill`, `till.menu`.

Why not inside Money or Front: Money is at its cap of 5 subsystems, and a tap across systems costs more groups.
Front gets a `ui` subsystem later, for its own admin screens. The tree, with line estimates, is in
`simple-fit.md` §3.

### 1.3 Rules every UI change follows

| # | Rule | Removes |
|---|---|---|
| R1 | Nodes are stored parent-first. A violation marks the subtree invalid and never hangs | layout cycles |
| R2 | Sizes flow top-down only. Overflow is clipped or marked, never measured upward | relayout loops |
| R3 | Integer pixels in layout, hit, check and binning; canonical digests (CRC-32C per node) | divergence across devices |
| R4 | Every capacity is a named constant, tested at cap and at cap + 1 | runtime exhaustion |
| R5 | Every Vulkan object is created at startup from one generated table. Nothing is freed until shutdown, and command buffers are recorded once | allocation failure, leaks, runtime compiles |
| R6 | Shipped shaders are bin + raster only, built offline from WGSL. No atomics, barriers, workgroup memory or textures; constant loop bounds; source clamps on every index | nondeterminism, hangs, OOB |
| R7 | Bounds policy `ReadZeroSkipWrite` plus `robustBufferAccess2` where present | out-of-bounds effects |
| R8 | Input and time enter only as logged events. Animation is paint-only, so geometry and hit tests never depend on time | replay drift |
| R9 | A GPU failure is an event. The ladder: re-seal + full upload → `ui.fault` + retry in a tick step → CPU path after 3 failures. Waits settle at `rt.started` and at a deadline | silent hangs |
| R10 | Replay compares the stored display list and its digests, never pixels | false alarms from GPU float rounding |
| R11 | When the host stops, the driver shows a constant out-of-service scene; taps are dropped and counted | a frozen screen showing a stale bill |
| R12 | Text is UTF-8. Invalid sequences become U+FFFD (maximal subpart). The atlas covers Latin and Cyrillic; OS keyboard layouts deliver UTF-8 and the module decides | broken text input or display |
| R13 | One `ui.input` batch per presented frame, at most 8 activations acted on (the rest get one refusal record), one emitting call per delta kind per step; step bounds pinned in tests (largest: `ui.vsync`, 1,475,352 B) | step overflow, two frames in one step |

### 1.4 Rulings (lead; the first two need confirmation)

- **UR5, the display list is stored and the driver does not render application state.**
  - Emit runs in C in `ui.paint`, and the display list is folded from stored `ui.prims` deltas.
  - The driver uploads bytes and runs a fixed rasteriser; nothing it computes is read by any module.
  - The argument against BV1 ("a driver that renders") is in `simple-fit.md` §R.2. **Needs confirmation by the
    wave-5 lead and the owner.**
- **UR9, timings are recorded-only.** The driver's input half (OS event stamps) and display half (a monotonic
  port) write only `ui.timing`, which no module subscribes to. This is the BI2 list entry in `simple-fit.md`
  §R.3, **for the wave-5 lead to rule on**.
- **UR6 (refined), frames are paced by the display.** The driver answers `ui.frame_wanted` at the next refresh
  with `ui.vsync`. The view writes the table delta on `ui.vsync`, and `ui.paint` paints on the view's
  `ui.table_set`. A handler does not see its own step's deltas (runtime.md:4228), so painting on `ui.vsync`
  itself would miss them.
- **UR7, the pointer's handler decides.** It emits decision records; folds only fold, and the fold of `ui.input`
  records only that the batch was seen (AE1).
- **UR8 (refined), delta emitters.** A full table needs 7 `ui.nodes` events, so instead of "most = 1" the rule
  is one emitting call per step per delta kind.
- **UR1–UR4 stand:**
  - UR1: `ReadZeroSkipWrite`.
  - UR2 (revised by UR9): no timings in `ui.presented`.
  - UR3: Vulkan layers built from Khronos source.
  - UR4: Till is its own system.

## 2. Build system

```mermaid
flowchart LR
    subgraph SRC["Sources"]
        C["C: lib/ui, lib/mod/ui, lib/drv/display, systems/till"]
        W["WGSL: bin + raster (shipped); layout/emit/hit/check (test-only)"]
        T["pipeline table (C rows)"]
        F["DejaVu Sans Mono → Latin + Cyrillic atlas generator"]
        J["JS drivers ≤ 1,200 lines"]
    end
    subgraph TC["Pinned in the gate"]
        CL["clang 19 + bullseye sysroot (+ libvulkan, headers)"]
        NG["naga 31 (offline Rust build in a Buck2 action)"]
        KB["Khronos source bundle: loader, validation layers, SPIRV-Tools, SC stack, json_gen"]
        SH["mbedtls:sha256 target (for wasm)"]
    end
    W --> NG --> SPV["SPIR-V (ReadZeroSkipWrite) → spirv-val"]
    W --> AW["assembled WGSL for the browser"]
    T --> PT["lib/ui/pipetab: C create-infos + pipeline JSON"] --> PC["pcconvk → pipeline cache (SC CI)"]
    F --> FG["font.c / font.wgsl"]
    C --> CL --> NAT["native: links libvulkan.so.1"]
    C --> CL --> WASM["c_wasm: one module, imports only simple_port (file, clock, random)"]
    SH --> WASM
    WASM --> WEB["web_bundle: wasm + JS + WGSL"]
    J --> WEB
    AW --> WEB
    SPV --> NAT
    FG --> NAT
    NAT --> T1["lavapipe + validation (any message fails) · SC emulation · C = GPU · goldens"]
    WEB --> T2["node: wasm = native bytes · headless Chrome: OPFS log + digests = native"]
```

- **Simple keeps building only through Buck2 and the gate's macros.**
  - New macros: `c_shader`, `c_pipelines`, `web_bundle`.
  - New sysroot members: `vulkan` in `system_libs`, like `X11`.
- **N2 becomes possible.** Vulkan is linked, not `dlopen`ed: the pinned sysroot has `libvulkan.so.1`, and a probe
  with the pinned clang and lld ran. So the existing `symbols` judge can restrict which module calls which `vk*`
  function.
- **Vulkan structs** live in the driver struct inside the root's static block. A local
  `VkPhysicalDeviceProperties2` breaks the 512-byte frame limit.
- **Wasm:**
  - 179 of 183 runtime sources already compile freestanding.
  - **Blockers, with their owners:**
    - mbedTLS: the gate adds an `mbedtls:sha256` target;
    - two `evinbox` lines that narrow 64 to 32 bits: the wave-5 lead;
    - the POSIX root files: the UI work writes a web root.
  - **The port model:** one module that exports `web_open`, `web_push` and `web_turn`, and imports one
    synchronous module `simple_port`.
  - **Storage:** OPFS sync access handles in a dedicated Worker. Measured `flush`: 3.9–4.6 ms, against 4.74 ms
    for `fdatasync`.
  - **Durability:** `persist()` does not exist in a Worker, so the browser log counts as durable only once the
    server holds it. There are no blobs in the first browser target.
- **The window:**
  - Desktop phase: a fixed-size X11 window from the sysroot.
  - Tills: full screen at a designed size, later through `VK_KHR_display`, which this GPU supports.
  - A resize goes through ladder rung 1.

## 3. Enforcement

```mermaid
flowchart TB
    subgraph EDIT["Edit (< 1 s)"]
        E1["ui check: frame invariants, grouped findings"]
        E2["naga + spirv-val on touched WGSL"]
    end
    subgraph MERGE["Every UI merge"]
        W5["tools/wave5-check.sh (existing)"]
        UC["tools/ui-check.sh — 10 steps, all must pass, ~13 min:<br/>pins · shader lint · test ids · clock rows · lavapipe + validation · C = GPU ·<br/>SC emulation · wasm = native · JS drivers in Chrome · perf delta"]
        VF["verify_w5.sh: whole tree, release + san, greps both pass lines"]
        W5 --> UC --> VF
    end
    subgraph GATE["Gate, once Simple is registered"]
        GJ["existing judges + shaders W1–W14 + Vulkan symbols rows + cap-fill + ui geometry + CBMC + wasm = native + perf-delta"]
    end
    subgraph NIGHT["Nightly (quiet window)"]
        N1["real GPU: C = GPU, self-test, timestamps, worst-case frame, soak"]
        N2["Chrome on the real GPU · target device fsync · long fuzz · sweeps · report"]
    end
    subgraph REL["Release"]
        R1["tools/ui-release.sh checklist"]
    end
    EDIT --> MERGE --> NIGHT --> REL
    MERGE -. "each step moves when the gate has it and a planted defect fails both" .-> GATE
```

- **Coverage:** the map has 46 defect classes, each with a mechanism, a place and a time (`enforce-perf.md` §2).
- **Nothing is advisory.** A step that cannot run fails the merge.
- **The gate side:** product-independent rules go to the gate; product tests stay in Simple and are listed in the
  gate-owned `expected-tests.json`.
- **The shaders judge (W1–W14):**
  - no atomics, barriers, workgroup memory, subgroups, textures or derivatives;
  - no float in logic SPIR-V;
  - constant loop bounds and a work budget per invocation;
  - literals only from generated tables;
  - an interface equal to the generated table;
  - SPIR-V capabilities limited to `Shader`, plus `spirv-val`;
  - a shader lock;
  - W13: shipped shaders are bin + raster only;
  - W14: explicit source clamps, because Chrome clamps where naga zeroes.

## 4. Performance

```mermaid
flowchart LR
    S["workloads S1–S6 (committed input logs)"] --> B["base + head built and run in one action, pinned inputs, one core"]
    B --> C1["instructions per stage · syncs and groups per tap (simfs) · bytes per tap · sizes · memory"]
    C1 --> J["perf-delta vs budgets"] -->|"> +2 % instructions, any sync or memory growth, > +5 % bytes"| F["merge fails"]
    C1 --> EV["perf.measured events → perf file → lake"]
    NG["nightly: real-GPU pass times, frame p50/p99, input → present, worst-case GPU and CPU frames, wasm in node, WebGPU in Chrome, target-device fsync"] --> EV
    EV --> R["HTML report with noise bands"]
```

| Metric | Merge | Nightly / release |
|---|---|---|
| Instructions per stage per workload | gated: +2 % + 16, and an absolute budget | tracked |
| Syncs and groups per tap and per UI minute (simfs, deterministic) | gated: any growth | tracked |
| Event bytes per tap and per minute | gated: +5 % | tracked |
| Static and device memory; native, wasm and SPIR-V sizes | gated: exact / +2 % | tracked |
| Real-GPU pass times, frame p50/p99/max, input to present | — | tracked, release checklist |
| Worst-case frame with every cap full: GPU and CPU (last rung, proposed ≤ 100 ms on the target) | — | release checklist |
| Target-device fsync latency (eMMC / SD / USB SSD) | — | tracked |
| wasm under node, WebGPU in headless Chrome | — | tracked |

Estimated cost of the stored design, to be replaced by measured figures in phase C:
- **Per tap:** 3,224 bytes, 3 groups, 6 fsyncs.
- **Per frame:** 1 group, 2 fsyncs, about 5.2 ms here.
- **A demo day:** 21–36 MB and about 46,000 fsyncs. About 40 % of the bytes are the stored display list.
- **A 60 Hz drag all day:** 5.6 GB and 120 fsyncs/s.

## 5. Phases

Each task gets its own worktree and branch, never the wave-5 worktree.
- **Agents:** Opus for design-heavy work, Sonnet for mechanical work. At most four agents, shared with the wave-5
  lanes.
- **Buck2 builds:** under the tree lock, with `buck2 kill` after.
- **Merges:** wave5-check, then ui-check, then verify.

| Phase | Tasks | Exit check |
|---|---|---|
| **A. Pure core** (now) | U1 `lib/ui/{node,build,layout,hit,check,text}` ported from the Rust reference, fuzzed. U2 `lib/ui/{emit,bin,raster,font}` with Latin + Cyrillic. U3 `lib/ui/pipetab`. Perf records from the first commit | C = Rust reference = GPU prototype over the sweep and 1,000 fuzz scenes; cap and cap + 1 tests; UTF-8 fuzz; instruction baselines |
| **G. Gate** (in parallel, gate lead) | Pins: naga, the Khronos bundle, CBMC, `mbedtls:sha256`, `vulkan` in `system_libs`. Macros `c_shader`, `c_pipelines`, `web_bundle`. Judges: shaders, Vulkan symbols rows, cap-fill, perf-delta. Pin move in Simple (BR1, lead) | a planted defect fails each rule |
| **B. Renderer** | U4 `lib/io/vkdev` (generated create-infos, SC seam), U5 `lib/drv/display` (input + display halves, out-of-service scene), fault injection for every VkResult, startup self-test; `tools/ui-check.sh` | lavapipe + validation clean; SC emulation clean; C = GPU (bin) on lavapipe, then the real GPU; first on-screen frame; measured frame and latency |
| **C. Events** | U6 `lib/mod/ui` catalog + `paint`, `pointer`, `table`, `dlist`, `interact`. U7 `systems/till` + `apps/uidemo` with a Money stand-in. Replay test; step bounds pinned | replay equal; ladder tests (V1/BI4); **owner checkpoint: measured bytes and fsyncs per tap and per day (D1, D2)** after file format 2 is decided |
| **D. Wasm** | U8 web root + `c_wasm` of the core and UI modules. U9 JS driver (WebGPU bin + raster, input, OPFS, clock) | the same input log gives the same OPFS log and digests in native, node and Chrome |
| **E. Tracking** | perf catalog, workloads S1–S6, report, nightly real-GPU and target-device jobs, `tools/ui-release.sh` | every metric in §4 has history |
| **F. Product** | text sizes and proportional advances with top-down wrap, scroll containers, accessibility export, focus order, `VK_KHR_display` kiosk, a real till linked to Money once links exist | per feature |

**What starts now:** phases A and G, and the Vulkan harness part of U4, do not wait for wave 5. Phase C waits for
the clock work (P720/P751), the BV1 and BI2 confirmations, and the wave-5 lead's `lib/ui` scope lines.

## 6. Open questions

**For the owner:**

| # | Question | Recommendation |
|---|---|---|
| D0 | Confirm UR5: storing the display list and having the driver upload it and run a fixed rasteriser is not "a driver that renders" (BV1) | confirm |
| D1 | Storage budget for UI. Estimated 21–36 MB per demo day; 40 % is the stored display list | accept until measured in phase C |
| D2 | Fsync budget. About 6 per tap, about 46,000 on a busy day, against the 16,164 idle target | accept until measured on a target device (D8) |
| D4 | Mesa lavapipe, the Vulkan layers and the SC stack in the farm's worker image, so the Vulkan checks enter the gate verdict | yes, after phase B |
| D5 | Exclusive CPU cores for wall-clock runs (root) | optional |
| D6 | The gate work order for phase G | the gate lead decides |
| D7 | Unattended nightly real-GPU runs (a fault takes the desktop down) | yes, in a fixed quiet window, lavapipe first |
| D8 | A target device for fsync and frame measurements (a Pi 5 with eMMC/SD, or the till hardware you intend) | needed before D1 and D2 are final |

**For the wave-5 lead:** confirm UR5 (BV1) and rule on UR9 (the BI2 list). Also:
- the `lib/ui` family and its scope lines;
- the `evinbox` narrowing fix;
- evcat's switch to `mbedtls:sha256`;
- the gate pin move.

**For the gate session:** the phase-G items.

**Not changed for the UI:** `lib/drv/loop`, `lib/drv/clock` and `lib/rt` (only the two fixes above, through the
wave-5 lead).

## 7. Risks

1. Fsync latency per frame on slow storage (D2, D8).
2. Storage per day when dragging is common (D1).
3. BI4's wait cost: one wake per burst is about 2,600 tick groups a day; the alternative is waiting only on
   ladder requests.
4. Vulkan code under the 20-line and 4-parameter limits. The generated create-info table is what makes it
   realistic.
5. Collisions with wave 5: the scope file, the gate pin, the clock work up to P751, file format 2.
6. Browser durability: OPFS can be evicted, so the server copy is the durable one.
7. A GPU fault takes the desktop down: lavapipe first, timeouts, the quiet window.
