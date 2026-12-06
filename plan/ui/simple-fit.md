# How the UI fits Simple's wave-5 architecture

*2026-12-06 · read-only planning analysis · Simple read in `/data/simple-wt/W5` (branch `wave5`, tips e23ce93f to
838159d6 while reading); UI direction from `/data/simple-ui/REPORT.md`, `REPORT-draft-principles.md`,
`shaders/README.md` and `research/vulkan-sc.md` §Verdict. Nothing was built and nothing in W5 was touched.*

How to read this file. Every statement carries a tag:
- **[F `path:line`]** is a fact read in the code or plan. Paths are relative to `/data/simple-wt/W5` unless they start
  with `/data/simple-ui`.
- **[P]** is a proposal of this file.
- **[E]** is an estimate: arithmetic on stated assumptions. Nothing in this file was measured.

## 0. Short answer

1. **Placement.** The UI is not a subsystem of Front [P]. It is generic libraries (`lib/ui/*`), one library catalog
   and three generic modules (`lib/mod/ui/*`), two drivers (`lib/drv/display`, `lib/drv/input`), and per-application
   instances inside the system that owns the state on screen. For the POS screen that is a new **Till** system
   (subsystems `ui`, `screen`, `bill`; a system-scope node table), because:
   - Money is already at the 5-subsystem cap [F `docs/architecture.md:156`; `plan/wave5.md:57-58`];
   - a tap from Front to Money and back costs three committed groups, six fsyncs [E, §2.5];
   - a terminal is meant to own its stream and work offline [F `docs/architecture.md:505-507`].
2. **Frame path.** Recommended: **(a′) node-table deltas as events, plus (c)'s request mechanism.** The view diffs the
   new node table against a system-scope selector and emits only the changed rows (`ui.nodes`, records tail), then a
   small `ui.frame` outlet with the table's digest. The display driver reads the table at its turn through a reader
   the root gives it (the D1 pattern), checks the digest, runs C layout, then GPU emit, binning and raster. The
   display list is derived and never stored. Demo POS screen, typical day: **10–18 MB and about 28,000 fsyncs**; the
   cheapest alternative (d) is about 6 MB but needs a ruling against BV1; a blob or full table per frame is
   140–280 MB [E, §2.4].
3. **Top risks** (§9): every UI step waits for a group commit (two fsyncs) before its frame shows; storage under
   sustained 60 fps; time (one clock driver, 1-second wakes); toolchain gaps (no naga, Vulkan or WebGPU runner in the
   gate; wasm32 is freestanding); collisions with wave 5's lanes on lead-owned files.

## 1. What wave 5 gives the UI to build on

| Fact | Source |
|---|---|
| Four systems: Venue, Money, Outside, Front. Front = http, mcp, access, notify ("what users and clients reach") | [F `plan/wave5.md:57-59`; `docs/architecture.md:899`] |
| Front today has 2 subsystems, `mcp` (9 instances) and `notify` (3), plus one shared instance `front.people` | [F `systems/front/system/front_system.c:75-77`, `README.md` "The system declaration"] |
| Caps: 5 subsystems a system, 20 instances a subsystem, 8 shared instances, 16 systems a host | [F `lib/rt/evdecl/evdecl.h:19-22`] |
| A handler emits at most 16 emit rows with `most` ≤ 64 records each; a fixed part is ≤ 256 B; an event is ≤ 64 KiB | [F `lib/rt/evdecl/evdecl.h:26-27`; `lib/rt/evcontract/evcontract.h:11-12`] |
| A record costs 48 B of frame and head; a routed (RECEIVED) record costs 64 B; each group adds a 40 B COMMIT | [F `lib/rt/evdecl/evdecl.h:46-47`; `plan/wave5/perf.md` §0 "attribute.py"] |
| A tail is text or fixed records (`EV_TAIL_RECORDS`, `tail_record_bytes`) | [F `lib/rt/evdecl/evdecl.h:62,104-116`] |
| A fold is `(state, head, payload)` and sees no other selector. A handler sees state as of the record before it; the cascade is breadth first | [F `lib/rt/evcontract/evcontract.h:71`; `plan/wave5/runtime.md:66`] |
| System-scope selectors: fold-only shared instances that fold external kinds and that every subsystem may read | [F `plan/wave5/runtime.md:105`] |
| Scratch per handler call, up to 16 MiB, declared per module | [F `plan/wave5/runtime.md:80`; `lib/rt/evdecl/evdecl.h:42`] |
| Step stamp: the wall clock in ms, read once per driver-input step; `INT64_MIN` when unknown | [F `plan/wave5/runtime.md:75`] |
| Outlets reach drivers only after their group's COMMIT is synced; two syncs a group | [F `plan/wave5/runtime.md:49-50`; `lib/drv/loop/README.md` "What a driver implements"] |
| A driver may read a selector between steps through a reader the root gives it (D1: the edge reads `signin.keys` through `evhost_state`) | [F `plan/wave5/host.md:119`; `lib/rt/evhost/evhost.h:178`; `lib/drv/root/src/root_drivers.c:110`] |
| An input kind marked "may wait" makes its system ready only when another input makes a group, or after 1,000 ms | [F `plan/wave5/rulings.md:1650-1656,1687-1691`; `lib/rt/evhost/evhost.h:20`] |
| Loop: at most 8 drivers; they turn in array order; only the last may block, and only for `wait_ms`; one bounded run of 64 steps a turn | [F `lib/drv/loop/drvloop.h:10,12`; `lib/drv/loop/README.md:39,142`] |
| One host thread (D13) | [F `plan/wave5/host.md:131`; `plan/wave5/runtime.md:111`] |
| Time (BI): `clock.wake {after_s}` is executed by the clock driver, which alone reads the clock; 1-second resolution; no built-in schedule | [F `plan/wave5/rulings.md:1267-1286`; `lib/mod/clock/catalog/clock_catalog.h:19`] |
| BQ2: the socket, HTTPS and TLS deadlines may read the same replaceable clock port | [F `plan/wave5/rulings.md:1611-1612`] |
| BV1: rejected both "a driver that renders" and "a derived output that is not stored" for HTTP replies | [F `plan/wave5/rulings.md:1720-1730`] |
| BU1: a subsystem may hold a plain helper library | [F `plan/wave5/rulings.md:1693-1702`] |
| Border scopes: modules may use `lib/fmt`, `lib/ds` and `lib/view`; drivers may use `lib/edge`, `lib/fmt` and `lib/io`; there is no `lib/ui` | [F `tools/evscopes.toml:17-21`] |
| Measured: 2.60 ms a sync; a call alone costs 6.00 syncs, four calls together 2.03; idle target ≤ 2 MB and 16,164 syncs a day | [F `plan/wave5/perf.md:54,254`; `plan/wave5/perf-review.md:33-41`; `plan/wave5/rulings.md:1621`] |
| The state guard (`check_states`) digests every state around every call: verify runs at 504 records/s with 4.02 MB of states. It is off in production | [F `plan/wave5/perf-review.md:33-34,158`] |
| wasm32 is freestanding: clang and wasm-ld, nine string functions, no libc, no threads, SIMD or WASI; JS does every I/O | [F `gate/docs/toolchain.md:82-122`; `gate/toolchains/BUCK:46-62`] |

From the UI side [F `/data/simple-ui/shaders/README.md` "Buffer contract", "Measured results"]:
- a node is 84 B; the capacity is 4,096 nodes, 64 KiB of text, 256 inputs a batch, 16 levels of depth;
- the demo screen is 98 nodes and 197 primitives;
- layout, hit testing and the checks are integer-only and byte-equal to a CPU reference.

## 2. Question 2: the frame data path

### 2.1 Model used for the estimates [E]

Demo POS screen: 98 nodes, about 40 tap targets, 1.2 KB of text (a full table with text is 9.9 KB). A day: open
12 h, 600 sales of 8 taps (4,800 taps, each 2 input batches), 100 scroll drags of 0.6 s at 60 Hz (3,600 batches),
1,200 screen switches (pay and back, among the taps), 720 minute-label updates. Animation is paint-only (§2.6), so it
costs no step. Worst case for groups: each UI input step commits its own (two fsyncs, a 40 B COMMIT). Records are
48 B plus the payload padded to 8 [F `lib/rt/evdecl/evdecl.h:46`]; the entries are those of §4.

### 2.2 The options

| | (a′) Node deltas (recommended) | (b) A blob or a full table per frame | (c) Request names a snapshot | (d) Derive everything, store hashes |
|---|---|---|---|---|
| What is stored per frame | input batch; `ui.nodes` with the changed rows only; `ui.frame` {frame, digest}; `ui.presented` | the whole node table and text: as one event (b′, at most about 700 nodes) or as blob parts plus a blob file | used inside (a′) and (d): the outlet names the frame and its digest; the driver reads state at its turn | input; `ui.frame` {digest, hit-map delta}; `ui.presented`. The node table is rebuilt from the domain selectors |
| Typical day, demo [E] | **10.4 MB** (screens kept resident) to **17.8 MB** (screens rebuilt) | b′ 141 MB; blob from module parts 280 MB, plus 13,920 blob files with an fsync each | n/a | **6.0 MB** |
| Per tap [E] | 1,688 B | about 20 KB | n/a | 824 B |
| Sustained 60 fps drag [E] | 2.3 GB/day | 52 GB/day (b′) | n/a | 1.7 GB/day |
| Largest frame (4,096 nodes) | 6 `ui.nodes` events in one step, 426 KB | 426 KB: blob only | | about 6 KB hit map |
| Replay | exact. The node table is a fold of stored rows; the display list is a pure function of it (C layout, emit, bin); the CPU rasteriser gives exact pixels; GPU pixels are not exact (accepted, REPORT.md) | exact, but stores a cache. architecture §9.4 itself says a blob made from state is a cache [F `docs/architecture.md:588-593`] | — | exact if the view is pure: verify re-runs the view handler and compares `ui.frame`. The pixel replay folds to the seq and rebuilds |
| Driver shape | generic: reads a selector through a root reader (D1), runs C layout (a pure library) and fixed GPU programs, decides nothing | generic | — | the driver must rebuild the table with **application** view code given by the root. BV1 rejected exactly this "driver that renders / derived output not stored" for HTTP |
| Hit test against what the user saw | needs region epochs (below) | exact | — | exact: the hit map of the frame that was shown is folded |
| State added | about 426 KB for the node table selector, plus the guard cost in tests and verify | none | — | about 25 KB of hit maps |

**Recommendation: (a′) with (c)'s mechanism [P].** It needs no new architecture ruling:
- the node table is ordinary state;
- the renderer is generic and reads state through the D1 reader pattern;
- nothing derived is sent out unstored, in BV1's sense: the GPU's input is stored state, and its outputs are pixels,
  which no option stores.

It costs 1.7–3× the bytes of (d). Put (d) to the owner, with measured figures, only if (a′) measures above
a budget the owner sets. The (b) variants are rejected at 10–30× the bytes, and with a blob fsync on every frame.

### 2.3 The flow in (a′) [P]

1. **The view runs in the step.** The screen's view module handles `ui.redraw`. It builds the full new node table in
   scratch (at most 426 KB) with `lib/ui/build`. It compares it with the system-scope selector `ui.table` and emits
   the changed rows, `ui.nodes` × k with k ≤ 6. Then it emits `ui.frame {frame, digest, viewport, counts}`, where the
   digest is computed over the new table in scratch. If nothing changed it emits nothing, so no frame is requested.
2. **The fold is generic.** `ui.table`, a fold-only shared instance from `lib/mod/ui/table`, applies the rows. It
   keeps the frame counter, the region epochs and the digest.
3. **The driver draws.** `ui.frame` is an outlet bound to the display driver. The driver keeps only the latest one.
   At its turn it reads `ui.table` through the root's reader and checks the digest. A mismatch is a defect: it pushes
   `ui.presented {status = DIGEST}` and draws nothing. Otherwise it runs `lib/ui/layout` in C, uploads nodes, rects,
   clips and text, submits the command buffer recorded at startup (emit, bin, raster) and presents.
4. **It reports.** It pushes `ui.presented {frame, digest, status, path, timings}` as a **may-wait** kind (BS2), so the
   report rides with the next input's group. A report costs a group of its own only when two frames are presented
   with no input between them.
5. **Replay.** Verify re-runs the view and hit handlers and compares their bytes. A pixel replay folds to a frame's
   seq and draws with the CPU rasteriser.

**Why `ui.redraw` exists.** A handler sees state as of the record before it, and the cascade is breadth first
[F `plan/wave5/runtime.md:66`]. So the view must not build the frame in the handler of the domain record itself (for
example `bill.line_added`), because that record is not folded yet. A module whose record changes what is displayed
emits `ui.redraw` after its other records. The view handles `ui.redraw`, and by then everything before it is folded.
Several redraws in one step cost one frame: the second one finds the digest unchanged [P].

**Stale taps** (the user taps a frame that state has already replaced) [P]. Every node has a `region`, its top-level
ancestor (at most 32). `ui.table` keeps per region the frame of its last change that affects position, and one
`cover_frame`, the last frame that added, removed or reordered a region. Each input batch carries `shown_frame`; a hit
is accepted only when `shown_frame ≥ cover_frame` and the target region's epoch is ≤ `shown_frame`, else the hit
module emits `ui.stale` and nothing happens. A double tap on a product while the bill grows counts twice (the product
region is unchanged); a tap on a modal that just closed is refused (`cover_frame` moved). (d) needs no such rule:
it is the main thing (a′) gives up.

### 2.4 Bytes and syncs per day [E]

| Item | Count | (a′) bytes each | (a′) total | (d) bytes each | (d) total |
|---|---|---|---|---|---|
| tap down: input 88, 1 row 160, frame 72, COMMIT 40 | 4,800 | 360 | 1.73 MB | 256 | 1.23 MB |
| tap up: input 88, activate 64, bill fact 72, redraw 56, 7 rows with text 776, frame 72, COMMIT 40 | 4,800 | 1,168 | 5.61 MB | 408 | 1.96 MB |
| `ui.presented` ×2 per tap (riding along) | 4,800 | 160 | 0.77 MB | 160 | 0.77 MB |
| scroll batch: input, 1 row (scroll offset), frame, COMMIT, presented | 3,600 | 440 | 1.58 MB | 336 | 1.21 MB |
| screen switch, extra: 2 rows (resident) / 60 rows (rebuilt) / full hit map | 1,200 | 256 / 6,424 | 0.31 / 7.71 MB | 480 | 0.58 MB |
| minute label: wake, tick, redraw, 1 row, frame, COMMIT, presented | 720 | 536 | 0.39 MB | 368 | 0.26 MB |
| **day** | | | **10.4–17.8 MB** | | **6.0 MB** |

- **Syncs.** The day has 13,920 UI input steps, so about **27,800 fsyncs/day** in every option. The wave's idle-day
  target is 16,164 [F `plan/wave5/rulings.md:1621`].
- **At 60 Hz sustained,** a drag costs one group per vsync: 120 fsyncs/s, so 10.4 M a day if it never stopped [E].
- **Context.** One MCP `people.update` costs 2,154 B and a `people.list` 32,670 B [F `plan/wave5/perf.md` §1]. A
  tap in (a′) costs about 0.8 of a `people.update`.

### 2.5 Why the UI lives in the system that owns the state [E]

A product tap in Front's UI would take three committed groups before the frame could show:
1. Front's input step routes a request to Money. The link cursor reads only committed groups
   [F `plan/wave5/runtime.md:49-50`].
2. Money's step stores the fact and routes it back.
3. Front's step folds the fact and requests the frame.

That is about 6 fsyncs, 15.6 ms on the disk measured here, before rendering, against 2 fsyncs (5.2 ms) inside one
Till system. On eMMC or SD storage (the Pi 5 target) an fsync is unmeasured and may be several times slower.

### 2.6 Input batching, time and frame pacing [P]

**Input batches.** The input driver pushes at most one `ui.input` per turn while it has events: `shown_frame` and its
digest (from the display driver, through the root) and at most 64 records of 16 B. Moves of one pointer are coalesced
to the latest (framing; counted in `coalesced`); downs, ups, keys and text never are. On `FULL` the batch is held
(`drv_inlet`) and new events go into the next one, so a slow commit makes batches coarser, never lossy for taps. Key
repeat comes from the OS as records; no sub-second UI timer exists, so v1 has no long press and no double-tap timeout.

**Time.** The step stamp (ms wall clock) is the only time modules see [F `plan/wave5/runtime.md:75`]. A node may carry
a **paint-only** animation {curve, duration_ms, start_us}, `start_us` copied from the head of the step that started
it. Only colour, opacity and progress animate; geometry never does, so hit tests and checks do not depend on time.
The display driver evaluates the curve at present time, anchoring `ui.frame`'s stamp to its monotonic port at
delivery: a **new reader under BI2** that needs the lead's ruling, as BQ2 gave the socket's deadlines. An unknown
stamp (`INT64_MIN`, an unsynced terminal) shows end states. Behaviour that needs real time (toast expiry, dimming,
idle lock) uses `clock.wake {after_s}` (BI1), at 1-second resolution.

**Frame pacing.** At most one frame per turn, only when a swapchain image is ready (acquire timeout 0, FIFO);
`idle_ms` is the next estimated vsync while a frame is pending, else `DRVLOOP_WAIT_MAX_MS`. No `ui.frame` means no
draw: an idle screen costs 0 bytes and 0 syncs.

**"Frame presented"** is `ui.presented` (§4, may-wait). Only a device fault, a fallback or a self-check failure
becomes a ready input of its own.

## 3. Question 1: placement

### 3.1 Libraries, modules or drivers? [P, using architecture §3.3 and §12.1]

- **Libraries** ("no state between calls and no I/O", called directly [F `docs/architecture.md:203-211`]): layout,
  hit math, checks, emit, bin, font metrics, the builder, the digest and the **CPU rasteriser**. All are pure
  functions over caller memory; the rasteriser turns a display list into pixels in a caller buffer, and writing them
  to a screen is the display driver's I/O.
- **Modules** (anything that folds or decides): the node-table fold; input interpretation (press, focus, scroll,
  text editing, activate decisions); the fallback ladder, which is a decision; the views.
- **Drivers:** `display` (surface, Vulkan, WebGPU or CPU blit, presenting, fault reports) and `input` (OS events
  into batches). The window is created through a `lib/io` adapter, as `posix_listen` serves the socket.
- **The library list is "kept short; each addition reviewed"** [F `docs/architecture.md:207`]. `lib/ui` is a new
  family: the lead must accept it and edit `tools/evscopes.toml` (`lib/ui` in `module_may_use` and `driver_may_use`;
  `lib/ui`, `lib/drv/display`, `lib/drv/input` in `limits.checked`) [F `tools/evscopes.toml:17-21,38-41`].

### 3.2 The tree [P; lines are code lines without tests, estimated against 2,000 a module, 500 a file, 20-line functions, 4 parameters, nesting 3]

| Part | Path | Role | Lines (files) |
|---|---|---|---|
| lib | `lib/ui/node` | node row (88 B: the 21 words of `common.wgsl` plus `key`), kinds, state bits, tokens, track lists, caps, row validation | 350 (2) |
| lib | `lib/ui/build` | builder for views: `parent < index` by construction, text arena, overflow flags | 450 (2) |
| lib | `lib/ui/layout` | top-down integer grid layout, clips, status. One pass in index order (the C form needs no ancestor re-walk) | 700 (3) |
| lib | `lib/ui/hit` | point → target, region epochs, the `hit_state` fold rules | 450 (2) |
| lib | `lib/ui/check` | per-node invariant masks and counts, the contrast table (generated) | 550 (2) |
| lib | `lib/ui/emit`, `lib/ui/bin` | C twins of `emit.wgsl` and `bin.wgsl` (CPU path and GPU self-check) | 400 + 250 |
| lib | `lib/ui/raster` | CPU fixed-point rasteriser: boxes, borders, icons, glyphs → caller pixel buffer | 1,100 (3) |
| lib | `lib/ui/font` | generated atlas and integer metrics (data excluded from lines) | 150 (1) |
| catalog | `lib/mod/ui/catalog` | library catalog `ui` (§4), lock file | 300 |
| generic module | `lib/mod/ui/table` | fold-only: `ui.nodes` → `ui.table` (nodes, text, tracks, frame, digest, region epochs) | 450 |
| generic module | `lib/mod/ui/pointer` | folds `ui.input` into `ui.interact` (press, capture, scroll, focus, caret, text buffers); its handler emits `ui.activate`, `ui.value`, `ui.text`, `ui.keyed`, `ui.stale` and `ui.redraw` | 1,400 (4) |
| generic module | `lib/mod/ui/health` | folds `ui.presented`, `ui.device_lost`, `ui.mode_set`; the fallback ladder (swapchain → device → CPU) as `ui.mode` requests; `ui.check_report` when counts change | 700 (2) |
| driver | `lib/drv/display` | the `drv` (take `ui.frame`/`ui.mode`, turn, idle), digest check, C layout, upload, submit, present; the CPU path through `lib/ui/raster`; pushes `ui.presented`, `ui.device_lost`, `ui.mode_set`, `ui.selfcheck` | 900 (3) |
| io adapter | `lib/io/vkdev` | plain Vulkan 1.2 under SC rules: everything created at start, pipeline cache, command buffers recorded once, fence timeout, `#ifdef` SC seam; create-infos generated from one C table (REPORT step 1) | 1,500 (4) |
| io adapter | `lib/io/surface` | KMS/`VK_KHR_display` first, Wayland/X11 later; a dumb-buffer blit for the CPU path | 600 (2) |
| driver | `lib/drv/input` | evdev/libinput (or the window's event fd) → `ui.input` batches, `ui.surface`; the last driver on a till (blocks in `poll`) | 600 (2) |
| system | `systems/till/system` | declaration: subsystems `ui`, `screen`, `bill`; shared `ui.table` and `till.menu`; inputs, outlets, budgets | 150 |
| shared | `systems/till/shared/menu` | fold-only mirror of Money's external `pos.*` facts (products, categories, prices), as `front_people` does for Venue | 450 |
| subsystem `ui` | instances `ui.pointer`, `ui.health` (+ the clock library) | generic | 0 own |
| subsystem `screen` | `screen.view` | handles `ui.redraw`, `ui.surface`, `rt.started`; builds the table in scratch; emits the diff and `ui.frame` | 900 (2) |
| | `screen.nav` | which screen or modal is up; folds the nav activations | 300 |
| | `screen_parts` (BU1 helper) | product grid, bill panel, pay panel, header builders | 1,200 (3) |
| subsystem `bill` | `bill.lines` | `ui.activate` on product and line keys → `bill.line_added/changed/removed`, then `ui.redraw` | 700 |
| | `bill.pay` | the payment flow → `till.sale_closed` (external, routed to Money's `pos`) | 800 |

Caps hold: Till has 3 of 5 subsystems and at most 3 instances each. The heaviest code (Vulkan) sits in `lib/io`,
which the wave-5 limits exempt [F `tools/evscopes.toml:41`]; the owner's rigor goal argues for moving the call layer
under the checked limits once a generated create-info table makes 20-line functions realistic [P].

```mermaid
flowchart TB
    subgraph APP["application till (demo first: apps/uidemo)"]
        subgraph TILL["system till"]
            SH[("shared: ui.table (lib/mod/ui/table)<br/>till.menu (mirror of Money pos facts)")]
            subgraph UI["subsystem ui"]
                PTR["ui.pointer: input fold, hit, focus, text"]
                HLT["ui.health: presented, faults, fallback ladder"]
            end
            subgraph SCR["subsystem screen"]
                VIEW["screen.view: state → node table diff → ui.frame"]
                NAV["screen.nav"]
                PARTS["screen_parts (BU1 helper library)"]
            end
            subgraph BILL["subsystem bill"]
                LINES["bill.lines"]
                PAY["bill.pay"]
            end
        end
        MONEY["system money (stand-in in the demo; the server's Money once links exist)"]
    end
    subgraph LIBS["libraries lib/ui (pure, direct calls)"]
        L1[node] --- L2[build] --- L3[layout] --- L4[hit] --- L5[check] --- L6[emit/bin] --- L7[raster] --- L8[font]
    end
    subgraph DRV["drivers lib/drv"]
        DIS["display: Vulkan / WebGPU / CPU blit"]
        INP["input: OS events → ui.input"]
        CLK["clock (existing)"]
    end
    TILL <-->|routes: pos facts in, sale_closed out| MONEY
    INP -->|ui.input, ui.surface| TILL
    TILL -->|ui.frame, ui.mode outlets| DIS
    DIS -->|ui.presented, ui.device_lost, ui.mode_set| TILL
    DIS -.reads ui.table via root reader (D1 pattern).-> SH
    CLK <-->|clock.wake / clock.tick| TILL
    VIEW --> PARTS
    VIEW -.calls.-> LIBS
    PTR -.calls.-> LIBS
    DIS -.calls.-> LIBS
```

**Front still gets UI later** [P]. Admin screens that show Front's own state (notifications) would be a Front `ui`
subsystem with the same generic instances. Front has 3 free subsystem slots. The POS till does not belong there.

## 4. Question 3: catalog entries [P]

The form is exactly that of `lib/mod/clock/catalog/clock_catalog.{h,c}`: a C struct with `_Static_assert`ed size, one
`ev_field` row per field (scalar, role, offset, count, ranges), one `ev_entry` with border, use, fixed bytes and tail,
and a library catalog `{.scope = EV_SCOPE_LIBRARY}` [F `lib/mod/clock/catalog/clock_catalog.c:1-40`]. Subsystem
catalogs list the library by pointer, as `front.mcp` lists ten libraries [F `systems/front/mcp/catalog/mcp_catalog.c`].
The lock is written by `tools/evlock.py write` [F `systems/front/mcp/catalog/README.md` "Files"].

| Entry | Border | Direction | Fixed part (bytes) | Tail | Record |
|---|---|---|---|---|---|
| `ui.input` | ext | input driver → till | `shown_digest u64, shown_frame u32, span_us u32, count u16, coalesced u16, width u16, height u16` (24) | records 16 B ≤ 64: `x i16, y i16, what u8, pointer u8, mods u16, code u32, dt_us u32` | 72 + 16n |
| `ui.surface` | ext | input driver → till | `width u16, height u16, scale_q8 u16, flags u16` (8) | — | 56 |
| `ui.redraw` | ext | any till module → screen | `reason u16, region u8, reserved u8, reserved u32` (8) | — | 56 |
| `ui.nodes` | ext | screen.view → `ui.table` fold | `frame u32, count u16, text_at u16, text_bytes u16, flags u16 (RESET), node_count u16, reserved u16` (16) | parts: `count` × 96 B rows (`index u16, op u8, reserved[5], ui_node 88`) then `text_bytes` of text | 64 + 96k + text |
| `ui.tracks` | ext | screen.view → fold (rare) | `first u8, count u8, reserved[6]` (8) | records 128 B (32 × u32 tracks) | 56 + 128k |
| `ui.frame` | ext, outlet | screen.view → display | `digest u64, frame u32, node_count u16, text_bytes u16, width u16, height u16, anim u32` (24) | — | 72 |
| `ui.activate` | ext | ui.pointer → bill/screen | `key u32, value i32, frame u32, kind u8, pointer u8, flags u16` (16) | — | 64 |
| `ui.value` | ext | ui.pointer → app | `key u32, value i32, frame u32, phase u8, reserved[3]` (16) | — | 64 |
| `ui.text` | ext | ui.pointer → app | `key u32, caret u16, bytes u16` (8) | text ≤ 256 | 56 + n |
| `ui.keyed` | ext | ui.pointer → app | `key u32, code u32, mods u16, reserved[6]` (16) | — | 64 |
| `ui.stale` | ext, recorded only | ui.pointer | `shown_frame u32, frame u32, x i16, y i16, reason u16, reserved u16` (16) | — | 64 |
| `ui.presented` | ext, **may wait** | display → till | `digest u64, frame u32, gpu_us u32, cpu_us u32, lag_us u32, status u8, path u8, reserved[6]` (32) | — | 80 |
| `ui.device_lost` | ext | display → till | `frame u32, fault u32, reason u16, vk_result i16, reserved u32` (16) | — | 64 |
| `ui.mode` | ext, outlet | ui.health → display | `attempt u32, mode u8, reserved[3]` (8) | — | 56 |
| `ui.mode_set` | ext | display → till | `reason u32, mode u8, ok u8, reserved u16` (8) | — | 56 |
| `ui.selfcheck` | ext | display → till (at start, then every N frames) | `gpu u64, cpu u64, frame u32, mismatches u32, pass u8, ok u8, reserved[6]` (32) | — | 80 |
| `ui.check_report` | ext, recorded only | ui.health | `frame u32, failing u16, reserved u16, counts u16[9], reserved u16[3]` (32) | records 4 B ≤ 16 (first failing indices) | 80 + 4n |

Further rules for the catalog:
- **Reused entries:** `clock.wake` and `clock.tick` (BI1); `rt.started` (re-arm, rebuild the first frame);
  `rt.step_refused` [F `plan/wave5/runtime.md:631`].
- **New catalogs list `clock` whole**, with `clock.wake`, as P720 required of every catalog that lists it
  [F `systems/front/mcp/catalog/README.md` "clock.wake"].
- **Ranges** go in the lock: `what` 1..9, `mode` 0..3, `status` 0..4, `count` ≤ 64 and so on. This is decision 23's
  value check at push, for driver inputs.

Sketch of one entry in the house form:

```c
typedef struct { uint64_t shown_digest; uint32_t shown_frame; uint32_t span_us;
                 uint16_t count; uint16_t coalesced; uint16_t width; uint16_t height; } ui_input;
typedef struct { int16_t x; int16_t y; uint8_t what; uint8_t pointer; uint16_t mods;
                 uint32_t code; uint32_t dt_us; } ui_touch;
_Static_assert(sizeof(ui_input) == 24, "ui_input is 24 bytes");
_Static_assert(sizeof(ui_touch) == 16, "ui_touch is 16 bytes");
static const ev_field ui_input_fields[] = {
    {.name = "shown_digest", .scalar = EV_U64, .offset = offsetof(ui_input, shown_digest), .count = 1},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(ui_input, count), .count = 1,
     .bounded = true, .low = 0, .high = 64},
    /* ... one row per field ... */ };
const ev_entry ui_input_entry = {.name = "ui.input", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(ui_input), .fields = ui_input_fields, .field_count = ...,
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = 1024, .tail_record_bytes = sizeof(ui_touch),
    .tail_fields = ui_touch_fields, .tail_field_count = ...};
```

(The real file has no comments; house rule [F `plan/wave5.md:34`].)

## 5. Question 4: host integration [P unless tagged]

| Concern | How |
|---|---|
| Driver slots | clock (slot 0), display, others, **input last**: only the last driver may block [F `lib/drv/loop/README.md:142`]. It `poll`s the input fd for `drvloop_wait_ms`, the least of every driver's `idle_ms` and 1,000 ms [F `lib/drv/loop/README.md` "The turn"]; the display's `idle_ms` is the next vsync while a frame is pending |
| Bindings | (till, `ui.frame`), (till, `ui.mode`) → display; (till, `clock.wake`) and kind 0 → clock; within 8 drivers and 128 bindings [F `lib/drv/loop/drvloop.h:10`] |
| One thread (D13) [F `plan/wave5/host.md:131`] | nothing in a turn blocks: acquire with timeout 0, the previous fence polled; a fence unsignalled after N ms (below the kernel watchdog) is `ui.device_lost {FENCE}`. A present thread inside the driver only if measured jitter needs it, by the lead's ruling |
| Bounds | the 64-step bound and `work_left` keep a flood of routed facts (a 1,000-product menu import) from starving the display, which turns once per loop turn [F `lib/drv/loop/README.md` "The bound"]. Till's largest step is a full rebuild, about 460 KB (6 `ui.nodes`), well inside the club's 4 MiB group [E; F `apps/club/app/README.md:54`] |
| State guard | off in production [F `plan/wave5/perf-review.md:158`]; in tests and verify Till's ~0.5 MB of state makes each guarded call about 12% dearer [E, from 4.02 MB at 504 records/s] |
| Start | at `rt.started` `screen.view` emits a `RESET` frame (rebuilds `ui.table`); the display self-checks GPU emit and bin against `lib/ui/emit`/`bin` on a golden scene and pushes `ui.selfcheck`; a mismatch makes `ui.health` ask `ui.mode {CPU}` |
| Fallback ladder | `ui.device_lost` → `ui.health` decides swapchain, then device, then CPU; each attempt is an outlet the driver executes and answers with `ui.mode_set`; the CPU path calls `lib/ui/raster` into a dumb buffer or shm. The driver decides nothing |

**wasm build.**
- The gate's `c_wasm` (wasm32_release, freestanding, JS does all I/O) [F `gate/docs/toolchain.md:82-122`] builds
  one module: evhost, the plan, Till's modules, `lib/ui` and the loop.
- It runs in a dedicated **Web Worker**. Ports: storage over OPFS `FileSystemSyncAccessHandle` (`flush` is the
  fsync; sync handles exist only in workers), `navigator.locks`, `crypto.getRandomValues`, `Date.now()`.
- Input: the main thread posts DOM pointer and key events; the worker's JS frames them into `ui.input` bytes and
  calls an exported push. Display: WebGPU on an `OffscreenCanvas` with the same WGSL source (no naga in the
  browser); the CPU path draws `lib/ui/raster` output into an `ImageData`.
- No blocking: "the last driver blocks" becomes a JS scheduler calling the exported `turn` on every message, timer
  or animation frame, with `setTimeout(wait_ms)`. `drv` function pointers become C trampolines into imported JS.
- Unverified (risk 4): `lib/rt` (evcat's mbedTLS SHA-256 included) under the nine-function headers; OPFS flush
  durability; eviction, which `navigator.storage.persist()` must stop or "nothing is deleted" fails.

## 6. Question 5: reuse and additions

| Existing piece | Use for the UI | Change needed |
|---|---|---|
| `evtest_kit` bench kit (T521b) [F `plan/wave5/host.md:107`] | every Till module's tests: deliver, step, fold, preset `ui.table` | none |
| `lib/sim/hostsim`, `simfs` crash points, `evreplay` verify | whole-app runs; crash at every write; verify re-runs `screen.view` and `ui.pointer` byte for byte | a fake display and input driver for hostsim [P] |
| `tools/wave5-check.sh` (evlock lint/check/grows, evborders, evlimits) [F `tools/wave5-check.sh:26-30`] | catalog locks, borders, limits on all new code | scope-file entries for `lib/ui`, the drivers and the till application [P] |
| fuzz platform `toolchains//:linux_fuzz` [F `gate/toolchains/BUCK` modes] | fuzz every `validate`, fold and handler (T1 rules), plus `lib/ui/layout`, `hit`, `check` and `raster` on random tables (the 1,000-scene fuzz of the WGSL harness, ported) | none |
| `tools/bench/perf` (`perf_bench entries`, `attribute.py`, sync counting) [F `plan/wave5/perf.md` §0] | state sizes, bytes by part per tap, syncs per tap; a `perf_bench drive` case for the till | a UI case and attribution roles (input, rows, frame, presented) [P] |
| `perf.md` method: best of five, `taskset`, load recorded | the method for UI figures | — |
| `c_wasm` and `wasm32_release` [F `gate/toolchains/BUCK:46-62`] | the browser core | a browser test runner (headless Chromium with WebGPU) — missing [P] |
| **Missing (to add)** | WGSL → SPIR-V with a pinned naga in the build (or checked-in SPIR-V plus a hash test); `spirv-val`; a lavapipe Vulkan lane with validation layers and the SC emulation ICD; a frame-time bench (p50/p99 frame, tap-to-present, fsyncs per tap); a pixel golden from the CPU rasteriser; C-vs-WGSL differential vectors (the 201-width sweep, 1,000 scenes) | |

## 7. Question 6: sequencing against wave 5

**Wave 5 now.** Phase 4 (porting Money and Outside) and phase 5 (converters) are running, with a performance lane
(P7xx: the tick switch P751; B2, file format 2, waiting for the owner; S1 and B3 after Money and Outside are wired)
[F `plan/wave5/rulings.md:1614-1626,1754-1781`; `git log`]. The contracts the UI depends on are merged and frozen:
`evcontract`, `evdecl`, the loop and driver port, `evtest_kit`, may-wait kinds.

| Can start now (no wave-5 wait) [P] | Waits for |
|---|---|
| U1 `lib/ui/{node,build,layout,hit,check}` in C, byte-equal to the Rust reference, with fuzz | only the lead's acceptance of `lib/ui` and the scope-file lines (else evlimits flags new files [F `tools/evscopes.toml:35`]) |
| U2 `lib/ui/{emit,bin,raster,font}` + pixel golden | U1 |
| U3 `lib/io/vkdev` + standalone harness on lavapipe, against the fixed 88-B row and display-list format; SC emulation in CI | owner go for any real-GPU run |
| U4 offline WGSL → SPIR-V build step | a gate toolchain decision (naga is not in the gate) |
| U5 `lib/mod/ui/catalog` + `table` + `pointer` + `health` on `evtest_kit` | U1; catalogs list `clock` as it is after P720 |
| U6 `lib/drv/input`, `lib/drv/display` on `drvloop` | U3, U5; the clock part of the loop is changing (P724 removes the loop's tick part, P751 switches) — bind wakes through `lib/drv/clock` only |
| U7 `systems/demo_till` + `apps/uidemo` (own application, own root) with a Money stand-in | U5, U6; Money's `pos` external facts are already in the code [F `systems/money/pos/catalog/pos_change_entries.c:49-64`] |
| U8 wasm core + browser drivers | U7; a check that `lib/rt` builds freestanding |
| U9 bytes and syncs measured with `perf_bench` (§2.4 replaced by figures); the owner decides (a′) or (d) | U7; ideally after B2 (file format 2) is decided, because it changes the bytes of every record |
| U10 a real till in the club's terminal application, linked to Money | links between machines, a non-goal of wave 5 [F `plan/wave5.md:17-18`] |

**Conflict rules** [P]: own branch and worktree, never `wave5`; own application (`apps/uidemo`), never `apps/demo`
or `apps/club`, whose exit tests pin step bounds and figures; `tools/evscopes.toml`, the BR3 BUCK form and the gate
pin only through the lead; nothing in `lib/drv/loop`, `lib/drv/clock` or `lib/rt`. Machine load: four agents and a
20 GB memory cap are shared with the wave-5 lanes (wave 5 caps its own workers at four [F `plan/wave5.md:44`]), and
builds load the machine during wave-5 measurements.

## 8. Sequence: tap a product button → frame presented [P]

```mermaid
sequenceDiagram
    participant OS as OS touch
    participant IN as input driver
    participant H as evhost (till system)
    participant PTR as ui.pointer
    participant BL as bill.lines
    participant V as screen.view
    participant T as ui.table (shared fold)
    participant F as raw event file
    participant D as display driver
    OS->>IN: down, up (x, y)
    IN->>H: push ui.input {shown_frame 41, digest, 2 records}
    Note over H: step starts, stamp time_us (wall, ms)
    H->>PTR: ui.input (sees state as of seq-1)
    PTR->>PTR: lib/ui/layout + lib/ui/hit on ui.table: key 7, region epoch ≤ 41
    PTR-->>H: ui.activate {key 7}, ui.redraw (press cleared)
    H->>BL: ui.activate {key 7}
    BL-->>H: bill.line_added, ui.redraw
    Note over H: folds: ui.interact, bill.lines
    H->>V: ui.redraw (state with the line folded)
    V->>V: build table in scratch, diff with ui.table
    V-->>H: ui.nodes {7 rows}, ui.frame {42, digest}
    H->>T: fold ui.nodes (frame 42, region epochs)
    H->>F: append + sync records, then COMMIT + sync (2 fsyncs)
    H->>D: deliver outlet ui.frame {42, digest}
    Note over D: at its turn
    D->>H: read ui.table (root reader, between steps)
    D->>D: digest equal? C layout, upload, submit recorded cmds, acquire(0), present
    D->>H: push ui.presented {42, shown} (may-wait: rides with the next group)
    D->>IN: shown_frame = 42 (through the root)
```

## 9. Top 5 risks

1. **Every UI step waits for a group commit.** A frame shows only after its group's two fsyncs: 2.60 ms each here
   [F `plan/wave5/perf.md:54`], so about 5 ms plus render; unmeasured on the Pi's eMMC or SD. A sustained drag is
   120 fsyncs/s (the idle-day target is 16,164 a day) and wears flash; placing the UI in Front triples it (§2.5).
   Mitigation: measure on target storage first (U9); if too slow, the owner chooses between coarser batches during
   drags and a ruling on uncommitted preview frames, which no current rule allows.
2. **Storage.** (a′) is 10–18 MB/day typical and about 2.3 GB/day for a drag sustained all day [E]; the owner has
   already called the new code too disk-heavy [F `plan/wave5/perf.md:8`]. (d) halves it but collides with BV1's
   precedent (no driver that renders, no unstored derived output). Needs measured figures and an owner budget
   before the view code is written.
3. **Time.** BI/BQ allow one clock reader and 1-second wakes [F `plan/wave5/rulings.md:1267-1286`]. The display needs
   a monotonic reading for paint animations and pacing (a new BI2 reader); sub-second UI timers do not exist; the
   wall stamp may be unknown at an offline boot. Needs a lead ruling on the display's clock and the rule "geometry
   never animates".
4. **Toolchain and CI gaps.** The gate's pinned toolchain has no naga, `spirv-val`, Vulkan loader or validation
   layers, lavapipe, SC emulation ICD or WebGPU browser runner. wasm32 is freestanding with nine string functions,
   no threads and no SIMD [F `gate/docs/toolchain.md:111-122`]; whether `lib/rt` (mbedTLS SHA-256 in evcat, CRC, the
   plan) builds there is unknown. OPFS durability and eviction are browser policy. Any real-GPU run needs the
   owner's go (a GPU experiment crashed the desktop).
5. **Collision with wave 5 in flight.** The library family, scope file and BUCK form are lead-owned; the loop and the
   clock change until P751; file format 2 (B2) is pending; the strict limits (20-line functions, 4 parameters,
   nesting 3) are hard for Vulkan setup code; the state guard's cost grows with every added state (verify at 504
   records/s); agent slots and memory are shared. Mitigation: §7's order and rules (pure libraries first, own
   application, nothing under `lib/rt` or `lib/drv/loop`), every scope edit made by the lead.
