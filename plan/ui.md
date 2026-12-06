# UI plan: C on Vulkan under Vulkan SC rules, with a wasm/WebGPU build

*2026-12-06 · revision 3, after the independent reviews in `ui/review-1.md` and `ui/review-2.md` · status: plan for owner review ·
branch `ui-plan`, based on `wave5` at 838159d6*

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
| `simple-fit.md` (rev 3) | placement, frame path, catalog, ladder, wasm port model |
| `build.md` (rev 3) | toolchains, shaders, the pipeline table, wasm, CI |
| `enforce-perf.md` (rev 3) | 49 defect classes mapped to checks, the merge check, performance tracking |
| `review-1.md`, `review-2.md` | the reviews; round 2 found 1 blocker and 10 majors, answered here |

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
        IN["input half: one discrete OS event per ui.input<br/>(text as UTF-8 sequences inside it), stamped with the oldest frame on screen"]
        OUT["display half: upload dirty slots → GPU bin + raster → present<br/>baked out-of-service list when the root reports the host stopped"]
    end
    subgraph CORE["Host core"]
        SEQ["sequencer + raw event file"]
        SEL[("shared: ui.table · ui.interact · till.bill · till.menu<br/>paint's own: ui.dlist")]
    end
    subgraph TILL["System till: pure modules"]
        PTR["ui.pointer (handler)<br/>hit rows → ui.press / ui.activate / ui.stale ..."]
        VIEW["screen.view<br/>on ui.vsync: ui.nodes / ui.strings deltas → ui.table_set"]
        PAINT["ui.paint<br/>on ui.table_set: C layout + C emit → ui.prims / ui.hits deltas → ui.show"]
        BILL["bill.lines · bill.pay"]
    end
    LIB["lib/ui: layout · emit · hit · check · text · CPU raster"]
    IN -->|"ui.input, ui.vsync"| SEQ
    SEQ <--> TILL
    TILL --> SEL
    SEQ -->|"ui.show (outlet)"| OUT
    OUT -->|"ui.presented (digest of what it uploaded)"| SEQ
    OUT -. "full upload: reads ui.dlist (D1 reader)" .-> SEL
    IN -. "timings → ui.timing (recorded-only)" .-> SEQ
    OUT -. "re-seals, fence deadline → ui.device (recorded-only)" .-> SEQ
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
    D->>H: ui.input {press at x,y, frame_oldest}
    D->>H: ui.input {release at x,y, frame_oldest}
    H->>P: handler hit-tests ui.dlist hit rows (region epoch: any hit-row change)
    P->>H: ui.activate(key "product 17")
    H->>B: ui.activate
    B->>H: bill.line_added
    B->>H: ui.frame_wanted (outlet)
    D->>H: ui.vsync (same refresh, same group as the inputs)
    H->>V: ui.vsync: diff state vs ui.table
    V->>H: ui.nodes, ui.strings, ui.table_set
    H->>A: ui.table_set: layout + emit, diff vs ui.dlist
    A->>H: ui.prims, ui.hits, ui.show {frame, digest}
    Note over H: group commit before the outlet leaves (group 1)
    H->>D: ui.show
    D->>D: upload dirty slots, bin + raster, present
    D->>H: ui.presented {frame, digest it computed} → paint: ui.shown (groups 2–3 with wait ticks)
```

**Placement.** The demo till is its own system `till` in its own application `apps/uidemo`:
- **subsystem `ui`:** the generic `ui.paint` and `ui.pointer`;
- **subsystem `screen`:** `view`, `nav` and `clock`;
- **subsystem `bill`:** `lines` and `pay`;
- **shared fold-only instances:** `ui.table`, `ui.interact`, `till.bill`, `till.menu`;
- **`ui.dlist`** is `ui.paint`'s own selector.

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
| R9 | A GPU failure is an event. The driver re-seals on a fixed `VkResult` list, at most 3 in a row, each recorded as `ui.device`. `ui.paint` decides the rest: `ui.fault` and a full show in a tick step, then the CPU path. Each answer is checked against its own frame's digest in a ring of unanswered frames (capacity = frames in flight), so lagging answers never fault. The deadline counts only silence (seconds left, reset by any answer), so a long drag never faults. While the display is failed, every input is refused | silent hangs, false faults, decisions against a frozen screen |
| R10 | Replay compares the stored display list and its digests, never pixels | false alarms from GPU float rounding |
| R11 | When the root reports the host stopped (its own state), the driver shows a display list baked at build time. On `FULL`/`LOW_SPACE` it holds input and reads no more from the OS; held input enters later stamped `frame_oldest = 0` and is refused as stale (D22) | a frozen screen showing a stale bill; acting on taps the user made blind |
| R12 | Text is UTF-8, carried as one sequence per `ui.input` record in OS order with keys. The module decodes; invalid sequences become U+FFFD (maximal subpart). The atlas covers Latin, Latin-1, Cyrillic, €, №, … and U+FFFD (295 glyphs, 23,896 B, also „ “ – —) | broken or reordered text |
| R13 | One discrete input per `ui.input` step (up to 32 per refresh, inbox 40 entries); at most one `ui.show` per step; paint's `rt.started` only settles waits; step bounds pinned in tests (largest: `rt.started`, 1,475,528 B, 8.8 % of the cap) | double payments, lost updates, two frames with one number |

### 1.4 Rulings (lead; UR5 and UR16 need confirmation)

| Id | Ruling |
|---|---|
| UR5 | The display list is stored: emit runs in C in `ui.paint`, and `ui.dlist` folds the stored `ui.prims` deltas. The driver decides nothing; its ten behaviours are in `simple-fit.md` §R.2. **For the wave-5 lead and the owner (BV1)** |
| UR16 | Clock readers, the BI2 list: display monotonic port, OS input stamps, fence deadline, GPU timestamps, browser JS clocks. They write only recorded-only kinds (`ui.timing`; the fence deadline's outcome goes to `ui.device`) (`simple-fit.md` §R.3). **For the wave-5 lead.** Before both rulings, only the pure libraries and an offscreen harness are built |
| UR6 | Frames are paced by the display: `ui.frame_wanted` → `ui.vsync` at the next refresh → the view writes table deltas, ending with `ui.table_set` → `ui.paint` handles `ui.table_set`. "Y's handler sees X folded but none of X's children" (runtime.md:4208-4209), so paint cannot run on `ui.vsync`. One writer of table deltas per step |
| UR7 | `ui.pointer`'s handler decides and emits decision records. The fold of `ui.input` records only that it was seen (AE1) |
| UR8 | One emitting call per delta kind per step (a full table is 7 `ui.nodes`) |
| UR10 | One discrete input per `ui.input` event; the driver frames the stream. Tests: two pays in one refresh give one sale; "+1" twice gives +2 |
| UR11 | Text goes inside `ui.input` as UTF-8 sequences; there is no `ui.text` |
| UR12 | At `rt.started`, paint only settles its waits and marks the next show full |
| UR13 | The region epoch moves on any hit-row change (rect, clip, key, flags, visibility); a batch carries the oldest frame that may be on screen |
| UR14 | No periodic wake (BQ3). The ladder deadline counts silence only. A tick that finds a wait open posts the next wake. While the display is failed, inputs are refused |
| UR15 | The driver decides nothing: host state comes from the root, the out-of-service list is baked data, re-seals are recorded and capped, held input follows D22 |
| UR1–4 | `ReadZeroSkipWrite`; no timings in `ui.presented`; Vulkan layers from Khronos source; Till is its own system |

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
    T --> PT["lib/io/vkdev/pipetab: C create-infos + pipeline JSON"] --> PC["pcconvk → pipeline cache (SC CI)"]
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
  - **Durability:** `persist()` does not exist in a Worker and OPFS can be evicted or cleared, so the browser
    build is a test and demo target only (D9) until links and server acknowledgement exist. No blobs in it.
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
        UC["tools/ui-check.sh, phase-staged (A: 5 steps ~3 min … D: 12 steps ~14 min), all must pass:<br/>pins · test ids · symbols · shader lint · lavapipe + validation · C = GPU ·<br/>SC emulation · step bounds · wasm = native · Chromium replay · perf delta"]
        VF["verify_w5.sh: whole tree, release + san, greps both pass lines (k of k for the phase)"]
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

- **Coverage:** the map has 49 defect classes, each with a mechanism, a place and a time (`enforce-perf.md` §2).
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

Estimated cost of the stored design (`simple-fit.md` §2.6), to be replaced by measured figures in phase C:
- **Per tap:** 3,208 bytes, 3 groups, 6 fsyncs (about 15.6 ms here).
- **Per frame:** 1 group and 2 fsyncs. A refresh's input steps share the vsync step's group.
- **A demo day:** 21–35 MB, about 22,760 groups and about 45,520 fsyncs. About 40 % of the bytes are the stored
  display list.
- **A 60 Hz drag for the whole 12-hour model day:** 2.8 GB and 120 fsyncs/s.

## 5. Phases and tasks

Integration happens on branch `ui`, cut from `wave5` (the plan itself is on `ui-plan`). The UI lead (this session) merges lanes into it and merges
`wave5` into it, never rebasing. All UI directories are new. The only shared file is `tools/evscopes.toml`: its
`lib/ui` lines are added on `ui` for the wave-5 lead to accept, and they put `lib/io/vkdev` under the checked
limits.

Every UI merge runs, in order:
1. `tools/wave5-check.sh`;
2. `verify_w5.sh`, unchanged: it builds and tests the whole tree in release and san;
3. `tools/ui-check.sh`, phase-staged (phase A 5 steps, phase D 12). It reads verify's results; a step that
   cannot run fails;
4. the UI lead's routine `tools/ui-merge.sh`: steps 2–3 run on a `ui-candidate` branch (because `verify_w5.sh`
   pushes as soon as it passes), and `ui` is fast-forwarded only after both pass lines are found.

Agents run on Opus or Sonnet, at most four, shared with wave 5. Buck2 builds run under the tree lock, with
`buck2 kill` after.

| Task | What | Waits for | Exit check |
|---|---|---|---|
| U1 | `lib/ui/{node,build,layout,hit,check,text,digest}` in C, fuzzed | the `ui` branch and its scope lines | equal to the Rust reference on ASCII scenes over the sweep and 1,000 fuzz scenes; cap and cap + 1; UTF-8 fuzz; instruction baselines |
| U2 | `lib/ui/{emit,bin,raster,font}`, the 295-glyph atlas (23,896 B), CPU goldens | U1 (the atlas and goldens can start at once) | goldens for Latin-1, Cyrillic, €, №, … and U+FFFD; atlas sha256 |
| U3 | `lib/io/vkdev` with `pipetab`; offscreen harness on lavapipe (no events, no clock, no root reader) | outside Buck2 at first: the plain validation layers built from Khronos source; inside Buck2, the gate phase-B items. C = GPU needs U2; the real-GPU run needs the owner's go | validation layers and SC emulation clean; C = GPU (bin); `pipetab` JSON = `json_gen`; one run on the real GPU |
| — | **Rulings: BV1 (UR5) and BI2 (UR16)** | the wave-5 lead and the owner | |
| U4 | `lib/mod/ui/*` on `evtest_kit`; pinned bounds; UR10–UR14 tests | U1, U2, the rulings | two pays → one sale; stale key refused; long drag no fault |
| U5 | `lib/drv/display`, both halves, with the clock and dlist readers, plus a hostsim fake | U3, U4, the rulings, P751 | driver tests (baked scene, root state, D22, re-seal cap, pacing) |
| U6 | `systems/till` + `apps/uidemo` with the Money stand-in | U4, U5 | replay equal; first on-screen frame on the real GPU |
| U7 | (phase D) web root + `c_wasm` core | U6; gate phase-D items (`mbedtls:sha256`, imports rule); the wave-5 lead's `evinbox` fix | wasm = native bytes |
| U8 | JS driver (WebGPU bin + raster, input, OPFS, clocks) | U7; BI2 | Chromium scripted replay: OPFS log and digests equal native |
| U9 | measured bytes and fsyncs; owner budget (D1, D2); perf report and nightly jobs | U6; file format 2; D8 | every metric in §4 has history |
| U10 | product work: text sizes and proportional advances, scrolling, accessibility, focus order, kiosk mode; a real till linked to Money | links between machines | per feature |

**Starts now:** U1 and U2's atlas and goldens once the `ui` branch exists; U3's harness outside Buck2 after
the validation layers are built.

## 6. Open questions

**For the owner:**

| # | Question | Recommendation |
|---|---|---|
| D0 | BV1: are the driver's ten behaviours (`simple-fit.md` §R.2) I/O and not rendering, given that the display list, the out-of-service list and every re-seal are stored or recorded and only pixels are not? | yes |
| D1 | UI storage, estimated at 21–35 MB per demo day (40 % is the stored display list) | accept until measured (U9) |
| D2 | Fsyncs, about 6 per tap and about 45,520 on a busy day, against the 16,164 idle target | accept until measured on a target device |
| D4 | Lavapipe, the Vulkan layers and the SC stack in the farm worker image, so the Vulkan steps enter the gate verdict | yes, after U3 |
| D5 | Exclusive CPU cores for wall-clock runs (root) | optional |
| D6 | The order of the gate's phase-B and phase-D items | the gate lead decides |
| D7 | Unattended nightly real-GPU runs (a fault takes the desktop down) | yes, in a fixed quiet window, lavapipe first |
| D8 | A target device for fsync and frame measurements: a Pi 5 with eMMC/SD, or the till hardware you intend | needed before D1 and D2 are final |
| D9 | The browser build is a test and demo target only, until links and server acknowledgement exist. OPFS survives a tab crash but not eviction or "clear site data" | yes |

**For the wave-5 lead:**
- BV1 (with the owner) and BI2;
- the reading of D22 for a dead host;
- the push-mark size: 40 × 2 MiB as host.md is written, or about 1.6 MB per entry from the P714 bounds;
- accepting the `lib/ui` scope lines the UI lead writes on the `ui` branch, when `ui` merges into `wave5`;
- the `evinbox` 64 → 32-bit fix;
- evcat's switch to `mbedtls:sha256`;
- moving the gate pin, once for phase B and once for D.

**For the gate session:** the phase-B and phase-D items in `build.md` §10.2.

**Not changed for the UI:** `lib/rt`, `lib/drv/loop` and `lib/drv/clock`, apart from the wave-5 lead's two fixes.

## 7. Risks

1. Fsync latency per frame on slow storage (D2, D8).
2. Storage per day when dragging is common (D1).
3. Wait ticks: about 0.5 group per tap on average, measured in U9.
4. Vulkan code under the 20-line and 4-parameter limits. The generated create-info table is what makes it
   realistic.
5. Collisions with wave 5: the scope file, the gate pin, the clock work up to P751, file format 2.
6. Browser durability: OPFS can be evicted or cleared, so the browser build stays a test and demo target (D9).
7. A GPU fault takes the desktop down: lavapipe first, timeouts, the quiet window.
