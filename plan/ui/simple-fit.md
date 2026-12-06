# How the UI fits Simple's wave-5 architecture (revision 3)

*2026-12-06 · read-only planning analysis.*
- *Simple was read in `/data/simple-wt/W5` at adfba535. The cited W5 files are identical at the plan base 838159d6,
  except `rulings.md`, which only gained 38 lines at its end (`git diff --stat`).*
- *UI direction: `/data/simple-ui/REPORT.md`, `shaders/README.md`. Build and wasm: `plan/ui/build.md` rev 2.*
- *Reviews answered: `plan/ui/review-1.md` and `plan/ui/review-2.md`.*
- *Nothing was built, and nothing in W5 was touched.*

How to read this file. Every statement carries a tag:
- **[F `path:line`]** is a fact read in the code or plan. Paths are relative to `/data/simple-wt/W5` unless they
  start with `/data/` or `plan/ui/`.
- **[P]** is a proposal.
- **[E]** is an estimate: arithmetic on stated assumptions. Nothing here was measured.

"Wave-5 lead" means the lead who owns `wave5`. "UI lead" means the coordinator of this plan.

**What changed since revision 2.**
- One discrete input per `ui.input`, with text code points in the same ordered stream; `ui.text` and K are gone.
- The start step paints once.
- The region epoch moves on any change of a hit row.
- No periodic wake; the ladder's deadline counts only silence.
- The driver's every behaviour is listed for BV1.
- The out-of-service scene is data.
- D22 is met.
- Re-seals are recorded and capped.
- The BI2 list has five readers.
- Menu changes post a want.
- Task numbers follow §7.

§11 maps every finding of both reviews to its fix.

## 0. Short answer

1. **Placement.** A new **Till** system in `apps/uidemo`:
   - subsystem `ui`: the generic `ui.paint` (its own selector `ui.dlist`) and `ui.pointer`;
   - subsystem `screen`: `screen.view`, `screen.nav`, `screen.clock`;
   - subsystem `bill`: `bill.lines`, `bill.pay`;
   - four fold-only shared instances: `ui.table`, `ui.interact`, `till.bill`, `till.menu`.

   Around it: pure libraries `lib/ui/*`, generic modules `lib/mod/ui/*`, and one driver `lib/drv/display` with an
   input half and a display half [P].
2. **Frame path.**
   - At a refresh, the driver pushes each discrete input as its own `ui.input`, then one `ui.vsync`.
   - Each input step decides on state that includes every earlier input's consequences.
   - In the vsync step, `screen.view` is the only writer of table deltas and ends with `ui.table_set`.
   - `ui.paint` lays out and emits in C, and stores the display list as slot deltas.
   - The driver uploads the dirty slots, runs the fixed bin and raster, and answers with the digest of what it
     uploaded.
3. **Figures [E].**
   - **Per tap: 3,208 B, 3 groups, 6 fsyncs.** Wait ticks add about 0.5 group a tap on average.
   - Per frame: 1 group, 2 fsyncs.
   - Demo day: **21.3–35.4 MB, about 22,760 groups, 45,520 fsyncs**.
   - **Start-step bound: 1,475,528 B**, the largest; reservation 1,475,608.
4. **Blocking:**
   - the BV1 question (§R.2) and the BI2 list (§R.3), for the wave-5 lead and the owner;
   - the D22 reading for a stopped host (§5.3);
   - M6 for wasm;
   - file format 2 for every byte figure.

## R. Lead rulings for this revision

| Ruling | Designed as | Where |
|---|---|---|
| **UR5** (B4) | `ui.paint` runs `lib/ui/layout` and `lib/ui/emit` in C and stores the display list as deltas of fixed slots in its own selector `ui.dlist`. Slots: node *i* owns prims 4*i*..4*i*+3, hit row *i* and a fixed glyph range. The driver uploads and answers `ui.presented {frame, dlist_digest}` | §2.3 |
| **UR6** (B2) | Paced by the display. Refinement: paint handles `ui.table_set`, the view's last emit in the vsync step, because "Y's handler sees X folded but none of X's children" [F `plan/wave5/runtime.md:4208-4209`]; a handler does not see records emitted by its own call or later. One writer of table deltas per step | §2.3 |
| **UR7** (B1) | `ui.pointer`'s handler decides against `ui.dlist`'s hit rows; `ui.interact` is shared and fold-only; the fold of `ui.input` records only that it was seen | §2.4 |
| **UR8** (B3), as amended by UR10 | One emitting call per step for each delta kind, with `most` equal to the events of a full table (nodes 7, strings 2, tracks 1; prims 9, hits 2, glyphs 2, regions 1). `most` = 1 cannot express a full table: 682 rows fit an event [F `lib/rt/evcontract/evcontract.h:13-14`]. Bounds pinned (§2.5) | §2.5 |
| **UR9** (B5) | Clock values go only into the recorded-only `ui.timing` | §R.3 |
| **UR10** (N-B1) | **One discrete input per `ui.input`.** The driver frames the OS stream: each press, release, key and text code point is its own `ui.input`, in OS order. Pointer moves are coalesced into the next discrete record, or into one move-only record a refresh. Each input is a step, so each activation's handler sees every earlier activation's records folded. Burst: at most **32** `ui.input` a refresh; more are held per D22 and go in the next turn. `inbox_inputs` = **40** entries (§2.5). Tests: `two_pay_taps_in_one_refresh_make_one_sale`, `plus_one_twice_in_one_refresh_adds_two`, `five_then_enter_in_one_refresh_tenders_five` | §2.3, §2.8 |
| **UR11** (N-M4) | Text is `ui.input {what = TEXT}`: one UTF-8 sequence of at most 4 bytes in `code`, its length in `flags`. The driver splits OS text at every byte that is not a continuation byte, which is framing, not decoding. The module decodes and replaces. `ui.text` is dropped. Test: text, Backspace and Enter interleaved in one refresh | §4.3 |
| **UR12** (N-M1) | At `rt.started`, `ui.paint` only settles its wait and marks the next show full (`ui.fault {START}`). `screen.view` handles `rt.started` like a vsync: it diffs and always ends with `ui.table_set {START}`. Paint's `table_set` handler makes **the one show** of the start step. `C(rt.started)` = **1,475,528**, pinned | §2.5, §5.1 |
| **UR13** (N-M2) | A region's epoch moves on **any change of a hit row** in it: rect, clip, key, flags, visibility. Prims alone do not move it, so a press highlight never makes the tap up stale. Each input carries `frame_oldest`, the oldest frame that may still be on screen. Test: `same_rects_new_keys_make_a_tap_stale` | §2.4 |
| **UR14** (N-M3, N-M8) | No periodic wake (BQ3 [F `plan/wave5/rulings.md:1614-1615`]). The wait is open while any show is unanswered. Any `ui.presented` with frame ≥ the oldest awaited answers it, and the countdown resets on every answer (D18 form), so the deadline counts only silence and a long drag never faults. A tick that finds the wait open posts the next wake (BI3). `wake_pending` is cleared at `rt.started` and recomputed. While the display is marked failed, `ui.pointer` answers every input with `ui.input_refused {DISPLAY}` | §5.1 |
| **UR15** (N-M5) | The driver decides nothing. "Host stopped" is the host's own state, which the root hands to the driver. The out-of-service scene is a display list baked at build time from a config entry. Input while stopped follows D22: hold, read nothing, push in order later; it is refused as stale when it goes in. Every re-seal is a recorded-only `ui.device`, capped at 3 in a row, then `GIVE_UP`. The BV1 question lists every driver behaviour | §R.2, §5.3 |
| **UR16** (N-M7) | BI2 list of five readers: display monotonic port, fence/acquire deadline, OS input stamps, GPU timestamps, JS clocks. Before the BV1 and BI2 rulings only pure libraries and the offscreen harness are built (U1–U3); the driver's clock-reading and dlist-reading parts wait | §R.3, §7 |
| **Menu wants** (review-2 m7) | `screen.view` handles the routed `pos.change_applied` (another system's entry, named through a slot, as `desk.desk` does [F `runtime.md:4229-4231`]) with one emit row, `ui.frame_wanted`. `till.menu` folds the same record. A plan test checks that every kind folded by a selector `screen.view` reads has a handler that posts `ui.frame_wanted` | §2.3 |
| **Consistency** (review-2 m1, m2, m13) | `ui.dlist` is `ui.paint`'s own selector in subsystem `ui`, not shared, because its wait lives there (AE1). One group holds a refresh's input steps and its vsync step. The task numbers are this file's §7. `ui.md` follows all three | §2.3, §7 |

**Why the till's modules may handle `ui` kinds** [F]:
- A system module names its system's other subsystems' kinds absolutely; only internal kinds are refused
  (`runtime.md:4229-4231,4420`).
- Precedent: `notify_ask` handles `mcp`'s `MCP_CALL_REQUEST_4` (`systems/front/system/front_system.c:45-46`).
- Generic modules bind another subsystem's kind only for folding (`runtime.md:1154`).

So the generic `ui.*` modules handle only `ui` kinds, and every `ui` kind another subsystem touches is external.

### R.2 The BV1 question, with everything the driver does (for the wave-5 lead and the owner)

BV1 rejected, for HTTP, "a driver that renders" and "a derived output that is not stored"
[F `plan/wave5/rulings.md:1720-1730`]. That reply was composed from rows **and** from `mcpserve.pending` ids, so the
driver would have decided. Below is every behaviour of `lib/drv/display`, with why it is I/O, not a decision [P].

| # | Behaviour | Input it uses | What it produces | Why it is not a decision |
|---|---|---|---|---|
| 1 | Writes the dirty slot bytes from delivered `ui.prims`/`ui.hits`/`ui.glyphs`/`ui.regions` into its mirror | stored records | device memory | a copy |
| 2 | **Full upload**: reads committed `ui.dlist` through the root's reader when `full`, at start, after a re-seal, or on `base_frame ≠ last + 1`; answers with the frame it read | the stored selector | device memory | the D1 pattern [F `plan/wave5/host.md:119`], here for a display list, not the edge's keys |
| 3 | Computes `dlist_digest` over the mirror with `lib/ui/digest` | its inputs | `ui.presented` | a checksum of what it was given, never of pixels |
| 4 | Runs one fixed GPU program (bin, summarise, raster), recorded once | the mirror | pixels | a codec: no module reads pixels |
| 5 | Presents FIFO at a vblank; pushes `ui.vsync` at a refresh only when wanted or with input, and only after the previous `ui.show` was delivered | device timing | `ui.vsync` | pacing from the device |
| 6 | Shows the **baked out-of-service display list** while the root reports the host stopped | host state from the root; a constant | pixels | a fixed mapping of the host's own state to a constant, like a socket driver that stops accepting |
| 7 | **Re-seals** on a fixed list of `VkResult`s (`OUT_OF_DATE`, `SURFACE_LOST`, `DEVICE_LOST`, fence timeout), at most 3 in a row; each pushes a recorded-only `ui.device`; then `GIVE_UP` and answers every show with `ui.presented {NO_DEVICE}` | `VkResult` | `ui.device`, `ui.presented` | a fixed table, recorded; the CPU fallback is `ui.paint`'s decision |
| 8 | Runs the CPU raster (`lib/ui/raster`) on the same mirror when `ui.show.path = CPU`, and blits | the mirror | pixels | the same output device, another codec |
| 9 | Frames OS input: one discrete event per `ui.input`, coalesces moves, splits UTF-8 at lead bytes, stamps `frame_oldest`; holds per D22 | OS events | `ui.input` | framing, like the socket driver's |
| 10 | Reads clocks for `ui.timing` and the fence deadline (§R.3) | clock ports | `ui.timing` (recorded only) | no module reads it |

**The question.**
1. Do behaviours 1–10, with the display list, the out-of-service scene and every re-seal stored or recorded, and
   only pixels unstored, satisfy BV1's two conditions?
2. Is behaviour 2 an accepted use of the D1 reader?

### R.3 The BI2 list (for the wave-5 lead to rule on)

BI2 asks the design to name every reader of a clock other than the clock driver, before code changes
[F `rulings.md:1271-1275`]. [P]:

| # | Reader | Source | Use | Where the value goes | Why it may stay |
|---|---|---|---|---|---|
| 1 | display half | `ports_clock_t` monotonic, the replaceable port of BQ2 | present times, vblank intervals, late frames | `ui.timing` only | diagnostics; `simclock` in hostsim |
| 2 | display half: fence and acquire deadline | the same port | ends a wait on the GPU and starts a re-seal | `ui.device` (recorded only) | an I/O deadline, like BQ2's socket, HTTPS and TLS deadlines [F `rulings.md:1611-1612`] |
| 3 | input half | OS event stamps (X11 `time`, evdev `input_event.time`, DOM `timeStamp`) | input-to-present latency | `ui.timing` only | data in OS events; hostsim scripts them |
| 4 | GPU timestamps | device timestamp queries (`vkCmdWriteTimestamp`), a device clock | raster time | `ui.timing.gpu_raster_max_us` | recorded only |
| 5 | JS drivers | `performance.now()` behind `simple_port.clock_now_ms`, and `Date.now()` behind `wall_now_utc`, both replaceable (build.md:157-160); rAF and DOM stamps | 1, 2 and 3 in the browser | as above | the same port model; the Chrome harness scripts them |

The proof that no logic depends on them:
- `ui.timing` and `ui.device` are `EV_RECORDED_ONLY`, so they are exempt from "every emitted kind has a consumer"
  [F `runtime.md:605,4427`].
- A plan test asserts that no handler or fold row names them.
- `ui.input` and `ui.presented` carry no time.
- The step stamp is unchanged [F `runtime.md:75`].

## 1. Facts this revision builds on

| Fact | Source |
|---|---|
| Caps: 5 subsystems, 20 instances, 8 shared instances; 16 emit rows, `most` ≤ 64; fixed part ≤ 256 B | [F `lib/rt/evdecl/evdecl.h:19-27`] |
| Payload ≤ 65,504 B; a record is 48 B + payload padded to 8; COMMIT 40 B; routed +16 | [F `evcontract.h:13-14`; `evdecl.h:46-47`] |
| A records tail needs one `EV_TAIL_COUNT` and no part role; a text tail needs a part field; with a tail, `fixed_bytes % 8 == 0` | [F `runtime.md:605,757`] |
| Handlers run first, then folds; FIFO = breadth first = seq order | [F `runtime.md:40,66`] |
| `C(k) = rec(k) + Σ most × C(j)`; a refusal 80 | [F `runtime.md:4446-4451`] |
| P714: a strict step reserves its start kind's bound + 80 (BN3 superseded) | [F `lib/rt/evstep/src/evstep_run.c:29-34`] |
| Push mark: `reserve_bytes ≥ inbox_inputs × step_bytes` | [F `host.md:100`] |
| AE1: an input's fold records only that it was seen; no re-emit in an answer step; deadlines are seconds left, lowered by `1 + missed` at each tick and judged by the handler with the fold's function | [F `host.md:108,136`] |
| D22: "A driver never drops an input." On `FULL` it holds it and pushes it again first; while holding, the socket driver reads nothing | [F `host.md:140`] |
| Waits settle at `rt.started` and at a deadline | [F `runtime.md:5202`] |
| BI1/BI3/BI4: ticks answer wakes; no built-in schedule; a wait never open without a wake pending. BQ3: no periodic wake | [F `rulings.md:1267-1286,1614-1615`] |
| A tick record is 56 B | [F `perf.md:166`] |
| BS2: may-wait kinds are ready with another group or after 1,000 ms; a second waiting entry makes the first ready | [F `rulings.md:1650-1656,1687-1691`] |
| The loop sets `low_space` from the host's figures, and a driver sees it at its turn; host results include `EVHOST_POISONED`, `EVHOST_FULL`, `EVHOST_LOW_SPACE` | [F `lib/drv/loop/README.md:92-100`; `lib/rt/evhost/evhost.h:29,43-44`] |
| Root reader `evhost_state` | [F `evhost.h:178`; `host.md:119`] |
| Scopes: `lib/drv` checked; `lib/io` exempt; no `lib/ui` anywhere; applications as `[[application]]` | [F `tools/evscopes.toml:6-21,38-41`] |
| `ports_kfs_ops_t`: `read_all`, `read_at`, `truncate`, `replace`, `append_sync`, `list`, `remove` (durable), `free_bytes`; lock port `acquire`/`release` | [F `lib/base/ports/ports.h:189,193-202,256-257`] |
| Money's external `pos` facts: `pos.change_set`, `pos.change_named`, `pos.change_applied`, `pos.change_failed` | [F `systems/money/pos/catalog/pos_change_entries.c:49-64`] |

## 2. The frame path

### 2.1 Model [E]

Demo POS screen of 98 nodes. A day:
- open 12 h;
- 600 sales of 8 taps: 4,800 taps;
- 100 drags of 0.6 s at 60 Hz: 3,600 frames;
- 1,200 screen switches;
- 720 minute labels.

### 2.2 Options

| | **Adopted (UR5)** | rev-1 (a′): driver lays out | (d) derive, store hashes | (b) whole table a frame |
|---|---|---|---|---|
| Day [E] | **21.3–35.4 MB** | 10.4–17.8 MB | about 6 MB | 141–280 MB |
| Status | ruled | withdrawn (B4) | BV1 precedent | bytes |

### 2.3 The flow [P]

1. **One turn of the driver at a refresh** pushes:
   - `ui.timing` (if due; not may-wait);
   - each discrete input as `ui.input {frame_oldest, what, ...}`, at most 32, in OS order;
   - then `ui.vsync`, if a want or an input came and the previous `ui.show` was delivered.

   During a drag with no discrete event, one move-only `ui.input` is pushed a refresh.
2. **Each input step.**
   - `ui.pointer` decides (§2.4) and emits at most one of each decision, plus `ui.frame_wanted`.
   - `bill.lines`, `bill.pay` and `screen.nav` handle `ui.activate` by absolute kind, emit their facts and a want.
   - Folds follow. The next input's step sees all of it.
3. **The vsync step, view part.** `screen.view` handles `ui.vsync`:
   - it builds the table in scratch from `till.bill`, `till.menu`, `ui.interact` and `ui.table`;
   - it diffs and emits `ui.nodes`, `ui.strings` and `ui.tracks`;
   - it emits `ui.table_set` when something changed, or when `ui.table.digest ≠ ui.table.painted`; otherwise it
     emits nothing.
4. **The vsync step, paint part.** `ui.paint` handles `ui.table_set`.
   - If the table digest equals the last painted one and no full show is marked, it emits nothing.
   - Otherwise it runs C layout and C emit, diffs against `ui.dlist`, and emits the changed `ui.prims`, `ui.hits`,
     `ui.glyphs` and `ui.regions`, then `ui.show {frame = dlist.frame + 1, base_frame, digest, table_digest, path,
     full}`.
   - It posts `clock.wake {5}` if it opens the wait and no wake is pending.
   - The `ui.dlist` fold advances the frame. A numbering mismatch adds to a saturating `numbering_faults` counter in
     the part (a fold cannot refuse); a test asserts it stays 0.
5. **Commit.** One group holds the refresh's input steps and the vsync step: 2 fsyncs. The outlets are then
   delivered.
6. **The driver.**
   - It drops each want whose seq is below a delivered `ui.show`.
   - It applies the deltas (behaviour 1) or does a full upload (behaviour 2), runs bin and raster, and presents.
   - It pushes the may-wait `ui.presented {frame, dlist_digest, status}`.
7. **Answer step.** `ui.paint` emits `ui.shown` (digest equal) or `ui.fault`. The fold of `ui.presented` records
   only that it was seen.
8. **Other wants.**
   - The routed `pos.change_applied` (menu) → `screen.view` posts a want.
   - The minute label → `screen.clock` posts a want.
   - `ui.surface` → `ui.paint` posts a want.

### 2.4 Hit tests against what the user saw [P]

- Every node has a region: its top-level part, at most 32.
- `ui.dlist` keeps:
  - per region, `epoch[r]`: the frame of the last change to **any hit row** in it (rect, clip, key, flags,
    visibility);
  - `cover_frame`: the last frame that added, removed or reordered a region, or changed the viewport or tracks.
- An input naming `frame_oldest` = *f* is decided on the current hit rows only if `f ≥ cover_frame` and
  `epoch[r] ≤ f` for the hit region *r*; otherwise the pointer emits `ui.stale`.
- *f* is the oldest frame that may still be visible. The rule is monotone in *f*, so being conservative only refuses
  more.
- A changed key at the same rect, such as a new product category, moves the epoch, so a tap aimed at the old
  product is stale.
- A press highlight changes prims only, so the matching up is not stale.
- `frame_oldest = 0` means "no application frame on screen", for example the out-of-service scene, and is always
  stale.
- While `ui.dlist.failed` is set, every input gets `ui.input_refused {DISPLAY}`.

### 2.5 Step bounds and reservations (pinned as test expectations) [E]

Largest records: `ui.nodes` 65,528 (682 rows), `ui.strings` 65,552, `ui.tracks` 32,824, `ui.prims` 65,528
(2,046 slots), `ui.hits` 65,552 (2,729), `ui.glyphs` 65,552 (32,748), `ui.regions` 568, `ui.show` 80.

| Start kind | Bound (B) | Reservation (+80) | How |
|---|---|---|---|
| `rt.started` | **1,475,528** | 1,475,608 | 56 + view (7·65,528 + 2·65,552 + 32,824 + `C(ui.table_set)`) + paint `ui.fault` 64 + `screen.clock` wake 56 |
| `ui.vsync` | 1,475,408 | 1,475,488 | 56 + the same view part |
| `ui.table_set` (inside both) | 852,728 | — | 64 + 9·65,528 + 2·65,552 + 2·65,552 + 568 + show 80 + wake 56 |
| `ui.input` | 1,432 | 1,512 | 72 + press, focus, caret, scroll 4·64 + edit 312 + stale 64 + refused 64 + want 56 + `C(ui.activate)` 608 |
| `ui.activate` (inside) | 608 | — | 64 + `bill.lines` (2·72 + 56) + `screen.nav` (64 + 56) + `bill.pay` (routed `till.sale_closed` 96 + `bill.paid` 72 + want 56) |
| `ui.presented` | 248 | 328 | 64 + shown 64 + fault 64 + wake 56 |
| `ui.surface_seen` | 184 | 264 | 64 + surface 64 + want 56 |
| `clock.tick` | 432 | 512 | 56 + paint (fault 64 + show 80 + wake 56) + `screen.clock` (minute 64 + want 56 + wake 56) |
| routed `pos.change_applied` | rec + 16 + 56 | | `screen.view`'s want |
| `ui.timing`, `ui.device` | 96, 64 | | no handler |

- **The test** `the_till_step_bounds_are_pinned` takes every handler from the plan, not a hand list.
- **Settings [P]:**
  - Till `step_bytes` = 2,097,152;
  - group 4,194,304 B and 48 steps: 32 inputs, a vsync and the others;
  - **`inbox_inputs` = 40 entries**: 32 `ui.input`, plus `ui.vsync`, `ui.presented`, `ui.timing`, `ui.device`,
    `ui.surface_seen`, `clock.tick`, a routed `pos` record and one spare.
- **Push mark D.** As written today (`host.md:100`), D = 40 × 2 MiB = **80 MiB** of free space kept for Till. That is
  acceptable on a till's disk but large.
- **Proposal to the wave-5 lead:** compute D per entry from P714 bounds: 32 × 1,512 + 1,475,608 + the rest ≈
  **1.6 MB**.
- **States [E]:** `ui.dlist` 590 KB, `ui.table` 492 KB, paint scratch about 0.7 MB.

### 2.6 Bytes and syncs [E]

| Item | Records | Bytes | Groups |
|---|---|---|---|
| tap down | input 72, press 64, want 56 · vsync 56, 1 node 152, table_set 64, 1 prim 88, show 80 · COMMIT 40 · presented + shown 128 (ride along) | 800 | 1 |
| tap up | input 72, press 64, activate 64, 2 bill records 144, 2 wants 112 · vsync 56, 7 nodes 728, strings 96, table_set 64, 10 prims 376, 7 hits 224, 30 glyphs 120, show 80 · COMMIT 40 · presented + shown 128 · lone report group 40 (m6) | 2,408 | 2 |
| **per tap** | | **3,208** | **3 = 6 fsyncs** (per frame 1 group = 2 fsyncs, 5.2 ms) |
| drag frame | move-only input 72, scroll 64, want 56 · vsync, 1 node, table_set, 1 region, 2 prims, 1 hit, 10 glyphs, show · COMMIT · presented + shown | 1,064 | 1 |
| minute label | tick, minute, want, wake, COMMIT · vsync step · lone report group | 1,064 | 3 |
| screen switch, extra | resident 2 nodes, 2 regions / rebuilt 60 nodes, 600 B text, 150 prims, 60 hits, 300 glyphs | 280 / 12,032 | 0 |
| `ui.timing` | ≤ 1 a second of activity, about 6,000 × 96 | 0.58 MB | 0 |
| wait ticks (§5.1) | about 2,600 × (tick 56 + COMMIT 40 + wake 56) | 0.40 MB | 2,600 |
| **day** | taps 15.4, drags 3.8, labels 0.8, switches 0.3–14.4, timing and ticks 1.0 MB | **21.3–35.4 MB** | **≈ 22,760 ≈ 45,520 fsyncs** |

- A 60 Hz drag through the model's whole 12 h day costs 2.8 GB and 120 fsyncs/s (a 24 h day would be 5.5 GB).
- Latency: last input of a refresh → commit 5.2 ms → present at the next vblank.
- UR10 adds no group, because a refresh's inputs and its vsync share one group. It only saves 8 B an input over
  revision 2's 1-record tail.

### 2.7 Why Till and not Front (unchanged)

A tap through Front would take three committed groups, so 6 fsyncs before a frame against 2 inside Till.
Money is at the subsystem cap [F `docs/architecture.md:156`].

### 2.8 Input framing and time [P]

- **Framing (UR10, UR11).** `what` values:
  - DOWN, UP, CANCEL;
  - KEY: a fixed layout-independent code set: Enter, Backspace, Delete, arrows, Esc, Tab;
  - TEXT: one UTF-8 sequence;
  - MOVE: move-only, at most one a refresh, carrying the latest position.

  A move before a discrete event goes into that event's `x, y`, with `coalesced` counting the merged moves.
- **Bursts.** Above 32 a refresh, and on `FULL`, the driver holds per D22 and reads nothing further from the OS
  until the held input goes in. Nothing is dropped by the driver.
- **Time.** Modules see only the step stamp and `clock.tick`. There is no animation in v1. Toasts, dimming and idle
  lock use `clock.wake`.

## 3. Placement

### 3.1 The tree [P; lines without tests]

| Part | Path | Role | Lines |
|---|---|---|---|
| lib | `lib/ui/{node,build,layout,hit,check,text,digest}` | rows, builder with the static index plan, integer layout, hit on hit rows, invariant masks, UTF-8 with replacement, canonical digests | 2,950 |
| lib | `lib/ui/{emit,bin,raster,font}` | node + rect → 4 prims + hit row + glyphs; C twin of bin; CPU raster; atlas | 1,950 |
| catalog | `lib/mod/ui/catalog` | library catalog `ui` (§4), lock | 400 |
| generic | `lib/mod/ui/table` | shared fold-only → `ui.table` (nodes, text, tracks, viewport, epoch, `painted`) | 450 |
| generic | `lib/mod/ui/interact` | shared fold-only → `ui.interact` (press, focus, caret, scroll, edit buffer) | 350 |
| generic | `lib/mod/ui/paint` | handles `ui.table_set`, `ui.presented`, `ui.surface_seen`, `clock.tick`, `rt.started`; own selector `ui.dlist` (slots, frames, epochs, digest, wait, `failed`) | 1,300 |
| generic | `lib/mod/ui/pointer` | handles `ui.input`; reads `ui.dlist`, `ui.interact`, `ui.table` | 1,100 |
| driver | `lib/drv/display` | the `drv` with input and display halves; behaviours 1–10 of §R.2; the last driver | 1,100 |
| io | `lib/io/vkdev` | Vulkan 1.2 under SC rules, loader linked, `pipetab` (the generated create-info table), `vkdrv` in the root's static block; **into `limits.checked`** (review-2 m6) | 1,500 |
| io | `lib/io/surface` | fixed-size X11 window first, KMS later; into `limits.checked` | 600 |
| system | `systems/till/system` | subsystems `ui`, `screen`, `bill`; 4 shared instances; inputs, outlets, `step_bytes`, `inbox_inputs` 40; the out-of-service scene config | 200 |
| shared | `systems/till/shared/{menu,bill}` | fold-only mirrors | 750 |
| screen | `screen.view`, `screen.nav`, `screen.clock`, `screen_parts` | the vsync handler and `pos.change_applied` wants; nav; minute label; part builders | 900 + 300 + 200 + 1,200 |
| bill | `bill.lines`, `bill.pay` | activations → bill facts; pay → routed `till.sale_closed` | 1,500 |
| app | `apps/uidemo` | application, root, Money stand-in, the build rule baking the out-of-service display list | 250 |

- **Caps:** 3 of 5 subsystems, at most 3 instances each, 4 of 8 shared instances.
- **Scope lines.** The UI lead writes them on the integration branch `ui` (the plan branch is now `ui-plan`); the
  wave-5 lead accepts or edits them when `ui` merges into `wave5` (build.md:419-428):
  - `lib/ui` in `module_may_use`, `view_may_use` and `driver_may_use`;
  - `lib/ui`, `lib/io/vkdev` and `lib/io/surface` in `limits.checked`;
  - an `[[application]] uidemo`.

```mermaid
flowchart TB
    subgraph TILL["system till (apps/uidemo)"]
        SH[("shared fold-only: ui.table · ui.interact · till.bill · till.menu")]
        subgraph UI["subsystem ui (generic)"]
            PTR["ui.pointer: one input a step → press/focus/caret/scroll/edit/activate/stale/refused"]
            PAINT["ui.paint: C layout + emit → slot deltas, ui.show; own selector ui.dlist (frames, epochs, wait, failed)"]
        end
        subgraph SCR["subsystem screen"]
            VIEW["screen.view: on ui.vsync / rt.started the only table writer → ui.table_set; pos.change_applied → want"]
            NAV["screen.nav"]
            CLKM["screen.clock"]
        end
        subgraph BILL["subsystem bill"]
            LINES["bill.lines"]
            PAY["bill.pay"]
        end
    end
    MONEY["system money (stand-in)"]
    subgraph DRV["drivers"]
        DIS["lib/drv/display: input half (framing, D22 hold) + display half (upload, fixed bin+raster, present, baked OOS dlist, capped re-seal)"]
        CLK["lib/drv/clock"]
    end
    ROOT["root: host state (low_space, poisoned, closed) and the ui.dlist reader"]
    LIBS["lib/ui"]
    DIS -->|ui.input ×n, ui.vsync, ui.presented, ui.surface_seen, ui.timing*, ui.device*| TILL
    TILL -->|outlets: slot deltas, ui.show, ui.frame_wanted| DIS
    ROOT -.host state, reader.-> DIS
    CLK <-->|clock.wake / clock.tick| TILL
    TILL <-->|pos facts in, sale_closed out| MONEY
    VIEW -.-> LIBS
    PAINT -.-> LIBS
    PTR -.-> LIBS
    DIS -.raster, digest.-> LIBS
```

`*` marks recorded-only kinds.

## 4. Catalog entries [P]

The form is that of `lib/mod/clock/catalog/clock_catalog.{h,c}`. The `ui` library catalog is listed by the till's
`ui` subsystem. Every kind is external. `clock` is listed whole.

| Entry | Use | Fixed part | Tail | Largest |
|---|---|---|---|---|
| `ui.input` | input; `ui.pointer` | `frame_oldest u32, what u8, pointer u8, mods u16, x i16, y i16, code u32, coalesced u16, flags u16, reserved u32` (24) | — | 72 |
| `ui.vsync` | input; `screen.view` | `vblank u32, reserved u32` (8) | — | 56 |
| `ui.presented` | input, **may wait**; `ui.paint` | `dlist_digest u64, frame u32, status u8 (OK, NO_DEVICE), path u8, reserved u16` (16) | — | 64 |
| `ui.surface_seen` | input; `ui.paint` | `width u16, height u16, scale_q8 u16, format u16, generation u32, program u32` (16) | — | 64 |
| `ui.timing` | input, **recorded only** | `first_frame u32, frames u32, mono_ns u64, interval_max_us u32, late u32, os_stamp_ms u64, input_to_present_max_us u32, gpu_raster_max_us u32, upload_bytes u32, reserved u32` (48) | — | 96 |
| `ui.device` | input, **recorded only** | `reason u8 (RESEAL, GIVE_UP, OS_DROPPED, HELD), count u8, path u8, reserved u8, vk_result i32, frame u32, held u32` (16) | — | 64 |
| `ui.frame_wanted` | outlet | `reason u16, reserved[6]` (8) | — | 56 |
| `ui.press`, `ui.focus`, `ui.caret`, `ui.scroll` | `ui.pointer` → `ui.interact` | `key u32, node u16, region u8, phase u8, frame u32, x i16, y i16` (16) | — | 64 |
| `ui.activate` | `ui.pointer` → bill, screen | `key u32, value i32, frame u32, node u16, action u8, pointer u8` (16) | — | 64 |
| `ui.edit` | `ui.pointer` → `ui.interact`, apps | `key u32, caret u16, bytes u16 (part ≤ 256)` (8) | valid UTF-8 | 312 |
| `ui.stale`, `ui.input_refused` | `ui.pointer`, recorded only | `frame_seen u32, frame_now u32, what u8, reason u8 (STALE, OUT_OF_SERVICE, DISPLAY), reserved u16, x i16, y i16` (16) | — | 64 |
| `ui.nodes` | `screen.view` → `ui.table` | `count u16 (COUNT ≤ 682), flags u16, reserved u32` (8) | 96 B: `index u16, op u8, flags u8, node 84, key u32, text_off u32` | 65,528 |
| `ui.strings` | → `ui.table` | `offset u32, bytes u32 (part ≤ 65,488), reserved u64` (16) | text patch | 65,552 |
| `ui.tracks` | → `ui.table` | `first u8, reserved u8, count u16 (COUNT), reserved u32` (8) | 128 B | 32,824 |
| `ui.table_set` | `screen.view` → `ui.paint`, `ui.table` | `digest u64, nodes u16, flags u16 (START), epoch u32` (16) | — | 64 |
| `ui.surface` | `ui.paint` → `ui.table` | `width u16, height u16, scale_q8 u16, status u8, reserved u8, epoch u32, generation u32` (16) | — | 64 |
| `ui.prims` | `ui.paint` → `ui.dlist`; outlet | `count u16 (COUNT ≤ 2,046), reserved[6]` (8) | 32 B: `slot u16, op u8, region u8`, prim 24, `reserved u32` | 65,528 |
| `ui.hits` | same | `count u16 (COUNT ≤ 2,729), reserved[6]` (8) | 24 B: `node u16, region u8, flags u8, key u32, rect i16×4, clip i16×4` | 65,552 |
| `ui.glyphs` | same | `first u32, count u16 (COUNT ≤ 32,748), reserved u16` (8) | u16 ids | 65,552 |
| `ui.regions` | same | `count u16 (COUNT ≤ 32), reserved[6]` (8) | 16 B: `region u8, flags u8, reserved u16, dx i16, dy i16, epoch u32, reserved u32` | 568 |
| `ui.show` | `ui.paint` → `ui.dlist`, `ui.table`; outlet | `digest u64, table_digest u64, frame u32, base_frame u32, path u8, full u8, reserved[6]` (32) | — | 80 |
| `ui.shown`, `ui.fault` | `ui.paint` → `ui.dlist` | `frame u32, reason u8 (DIGEST, NO_ANSWER, NO_DEVICE, START, DEAD), failures u8, path u8, rung u8, digest_seen u64` (16) | — | 64 |

Reused entries: `clock.wake`, `clock.tick`, `rt.started`, `rt.step_refused`, and the routed `pos.change_applied`.

### 4.1 Stable slots

- The index plan of `screen_parts` gives each part a fixed range and capacity:
  - header 0–31;
  - grid 32–543;
  - bill 544–1,055;
  - pay 1,056–1,311;
  - modal 3,584–4,095.
- Parts are hidden by a flag and never renumbered.
- Each node has a fixed text and glyph range, so deltas stay local.

### 4.2 Canonical digests

- **Table digest**, in this order:
  - viewport, scale, epoch;
  - tracks;
  - each live node in index order, with its own text bytes.
- **Display-list digest**, in this order:
  - viewport;
  - regions;
  - for each node *i*: hit row *i*, prims 4*i*..4*i*+3, its glyph range.
- Per-node CRC-32C in state, so a frame hashes about 20 KB.
- One function in `lib/ui/digest`, called by paint and by the driver.
- Test: equal digests for every frame of every scenario under hostsim.

### 4.3 Text: UTF-8 and Cyrillic

- **The input.** Text is UTF-8 sequences in `ui.input {TEXT}` (UR11).
  - `lib/ui/text` decodes, replacing each maximal invalid subpart with U+FFFD; `ui.pointer` applies the result to
    the focused field.
  - The pointer decides: insert at the caret, or refuse non-digits in a numeric field. `ui.edit` stores valid
    UTF-8 only.
- **The atlas.** DejaVu Sans Mono (it has Cyrillic). It covers:
  - U+0020–007E and U+00A0–00FF;
  - U+0400–045F, including Ѝ/ѝ;
  - „ “ – — € №, "…" (U+2026, which truncation draws) and U+FFFD (which the decoder produces).

  That is **295** u16 glyphs (the build agent re-probes the exact atlas size). There is no shaping or combining, and Bulgarian needs neither.
- **Capacities** are in bytes and glyphs. Truncation happens at a code-point boundary with "…" and the overflow
  flag.
- **Tests:**
  - every byte string decodes to valid UTF-8 (fuzz);
  - text, Backspace and Enter interleaved in one refresh keep their order.

## 5. Host integration [P]

| Concern | How |
|---|---|
| Driver slots | clock, then `display` last; its input half blocks in `poll` for `drvloop_wait_ms` |
| Bindings | the 4 slot-delta outlets, `ui.show` and `ui.frame_wanted` → display; `clock.wake` → clock |
| One thread | acquire with timeout 0; the fence deadline is BI2 reader 2 |
| Host state | the root passes the driver a read-only status: the loop's `low_space` [F `lib/drv/loop/README.md:92-100`] and the last `evhost_run` result (`EVHOST_POISONED`, `EVHOST_REFUSALS`, `EVHOST_IO`, closed) |
| Vulkan | loader linked, N2 by the `symbols` policy, structs in caller storage (build.md §7.1) |

### 5.1 The ladder under V1, BI3 and BI4 (UR14)

**`ui.paint`'s part of `ui.dlist` holds:**
- `newest_shown`, `newest_answered`;
- `seconds_left`;
- `wake_pending`;
- `failures`, `path`;
- `failed`;
- `full_next`;
- **`await_ring`**: a ring of (frame u32, digest u64) for the unanswered frames, capacity `UI_AWAIT_CAP` = 4, the frames
  in flight (two on the device, one delivered to the driver, one in the host). `UI_AWAIT_CAP` is a cap row, tested at
  cap and at cap + 1: a fifth unanswered show evicts the oldest entry, whose answer then arrives late (R3-B1).

**The wait is open while `newest_answered < newest_shown`.**

| Event | Handler (decides) | Fold (own records, ticks per D18) |
|---|---|---|
| `ui.table_set` → show | emits `ui.show`; if the wait is closed and `!wake_pending`, posts `clock.wake {5}` | show: `newest_shown`, append (frame, digest) to `await_ring`, `seconds_left = 5` if the wait was closed; wake: `wake_pending = 1` |
| `ui.presented` for a frame in `await_ring`, digest equal to **that frame's entry**, status OK | `ui.shown` | `newest_answered = frame`, ring entries ≤ frame removed, `seconds_left = 5`, `failures = 0`, `failed = 0` |
| `ui.presented` for a frame older than every ring entry | nothing: a late answer is ignored | seen only |
| a ring frame whose digest differs from its own entry, or status `NO_DEVICE` | `ui.fault {DIGEST or NO_DEVICE}`, plus a wake if none is pending; **no `ui.show`** (host.md:108) | `failures + 1`, `failed = 1`, `full_next = 1` |
| `clock.tick` | computes the lowered count with the fold's function. If the wait is closed: nothing. If open with seconds left: posts `clock.wake {seconds_left}` (BI3). If it reaches 0 (5 s with **no answer at all**): `ui.fault {NO_ANSWER}` and a wake. If `failed` and `failures < 3`: `ui.show {full}`. If `failures = 3`: `ui.show {path = CPU, full}`. If `failures ≥ 6`: `ui.fault {DEAD}` and no more shows until `rt.started` | `wake_pending = 0`; `seconds_left −= 1 + missed`, saturating |
| `rt.started` | `ui.fault {START}` only (UR12) | waits closed, ring emptied, `wake_pending = 0`, `full_next = 1`; **`ui.fault {START}` does not set `failed`** (else every start would refuse input until the first answer); the view's `table_set` in the same step makes the one full show, which posts a wake |

- **Why a long drag never faults.** Every answer resets `seconds_left`, so the deadline measures silence, not the
  age of the oldest frame; and every answer is checked against its own frame's digest in `await_ring`, so an answer
  that lags one or two frames behind the current display list is not a mismatch (R3-B1).
- **The full upload** answers with the frame of the dlist it read, which is ≥ the awaited frame, so it closes the
  wait (review-2 m10).
- **While `failed`:** the screen may be frozen, so `ui.pointer` refuses every input with `ui.input_refused
  {DISPLAY}` (UR14).
- **Tests:**
  - host.md's three wait tests;
  - `a_mismatch_never_reshows_in_its_answer_step`;
  - `a_long_drag_with_lagging_answers_never_faults` (fuzz with frame runs of 10,000);
  - `a_tick_with_the_wait_open_posts_a_wake`;
  - `a_restart_clears_wake_pending_and_the_first_show_posts_one`;
  - the BI4 invariant `wait_open ⇒ wake_pending`, after every step of every fuzz run.

### 5.2 Size and resize

- **Till:** full screen at a designed size from `ui.paint`'s `initial`; other sizes are letterboxed.
- **Desktop:** phase 1 is a fixed-size X11 window. A later resize is a re-seal (a recorded `ui.device`, inside the
  cap), then `ui.surface_seen`. Paint emits `ui.surface` (epoch and `cover_frame` move) and a want.

### 5.3 Out of service (UR15)

- **Trigger:** the host's state from the root (§5 table), never a count of turns in the driver.
- **Scene: data.**
  - `systems/till/system` holds an out-of-service scene entry: a part list with the BG/EN texts.
  - A build rule in `apps/uidemo` runs a host tool built from `lib/ui/{build,layout,emit,text,digest}` and bakes it
    into a constant display list with its digest.
  - The root hands that list to the driver, which draws it like any list (behaviour 6). The driver holds no text.
- **Input, D22** ("a driver never drops an input"; on `FULL` it holds and pushes again first; the socket driver
  then reads nothing [F `host.md:140`]):
  - `LOW_SPACE`/`FULL`: the input half holds the refused input and reads nothing more from the OS, whose queues
    bound the backlog as the kernel's backlog does for the socket. When space returns, the held input goes in
    first, then the OS queue, each stamped `frame_oldest = 0`, so the pointer stores and refuses them as
    `ui.stale {OUT_OF_SERVICE}`. Nothing is acted on against the out-of-service screen, and nothing is lost by the
    driver. If the OS reports loss (evdev `SYN_DROPPED`), the driver pushes `ui.device {OS_DROPPED, count}`.
  - `POISONED`, `REFUSALS`, `IO`, closed: no push can succeed in this process. The driver holds and reads nothing;
    the OS queue goes with the process, like a dead server's socket backlog. **Question for the wave-5 lead:** is
    that a reading of D22 the lead accepts? It is not a drop by the driver.
- **Re-seal cap:** 3 in a row without a successful present. Each one pushes `ui.device {RESEAL}`; after the third,
  `ui.device {GIVE_UP}`, and every show is answered `NO_DEVICE`, so paint's ladder moves to the CPU path.
- **Tests:** one per stop reason; recovery with held input; the cap.

### 5.4 wasm (build.md §6.0, with review-2's corrections)

- **One `c_wasm` module.**
  - It holds the host core, `lib/ui` (layout, hit, check, emit, the dlist fold, CPU raster) and a web root.
  - Exports: `web_open`, `web_push`, `web_turn`, plus buffer accessors (input area, slot table and dirty ranges,
    glyph arena, CPU framebuffer).
- **Imports:** one synchronous module, `simple_port`, with exactly the ports:
  - kfs as `ports_kfs_ops_t`: `kfs_read_all`, `kfs_read_at`, `kfs_truncate`, `kfs_replace`, `kfs_append_sync`,
    `kfs_list`, `kfs_remove`, `kfs_free_bytes` (no `size`);
  - lock: `lock_acquire`, `lock_release`, `lock_held`;
  - clock: `clock_now_ms`; wall: `wall_now_utc`;
  - `random_fill`.

  These are the 14 functions of build.md:157-160, named after `lib/base/ports/ports.h`.

  Only the web root may declare `import_module` (a source rule), and `--expect-import` checks the table.
  `remove` must be durable (`ports.h:189`), so tombstones live in a two-slot file, not in memory (review-2 m3;
  build.md to match).
- **Storage.** OPFS sync handles in a dedicated Worker that owns the `OffscreenCanvas`. Files are pre-opened.
- **Browser durability (N-M6, owner decision D9) [P].**
  - The browser build is a **test and demo target only**: no routed `till.sale_closed`, and it refuses to run as a
    till until links and server acks exist.
  - `persist()` is absent in a Worker [F build.md §6.3].
  - There are no blobs.
- **Display.** Emit and the dlist fold run in wasm. JS uploads the dirty slots and runs bin and raster. The JS
  clocks are BI2 reader 5.
- **Replay determinism.** The Chrome harness scripts `wall_now_utc`, `clock_now_ms`, the refresh points and `ui.timing` (review-2 m4).
- **M6 before any wasm build:**
  - the gate's `mbedtls:sha256`;
  - the `evinbox` narrowing fixes (wave-5 lead);
  - the web root.

## 6. Reuse and additions

| Existing | Use | Change |
|---|---|---|
| `evtest_kit` bench | every till module; the burst tests of UR10 | none |
| `hostsim`, `simfs`, `evreplay` | whole-app runs, crash points, verify re-runs view, paint and pointer | a fake display driver (mirror + digest) |
| `tools/wave5-check.sh` | locks, borders, limits | the scope lines of §3.1 |
| fuzz | folds, handlers, `lib/ui/*`, UTF-8, the BI4 invariant | none |
| `perf_bench`, `attribute.py` | replaces §2.6 by measurements | UI roles |
| `evplan_step_bound` | §2.5's pinned table | none |

## 7. Order of work (task numbers for `ui.md`)

| Task [P] | What | Waits for |
|---|---|---|
| U1 | `lib/ui/{node,build,layout,hit,check,text,digest}` in C, fuzzed; equal to the Rust reference on ASCII scenes | the integration branch `ui` with the UI lead's scope lines (accepted by the wave-5 lead at merge into `wave5`) |
| U2 | `lib/ui/{emit,bin,raster,font}`, Latin + Cyrillic atlas, CPU goldens | U1 |
| U3 | `lib/io/vkdev` with `pipetab`, and an **offscreen harness** on lavapipe: no events, no clock port, no root reader; exit check C = GPU (bin) | U2 (the C bin twin); the gate's Vulkan sysroot and headers (outside Buck2 until then); the owner's go for its one real-GPU run |
| — | **The BV1 (§R.2) and BI2 (§R.3) rulings** | the wave-5 lead and the owner |
| U4 | `lib/mod/ui/*` on `evtest_kit`; pinned bounds; UR10–UR14 tests | U1, U2, the rulings |
| U5 | `lib/drv/display` (both halves; the clock and dlist readers) + the hostsim fake | U3, U4, the rulings, P751 |
| U6 | `systems/till` + `apps/uidemo` (its `[[application]]` line) with the Money stand-in and the baked scene | U4, U5 |
| U7 | web root + `c_wasm` core (phase D) | U6; M6; the phase-D gate items |
| U8 | JS drivers | U7; BI2 reader 5 |
| U9 | measured bytes and syncs; owner budget | U6; file format 2 |
| U10 | a real till linked to Money | links between machines |

Conflict rules: own branch and worktree; own application; nothing in `lib/rt`, `lib/drv/loop` or `lib/drv/clock`;
scope and gate edits by their owners.

## 8. Sequence: tap a product → frame presented [P]

```mermaid
sequenceDiagram
    participant OS as OS (X11)
    participant DR as display driver
    participant H as evhost (till)
    participant P as ui.pointer
    participant B as bill.lines
    participant V as screen.view
    participant PA as ui.paint
    participant F as event file
    participant C as clock driver
    OS->>DR: button up (x, y)
    Note over DR: refresh: previous ui.show delivered; frame_oldest = 41
    DR->>H: push ui.input {UP, frame_oldest 41}, then ui.vsync (one turn)
    H->>P: step 1 — ui.input
    P->>P: hit rows of ui.dlist: epoch[r] ≤ 41, cover ≤ 41, not failed
    P-->>H: ui.press(up), ui.activate {key 7}, ui.frame_wanted
    H->>B: ui.activate {key 7}
    B-->>H: bill.line_added, ui.frame_wanted
    Note over H: folds: ui.interact, till.bill
    H->>V: step 2 — ui.vsync (sees step 1 folded)
    V-->>H: ui.nodes, ui.strings, ui.table_set
    H->>PA: ui.table_set (every delta folded)
    PA-->>H: ui.prims, ui.hits, ui.glyphs, ui.show {42, base 41}
    Note over H: ui.dlist folds frame 42; wake {5} only if the wait was closed and none pending
    H->>F: ONE group: steps 1 and 2, COMMIT (2 fsyncs)
    H->>DR: outlets: slot deltas, ui.show 42, wants (dropped: seq < show)
    DR->>DR: write dirty slots, bin + raster, present at vblank, digest
    DR->>H: ui.presented {42, digest} (may wait: next group or 1,000 ms)
    H->>PA: equal → ui.shown 42 (wait closed, seconds reset)
    C-->>H: clock.tick 5 s later: wait closed → nothing, no new wake
```

Per tap, this diagram is group 2 (the up). The down is group 1, and the up's lone report is group 3.

## 9. Risks and what still blocks

1. **Syncs.** A frame is 2 fsyncs; a tap 6 (plus about 0.5 of a wait tick). A busy day is about 45,520 fsyncs
   against the idle target of 16,164; a drag is 120 a second. Target storage is unmeasured (owner D2, D8).
2. **Bytes.** 21.3–35.4 MB a demo day, about 40% of it the stored display list. File format 2 changes every figure
   (owner D1).
3. **Rulings:**
   - BV1 with the full behaviour list (§R.2);
   - BI2 with five readers (§R.3);
   - the D22 reading for a dead host (§5.3);
   - the push-mark size, 80 MiB as written or about 1.6 MB per-entry (§2.5).
4. **Wait ticks.** About 2,600 tick groups a day, from one wake per burst under BI4.
5. **Toolchain, wasm and the browser.** M6 changes, OPFS durability (browser = test and demo only), no Vulkan in the
   gate yet, real-GPU runs only with the owner's go.

## 10. Unchanged

These are unchanged:
- §2.7;
- the conflict rules;
- the reuse of `evtest_kit`, hostsim and the perf tools;
- Front's later `ui` subsystem.

## 11. Review findings → fixes

| Finding | Fix |
|---|---|
| B1, B2, B3, B4, B5 (review 1) | §R UR5–UR9; §2.3–§2.5; §R.2; §R.3 |
| M1–M4, M8, M11 (review 1) | §2.4, §4.2, §5.1, §4, §5.2, §5.3, §4.3 |
| **N-B1** | UR10: one discrete input per step; tests in §R |
| **N-M1** | UR12: one show in the start step; `C(rt.started)` pinned |
| **N-M2** | UR13: epoch on any hit-row change; `frame_oldest` |
| **N-M3** | UR14, §5.1 |
| **N-M4** | UR11: one ordered stream; `ui.text` dropped |
| **N-M5** | UR15, §R.2, §5.3 |
| **N-M6** | §5.4: browser as a test and demo target, owner D9 |
| **N-M7** | UR16, §R.3, §7 |
| **N-M8** | the periodic wake removed (§R UR14; §2.5 tick bound) |
| N-M9, N-M10 | `enforce-perf.md` and `ui.md`; this file gives §R, §2, §4 and §7 to regenerate from |
| review-2 m1, m2, m13 | §R "Consistency"; §7 |
| m3, m4, m5 | §5.4 |
| m6 | §3.1 |
| m7 | §R "Menu wants" |
| m8 | §2.5: every `ui.activate` handler |
| m9 | §2.3 step 4 |
| m10 | §5.1 |
| m11 | §R UR6 wording; per refresh, not per frame |
| m12 | header: base re-checked |
| m14 | §2.3 step 1 |
