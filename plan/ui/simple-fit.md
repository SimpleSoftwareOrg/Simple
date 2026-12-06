# How the UI fits Simple's wave-5 architecture (revision 2)

*2026-12-06 · read-only planning analysis · Simple read in `/data/simple-wt/W5` (branch `wave5`, tip adfba535 for
this revision). UI direction: `/data/simple-ui/REPORT.md` and `shaders/README.md`. Build and wasm facts:
`/data/simple-wt/UIPLAN/plan/ui/build.md` revision 2. Review: `plan/ui/review-1.md`. Nothing was built, and nothing
in W5 was touched.*

How to read this file. Every statement carries a tag:
- **[F `path:line`]** is a fact read in the code or plan. Paths are relative to `/data/simple-wt/W5` unless they
  start with `/data/` or `plan/ui/`.
- **[P]** is a proposal.
- **[E]** is an estimate: arithmetic on stated assumptions. Nothing here was measured.

**What changed since revision 1.**
- The display list is now computed in C by a module and stored as slot deltas.
- Frames are paced by the display.
- The pointer decides in its handler.
- Clock values go only to a recorded-only kind.
- The catalog is expressible.
- All bounds and bytes are recomputed.

§11 maps every review finding to its fix.

## 0. Short answer

1. **Placement (unchanged in kind).** A new **Till** system holds:
   - subsystem `ui`: the generic `ui.paint` and `ui.pointer`, and the periodic wake;
   - subsystem `screen`: `screen.view`, `screen.nav`, `screen.clock`;
   - subsystem `bill`: `bill.lines`, `bill.pay`;
   - four fold-only shared instances: `ui.table`, `ui.interact`, `till.bill`, `till.menu`.

   Next to it sit the pure libraries `lib/ui/*`, the generic modules `lib/mod/ui/*`, and one driver,
   `lib/drv/display`, which has a display half and an input half [P].
2. **Frame path (lead rulings UR5–UR9).**
   - An input batch and a `ui.vsync` arrive together at a refresh.
   - `screen.view` is the only writer of node-table deltas, and it writes only in the vsync step.
   - `ui.paint` runs C layout and C emit, then stores the display list as slot deltas (`ui.prims`, `ui.hits`,
     `ui.glyphs`, `ui.regions`) and the outlet `ui.show`.
   - The driver uploads only the changed slots, runs the fixed bin and raster, presents, and answers with the
     digest of what it uploaded.
3. **Figures [E].**
   - A tap costs 3,224 B and 3 groups, which is 6 fsyncs. A frame is 1 group: 2 fsyncs, about 5.2 ms at 2.60 ms a
     sync.
   - A typical demo day is **21.4–35.5 MB and about 46,000 fsyncs**.
   - The largest step bound is **1,475,352 B**, a full rebuild plus a full repaint: 8.8% of `EV_MAX_STEP_BYTES`.
     The bounds are pinned as test expectations (§2.5).
4. **Still blocking** (§9):
   - BV1 confirmation (§R.2) and the BI2 entry (§R.3) need rulings from the wave-5 lead and the owner;
   - the per-frame waits under BI4 cost tick groups;
   - the wasm core needs the gate's SHA-256 target (M6);
   - file format 2 (B2) changes every byte figure.

## R. Lead rulings for this revision

| Ruling | Designed as | Where |
|---|---|---|
| **UR5** (B4, BV1) | `ui.paint` (generic, subsystem `ui`) runs `lib/ui/layout` and `lib/ui/emit` in C on the folded `ui.table`, and diffs against its own selector `ui.dlist`. It emits deltas of fixed slots: node *i* owns prim slots 4*i*..4*i*+3, hit row *i* and a fixed glyph range. `ui.dlist` folds them, so the display list is stored. The driver writes changed slot bytes, runs bin and raster, presents, and answers `ui.presented {frame, dlist_digest}`, a digest over what it uploaded. A full upload reads `ui.dlist` through the root reader | §2.3, §R.2 |
| **UR6** (B2) | `ui.frame_wanted` (outlet) is posted by whatever changes what the table is built from. The driver answers at the next refresh with `ui.vsync`. Paint runs once a vsync step, only if the table digest differs from the last painted one. The `ui.dlist` fold numbers frames. Duplicate wants are harmless, and the driver drops a want that an already committed `ui.show` covers. **One refinement, with evidence:** `screen.view` handles `ui.vsync` and emits the deltas and then `ui.table_set`; `ui.paint` handles `ui.table_set`, not `ui.vsync`. A handler sees state as of its record's seq − 1, and "when one call emits X then Y … Y's handler sees X folded but none of X's children" [F `plan/wave5/runtime.md:4228-4230`]. So a paint handler on `ui.vsync` would miss the deltas of its own step; on `ui.table_set` it sees them all. It is still "its own step", once per vsync | §2.3 |
| **UR6, stale diff** | At most one emitter of table deltas per step: `screen.view`'s `ui.vsync` handler, which is the only row that emits `ui.nodes`, `ui.strings`, `ui.tracks` or `ui.table_set`. Every delta in that call is diffed against the same pre-step table and touches each row index once, so their fold order cannot matter. `ui.table_set` comes last, so paint sees every delta folded (same rule) | §2.3 |
| **UR7** (B1, AE1) | `ui.pointer`'s **handler** hit-tests against the `ui.dlist` hit rows of the frame the batch names (same subsystem), guarded by region epochs. It emits `ui.press`, `ui.focus`, `ui.caret`, `ui.scroll`, `ui.edit`, `ui.activate`, `ui.stale` and `ui.input_refused`. The fold of `ui.input` records only the batch's frame and count. `ui.interact` is a fold-only shared instance at system scope, as `ui.table` is. **Refinement:** the input half and the display half are one driver, so the batch is stamped from the driver's own presented frame without a back channel between drivers | §2.4, §3 |
| **UR8** (B3) | One `ui.input` (and at most one `ui.text`) per refresh, pushed just before that refresh's `ui.vsync`. `ui.pointer` acts on at most **K = 8** activations a batch; the rest get one `ui.input_refused {dropped}`. `C(ui.input)` is 3,832 B at K = 8, 0.02% of `EV_MAX_STEP_BYTES`, so K is set by people (10 fingers, one frame), not by bytes. **`most` = 1 cannot hold for table deltas:** 682 node rows fit in an event (65,504 B payload [F `lib/rt/evcontract/evcontract.h:13-14`] / 96 B), so a full table needs 7 `ui.nodes`. Kept: one emitting call per step, each delta kind once in that call, with `most` set to the events a full table needs (nodes 7, strings 2, tracks 1, table_set 1; prims 9, hits 2, glyphs 2, regions 1, show 1). With `most` = 1, a screen switch would take 7 frames and show half-built tables | §2.5 |
| **UR9** (B5) | The display half (monotonic port) and the input half (OS event stamps) are the only new readers. Their values go only into `ui.timing`, an `EV_RECORDED_ONLY` kind with no handler and no fold row. `cpu_ns`/`gpu_ns` are gone from `ui.presented`, and there are no GPU timestamp queries in v1 | §R.3 |
| **M1** | `ui.table` holds the viewport, scale, tracks and an epoch. `ui.surface` (a decision of `ui.paint`) and `ui.tracks` move the epoch and `cover_frame`. Both digests are over canonical encodings (§4.2) | §4.2 |
| **M2** | Ladder under V1/BI4 | §5.1 |
| **M3** | Separate `ui.strings` (text tail) and `ui.nodes` (records); u32 offsets; event counts in §2.5 | §4 |
| **M4** | A till runs full screen at a designed size. A desktop resize is a designed event through rung 1 | §5.2 |
| **M8** | A driver-owned out-of-service scene | §5.3 |
| **M11** | UTF-8 everywhere, invalid sequences replaced in C, a Latin + Cyrillic monospace atlas, OS-layout text in `ui.text` | §4.3 |

**Cross-subsystem handling: the fact that makes UR5–UR8 expressible.**
- A generic module names foreign kinds through slots, and "a bind to another subsystem's kind is allowed only for a
  slot the module only folds" [F `plan/wave5/runtime.md:100,1154`].
- A system module names its system's other subsystems' kinds **absolutely**, and only internal kinds are refused
  [F `runtime.md:4229-4231,4420`].
- Precedent: `notify_ask` (subsystem `notify`) handles `MCP_CALL_REQUEST_4`, an `mcp` kind
  [F `systems/front/notify/notify_ask/src/notify_ask_glue.c`; `systems/front/system/front_system.c:45-46`].

So [P]:
- the generic `ui.*` modules handle only kinds of `ui`, the catalog that lists the `ui` library;
- the till's own modules (`screen.view`, `bill.lines`, `screen.clock`) handle and emit `ui`'s **external** kinds by
  absolute kind;
- every `ui` kind any other subsystem touches is external.

### R.2 The BV1 argument (for the wave-5 lead and the owner to confirm)

BV1 rejected, for HTTP replies, "a driver that renders" and "a derived output that is not stored"
[F `plan/wave5/rulings.md:1720-1730`]. The reply there was composed from rows **plus** ids from `mcpserve.pending`,
so a driver building it would decide. UR5 avoids both [P]:
1. **What is sent to the screen is stored.**
   - The display list is the fold `ui.dlist` of stored records: prims, hit rows, glyph ids, region offsets, and the
     viewport from `ui.surface`.
   - `ui.show` names the frame and its digest.
   - Replay rebuilds the uploaded bytes exactly and compares them with each `ui.presented.dlist_digest`.
2. **The driver decides nothing.**
   - It copies the slot bytes it was given and runs one fixed GPU program: bin and raster, with its summarise pass
     (build.md §6.4).
   - The program's only inputs are those bytes; its only output is pixels, which no module reads and no event
     carries. This is the position of a codec, or of the TLS layer in the socket driver, whose ciphertext is not
     stored either.
   - The one value it returns, the digest, is computed over **its inputs**, not over pixels.
   - Nothing outside `ui.dlist` feeds the GPU. There is no application view code and no layout in the driver.
3. **Not stored:**
   - pixels, a pure function of (dlist, program hash, device): `lib/ui/raster` gives reference pixels in tests, and
     the program hash is in `ui.surface_seen`;
   - the constant out-of-service scene (§5.3), shown only when nothing can be stored.
4. **The read is D1's pattern.** The full upload reads committed `ui.dlist` between steps through the root's reader
   [F `plan/wave5/host.md:119`]. Elsewhere the driver gets deltas as outlets after commit.

**The question for the ruling:** "A display driver that uploads a stored display list and runs a fixed rasteriser
is not a driver that renders, in BV1's sense."

### R.3 The BI2 entry (for the wave-5 lead to rule on)

BI2 asks the design to list every reader of a clock port other than the clock driver
[F `plan/wave5/rulings.md:1271-1275`]. Two are proposed [P]:

| Reader | Source | What it reads | Where the value goes | Why it may stay |
|---|---|---|---|---|
| display half of `lib/drv/display` | the same replaceable `ports_clock_t` monotonic port as BQ2's readers (`simclock` in hostsim) | present times, vblank intervals, late frames | only `ui.timing` | pacing comes from the device (FIFO present, `wl_frame` callback, `requestAnimationFrame`), not from the clock; the readings are diagnostics; deterministic in hostsim |
| input half | OS event stamps (X11 `time`, evdev `input_event.time`, DOM `timeStamp`), which are data in OS events, not a port read | input-to-present latency | only `ui.timing` | the same as packet bytes; hostsim supplies them |

The proof that no logic depends on them:
- `ui.timing` is `EV_RECORDED_ONLY`, which exempts it from "every emitted kind has a consumer"
  [F `runtime.md:605,4427`].
- A test asserts that no handler or fold row in the till plan names it.
- `ui.input` carries no time field.
- The step stamp (host) is unchanged [F `runtime.md:75`].

## 1. Facts this revision builds on

| Fact | Source |
|---|---|
| Caps: 5 subsystems, 20 instances, 8 shared instances; 16 emit rows, `most` ≤ 64; fixed part ≤ 256 B | [F `lib/rt/evdecl/evdecl.h:19-27`] |
| Payload ≤ 65,504 B; a record is 48 B + payload padded to 8; COMMIT 40 B; a routed record +16 | [F `lib/rt/evcontract/evcontract.h:13-14`; `evdecl.h:46-47`] |
| A records tail needs one `EV_TAIL_COUNT` field and no part role; a text tail needs a part field; a tail needs `fixed_bytes % 8 == 0` | [F `runtime.md:605,757`] |
| `C(k) = rec(k) + Σ most × C(j)`; a refusal costs 80 | [F `runtime.md:4446-4451`] |
| **P714:** a strict-mode step reserves its start kind's bound + 80, and the whole `step_bytes` only when the bound is unknown or too large. This supersedes BN3, which review B3 cites | [F `lib/rt/evstep/src/evstep_run.c:29-34`] |
| Push mark: `reserve_bytes ≥ inbox_inputs × step_bytes` | [F `plan/wave5/host.md:100`] |
| AE1: the fold of an input records only that it was seen; a fold never re-derives a decision; a step answering a driver never re-emits that outlet (a repeat leaves in a `clock.tick` step); deadlines are seconds left, counted down by `1 + missed` | [F `host.md:108,136`] |
| Every module that waits for a driver settles each wait itself, at `rt.started` and at a deadline on `clock.tick` | [F `runtime.md:5202`] |
| BI1/BI3/BI4: ticks answer `clock.wake`; no built-in schedule; a wait never open without a wake pending. BJ8: a periodic 600 s wake module per clock-binding subsystem | [F `rulings.md:1267-1286,1330-1333`] |
| A tick record is 56 B | [F `plan/wave5/perf.md:166`] |
| May-wait (BS2): ready with another group's input or after 1,000 ms; **a second waiting entry makes the first ready** | [F `rulings.md:1650-1656,1687-1691`] |
| Outlets reach drivers only after their group's COMMIT; 2.60 ms a sync | [F `runtime.md:49-50`; `perf.md:54`] |
| A driver may read committed state through a root reader (D1) | [F `host.md:119`; `lib/rt/evhost/evhost.h:178`] |
| Loop: ≤ 8 drivers, 128 bindings, only the last blocks, 64 steps a turn; the loop reads low space with `evhost_space_read` | [F `lib/drv/loop/drvloop.h:10,12`; `lib/drv/loop/README.md:42,92`] |
| Club host: group 4,194,304 B, 8 steps | [F `apps/club/app/README.md:54`] |
| Scopes: `lib/drv` is already in `limits.checked`; neither `module_may_use` nor `driver_may_use` has `lib/ui`; each application is an `[[application]]` | [F `tools/evscopes.toml:6-21,38`] |

## 2. The frame path

### 2.1 Model for the estimates [E]

The day is the same as in revision 1:
- the demo POS screen: 98 nodes, about 40 tap targets;
- open 12 h;
- 600 sales of 8 taps: 4,800 taps, each a down batch and an up batch;
- 100 drags of 0.6 s at 60 Hz: 3,600 batches;
- 1,200 screen switches;
- 720 minute labels.

Records are those of §4.

### 2.2 Options

| | **UR5 design (adopted)** | (a′) rev 1: table stored, driver lays out | (d) derive, store hashes | (b) table or blob per frame |
|---|---|---|---|---|
| Stored per frame | input, decisions, table deltas, **display-list slot deltas**, show, presented, shown | input, table deltas, frame, presented | input, digest, hit map | whole table |
| Day [E] | **21.4–35.5 MB** | 10.4–17.8 MB (rev 1 count, without m6's lone groups) | about 6 MB | 141–280 MB |
| Driver | uploads bytes, runs fixed bin and raster | runs layout and emit: "renders" (B4) | runs application view code | — |
| Replay | exact for every byte sent to the screen | exact table; dlist re-derived | needs a re-render | exact |
| Status | lead ruling UR5 | withdrawn | rejected by BV1's precedent | rejected on bytes |

The display list costs about 40% of the UR5 bytes, and that is the price of "replay knows what was sent".

### 2.3 The flow [P]

1. **At a refresh with input**, the driver pushes, in one turn:
   - `ui.timing` if one is due (not may-wait, so it never makes a group of its own);
   - `ui.input {frame = last presented}`, with at most 64 records of 16 B;
   - `ui.text`, if there is any;
   - `ui.vsync`.

   With no input, it pushes only `ui.vsync`, and only after a `ui.frame_wanted`.
2. **Input step** (`ui.input`):
   - `ui.pointer` decides (§2.4) and emits its decisions and `ui.frame_wanted`.
   - `bill.lines` handles `ui.activate` by absolute kind. It emits `bill.line_added`, folded by the shared
     `till.bill`, and `ui.frame_wanted`.
   - `ui.interact` folds the decisions.
3. **Vsync step**, part one: `screen.view` handles `ui.vsync`.
   - It builds the node table in scratch from the system-scope `till.bill`, `till.menu`, `ui.interact` and
     `ui.table`, using `lib/ui/build` and `screen_parts`.
   - It diffs against `ui.table` and emits the deltas: `ui.nodes`, `ui.strings`, and `ui.tracks` when tracks change.
   - It emits `ui.table_set {digest}` if anything changed, or if `ui.table.digest ≠ ui.table.painted` (after a
     surface change). Otherwise it emits nothing, and the step stores only the 56 B vsync.
4. **Vsync step**, part two: `ui.paint` handles `ui.table_set`.
   - If the table digest equals the last painted one, it emits nothing.
   - Otherwise it runs `lib/ui/layout` and `lib/ui/emit` into scratch (about 0.6 MB), diffs against `ui.dlist`, and
     emits `ui.prims`, `ui.hits`, `ui.glyphs` and `ui.regions` (changed slots only), then
     `ui.show {frame = dlist.frame + 1, base_frame, digest, table_digest, path, full}`.
   - The `ui.dlist` fold advances the frame counter and checks that it is +1. `ui.table` folds `ui.show` to record
     `painted`.
5. **Commit.** One group holds both steps: 2 fsyncs. The outlets are then delivered.
6. **The driver.**
   - It drops each `ui.frame_wanted` whose seq is below a `ui.show` of the same delivery.
   - It applies the slot deltas to its mirror: two mapped copies, for two frames in flight. If
     `base_frame ≠ last + 1` or `full`, it reads `ui.dlist` whole through the root reader.
   - It writes the dirty ranges, runs the recorded command buffer (bin, raster) and presents at the next vblank.
   - It computes the digest over its mirror (§4.2) and pushes `ui.presented {frame, dlist_digest, status, path}`,
     which is may-wait.
7. **Answer step** (`ui.presented`, which rides in the next group): `ui.paint` compares the digest with that frame's
   digest and emits `ui.shown` (match) or `ui.fault` (§5.1). The fold of `ui.presented` records only that it was
   seen.

### 2.4 Hit tests against what the user saw [P]

- Every node has a region: its top-level part, at most 32.
- `ui.dlist` keeps, per region, the frame of its last geometry change, plus a `cover_frame`: the last frame that
  added, removed or reordered a region, or moved the epoch through `ui.surface` or `ui.tracks`.
- For a batch naming frame *f*, a hit in region *r* is exact on the current hit rows when `f ≥ cover_frame` and
  `epoch[r] ≤ f`, because those rows are then the ones of frame *f*. Otherwise the pointer emits `ui.stale` and does
  nothing.
- Examples:
  - a double tap on a product while the bill grows counts twice, since the product region did not change;
  - a tap on a modal that has just closed is refused.
- The pointer never lays anything out. It reads hit rows (rect, clip, key, flags) that `ui.paint` wrote, which are
  the rects the driver drew.
- So M1's "two layouts agree" becomes one layout. The test is still kept: the hit rows of every frame equal
  `lib/ui/layout`'s rects for that frame's table.

### 2.5 Step bounds, pinned as test expectations [E; a test pins the real figures]

The step bounds below come from `C(k)` with the §4 sizes. `rec` is the largest record of the kind.

| Record | Largest record (B) | Events for a full table |
|---|---|---|
| `ui.nodes` (682 rows × 96) | 65,528 | 7 (4,096 rows) |
| `ui.strings` (text ≤ 65,488) | 65,552 | 2 (64 KiB arena) |
| `ui.tracks` (256 × 128) | 32,824 | 1 |
| `ui.prims` (2,046 slots × 32) | 65,528 | 9 (16,384 slots) |
| `ui.hits` (2,729 × 24) | 65,552 | 2 |
| `ui.glyphs` (32,748 × 2) | 65,552 | 2 (32,768 glyphs) |
| `ui.regions` (32 × 16) | 568 | 1 |

| Start kind | `evplan_step_bound` (pinned) | Reservation (P714: bound + 80) |
|---|---|---|
| `ui.vsync` (full rebuild and full repaint) | **1,475,352** (`ui.table_set` alone 852,672) | 1,475,432 |
| `rt.started` (rebuild and full show) | ≈ the vsync figure; pinned when built | |
| `ui.input` (64 records, K = 8, the demo's 2-record bill cascade) | 3,832 | 3,912 |
| `ui.text` (248 B) | 672 | 752 |
| `ui.presented` | 184 | 264 |
| `ui.surface_seen` | 184 | 264 |
| `clock.tick` (paint wait, periodic wake, minute label) | 488 | 568 |

- **Largest step: 1.48 MB**, not revision 1's "460 KB". A typical vsync step is 0.4–2 KB.
- **Till `step_bytes`:** 2,097,152 [P].
- **Push mark D:** 8 inbox inputs (`ui.input`, `ui.text`, `ui.vsync`, `ui.presented`, `ui.surface_seen`,
  `ui.timing`, `clock.tick`, one routed `pos` input) × 2 MiB = **16 MiB** of free-space reserve for Till [E].
- **The test** `the_till_step_bounds_are_pinned` calls `evplan_step_bound` for each start kind and checks the
  equalities above, edited only together with the catalog lock.
- **States [E]:**
  - `ui.dlist` 590 KB: 16,384 prims × 24, 4,096 hits × 24, 64 KiB glyphs, regions, and per-node CRCs;
  - `ui.table` 492 KB;
  - scratch of `ui.paint` about 0.7 MB.
  - Verify's state guard reads about 1.1 MB more than the 4.02 MB it handles at 504 records/s today
    [F `plan/wave5/perf-review.md:33-34`].

### 2.6 Bytes and syncs [E]

| Item | Records | Bytes | Groups |
|---|---|---|---|
| tap down | input 80, press 64, want 56 · vsync 56, 1 node 152, table_set 64, 1 prim 88, show 80 · COMMIT 40 · presented 64 + shown 64 (ride along) | 808 | 1 |
| tap up | input 80, press 64, activate 64, 2 bill records 144, 2 wants 112 · vsync 56, 7 nodes 728, strings 96, table_set 64, 10 prims 376, 7 hits 224, 30 glyphs 120, show 80 · COMMIT 40 · presented + shown 128 · **lone report group (m6)** 40 | 2,416 | 2 |
| **per tap** | | **3,224** | **3 = 6 fsyncs** |
| drag frame | input, scroll, want · vsync, 1 node, table_set, 1 region, 2 prims, 1 hit, 10 glyphs, show · COMMIT · presented + shown | 1,072 | 1 |
| minute label | tick 56, minute 64, want 56, wake 56, COMMIT · vsync step (1 node, 5 B text, 1 prim, 5 glyphs) · lone report group | 1,064 | 3 |
| screen switch, extra over a tap up | resident parts: 2 nodes, 2 regions / rebuilt: 60 nodes, 600 B text, 150 prims, 60 hits, 300 glyphs | 280 / 12,032 | 0 |
| `ui.timing` | ≤ 1 a second of activity: 6,000 × 96 | 0.58 MB a day | 0 |
| presented-wait ticks (§5.1) | about 2,600 ticks × 96 (tick + COMMIT) + 2,600 wakes × 56 | 0.40 MB a day | 2,600 |
| **day** | 4,800 taps 15.5 MB, drags 3.9 MB, labels 0.8 MB, switches 0.3–14.4 MB, timing and ticks 1.0 MB | **21.4–35.5 MB** | **≈ 23,000 ≈ 46,000 fsyncs** |

- **m1, stated both ways:** a frame is 1 group, 2 fsyncs, 5.2 ms. A tap is 3 groups, 6 fsyncs, 15.6 ms of syncing,
  of which 2 are on the critical path of each frame.
- **Latency:** tap → commit (5.2 ms) → present at the next vblank (≤ 16.7 ms). That is 1–2 frames.
- **Sustained 60 Hz drag:** 120 fsyncs/s and 5.6 GB a day if it never stopped.
- The idle-day target of 16,164 fsyncs [F `rulings.md:1621`] is exceeded by a busy till. That is the owner's budget
  question, and risk 1.
- **For scale:** an MCP `people.update` costs 2,154 B [F `perf.md` §1], so a tap is about 1.5 of them.

### 2.7 Why Till and not Front (unchanged)

A tap through Front would take three committed groups (Front → Money → Front), so 6 fsyncs before a frame, against
2 inside Till [E]. Money is at the subsystem cap [F `docs/architecture.md:156`].

### 2.8 Input, text and time [P]

- **Batches.**
  - The driver collects OS events between refreshes. Moves of one pointer coalesce (`coalesced` counts them);
    downs, ups and keys never do.
  - Above 64 records the rest are dropped and counted (`dropped`). On `FULL` the batch is held and the next one
    grows coarser.
  - Hover is not sent in v1.
- **Text.**
  - The OS keyboard layout produces UTF-8: X11 `XLookupString`/xkbcommon, later Wayland text-input, in the browser
    `beforeinput`.
  - The driver passes the bytes verbatim in `ui.text`, at most 248 B a refresh, with the rest at the next one.
  - Layout-independent keys (Enter, Backspace, arrows, Esc, Tab) are `ui.input` records with a fixed code set.
  - The module decides (§4.3).
- **Time.**
  - Modules see only the step stamp and `clock.tick`.
  - Animation is not in v1: no node field depends on time, so neither layout, hit tests nor checks can.
  - Toast expiry, dimming and idle lock use `clock.wake {after_s}`, at 1-second resolution.

## 3. Placement

### 3.1 The tree [P; lines are code lines without tests]

| Part | Path | Role | Lines |
|---|---|---|---|
| lib | `lib/ui/node` | node row: the 21 words of `common.wgsl`, key and text offset; caps; validation | 350 |
| lib | `lib/ui/build` | builder: index plan per part, fixed capacities (rows, text bytes, glyphs) | 450 |
| lib | `lib/ui/layout` | integer grid layout, clips; one pass in index order | 700 |
| lib | `lib/ui/emit` | node + rect → 4 prim slots + hit row + glyph ids (the C twin of `emit.wgsl`) | 450 |
| lib | `lib/ui/text` | UTF-8 decoding with replacement, code point → atlas glyph, truncation with an overflow mark | 250 |
| lib | `lib/ui/hit`, `lib/ui/check` | hit on hit rows and region epochs; invariant masks, contrast | 450 + 550 |
| lib | `lib/ui/digest` | the canonical encodings and digests of §4.2 | 200 |
| lib | `lib/ui/raster`, `lib/ui/font` | CPU rasteriser of a display list (the reference and the CPU rung); generated atlas | 1,100 + 150 |
| catalog | `lib/mod/ui/catalog` | library catalog `ui` (§4), lock | 400 |
| generic | `lib/mod/ui/table` | shared fold-only: `ui.nodes`, `ui.strings`, `ui.tracks`, `ui.surface`, `ui.table_set`, `ui.show` → `ui.table` | 450 |
| generic | `lib/mod/ui/interact` | shared fold-only: press, focus, caret, scroll, edit buffer → `ui.interact` | 350 |
| generic | `lib/mod/ui/paint` | handles `ui.table_set`, `ui.presented`, `ui.surface_seen`, `clock.tick`, `rt.started`; folds `ui.dlist`; owns the ladder | 1,300 |
| generic | `lib/mod/ui/pointer` | handles `ui.input`, `ui.text`; reads `ui.dlist`, `ui.interact`, `ui.table`; emits the decisions | 1,200 |
| generic | `lib/mod/wake` (BJ8, if not built by wave 5 first) | 600 s periodic wake | — |
| driver | `lib/drv/display` | one `drv` with two halves: display (outlets, mirror, dirty upload, present, full upload through the root reader, CPU rung blit, out-of-service scene) and input (OS events → batches, `ui.text`, `ui.surface_seen`); the last driver (blocks in `poll`) | 1,100 |
| io | `lib/io/vkdev` | Vulkan 1.2 under SC rules, the loader **linked** (no `dlopen`, N2 by symbol policy, build.md §7.1); every struct in a `vkdrv` inside the root's static block | 1,500 |
| io | `lib/io/surface` | X11 fixed-size window first (min = max hints), KMS/Wayland later | 600 |
| system | `systems/till/system` | subsystems `ui`, `screen`, `bill`; shared `ui.table`, `ui.interact`, `till.bill`, `till.menu`; inputs, outlets, `step_bytes` | 150 |
| shared | `systems/till/shared/{menu,bill}` | fold-only mirrors: Money's `pos` facts; `bill.*` for the view | 450 + 300 |
| screen | `screen.view` | handles `ui.vsync`, the only writer of table deltas | 900 |
| | `screen.nav`, `screen.clock`, `screen_parts` (BU1 helper) | nav decisions; the minute label (wake, tick → minute, want); part builders with the static index plan | 300 + 200 + 1,200 |
| bill | `bill.lines`, `bill.pay` | `ui.activate` → bill facts + want; payment → `till.sale_closed` (routed to Money) | 700 + 800 |
| app | `apps/uidemo` | its own application with a Money stand-in | 200 |

- **Caps:** 3 of 5 subsystems, at most 4 instances each, and 4 of 8 shared instances.
- **Scope lines (m5), all by the wave-5 lead:**
  - `lib/ui` in `module_may_use` and `driver_may_use`;
  - `lib/ui` in `limits.checked` (`lib/drv` already is [F `tools/evscopes.toml:38`]);
  - an `[[application]]` for `uidemo` with `systems/till`.

```mermaid
flowchart TB
    subgraph TILL["system till (apps/uidemo first)"]
        SH[("shared fold-only: ui.table · ui.interact · till.bill · till.menu")]
        subgraph UI["subsystem ui (generic)"]
            PTR["ui.pointer: hit test on ui.dlist hit rows → press/focus/caret/scroll/edit/activate/stale"]
            PAINT["ui.paint: C layout + C emit → slot deltas; folds ui.dlist (frames, epochs, digest); ladder"]
            WK["wake (BJ8, 600 s)"]
        end
        subgraph SCR["subsystem screen"]
            VIEW["screen.view: on ui.vsync, the only table-delta writer → ui.table_set"]
            NAV["screen.nav"] 
            CLKM["screen.clock"]
        end
        subgraph BILL["subsystem bill"]
            LINES["bill.lines: ui.activate → bill facts + want"]
            PAY["bill.pay"]
        end
    end
    MONEY["system money (stand-in in uidemo)"]
    subgraph DRV["drivers"]
        DIS["lib/drv/display: input half + display half (upload dirty slots, fixed bin+raster, present)"]
        CLK["lib/drv/clock"]
    end
    LIBS["lib/ui: node build layout emit text hit check digest raster font"]
    DIS -->|ui.input, ui.text, ui.vsync, ui.presented, ui.surface_seen, ui.timing| TILL
    TILL -->|outlets ui.prims/hits/glyphs/regions, ui.show, ui.frame_wanted| DIS
    DIS -.full upload: reads ui.dlist via root reader (D1).-> PAINT
    CLK <-->|clock.wake / clock.tick| TILL
    TILL <-->|pos facts in, sale_closed out| MONEY
    VIEW -.calls.-> LIBS
    PAINT -.calls.-> LIBS
    PTR -.calls.-> LIBS
    DIS -.calls raster only (CPU rung, out-of-service).-> LIBS
```

## 4. Catalog entries [P]

The form is that of `lib/mod/clock/catalog/clock_catalog.{h,c}` [F]:
- a struct with `_Static_assert`;
- one `ev_field` per field, with ranges in the lock;
- an `ev_entry` with border, use, fixed bytes and tail.

The `ui` catalog is a library catalog listed by the till's `ui` subsystem. Every kind below is external; `clock`
is listed whole (P720).

| Entry | Use / direction | Fixed part | Tail | Largest |
|---|---|---|---|---|
| `ui.input` | input; handled by `ui.pointer` | `frame u32, count u16 (COUNT ≤ 64), coalesced u16, dropped u16, flags u16, reserved u32` (16) | records 16 B: `x i16, y i16, what u8, pointer u8, mods u16, code u32, reserved u32` | 1,088 |
| `ui.text` | input | `frame u32, bytes u16 (part ≤ 248), flags u16` (8) | text | 304 |
| `ui.vsync` | input; handled by `screen.view` | `vblank u32, reserved u32` (8) | — | 56 |
| `ui.presented` | input, **may wait** | `dlist_digest u64, frame u32, status u8, path u8, reserved u16` (16) | — | 64 |
| `ui.surface_seen` | input | `width u16, height u16, scale_q8 u16, format u16, generation u32, program u32` (16) | — | 64 |
| `ui.timing` | input, **recorded only** | `first_frame u32, frames u32, mono_ns u64, interval_max_us u32, late u32, os_stamp_ms u64, input_to_present_max_us u32, upload_bytes u32, reserved u64` (48) | — | 96 |
| `ui.frame_wanted` | outlet | `reason u16, reserved[6]` (8) | — | 56 |
| `ui.press`, `ui.focus`, `ui.caret`, `ui.scroll` | `ui.pointer` → `ui.interact` | `key u32, node u16, region u8, phase u8, frame u32, x i16, y i16` or the like (16) | — | 64 |
| `ui.activate` | `ui.pointer` → `bill`/`screen` | `key u32, value i32, frame u32, node u16, action u8, pointer u8` (16) | — | 64 |
| `ui.edit` | `ui.pointer` → `ui.interact`, apps | `key u32, caret u16, bytes u16 (part ≤ 256)` (8) | text (valid UTF-8) | 312 |
| `ui.stale`, `ui.input_refused` | `ui.pointer`, recorded only | `frame_seen u32, frame_now u32, dropped u16, reason u16, x i16, y i16` (16) | — | 64 |
| `ui.nodes` | `screen.view` → `ui.table` | `count u16 (COUNT ≤ 682), flags u16 (RESET), reserved u32` (8) | records 96 B: `index u16, op u8, flags u8, node 84, key u32, text_off u32` | 65,528 |
| `ui.strings` | `screen.view` → `ui.table` | `offset u32, bytes u32 (part ≤ 65,488), reserved u64` (16) | text: an arena patch at `offset` | 65,552 |
| `ui.tracks` | `screen.view` → `ui.table` | `first u8, reserved u8, count u16 (COUNT), reserved u32` (8) | records 128 B (32 × u32) | 32,824 |
| `ui.table_set` | `screen.view` → `ui.paint`, `ui.table` | `digest u64, nodes u16, flags u16, epoch u32` (16) | — | 64 |
| `ui.surface` | `ui.paint` → `ui.table` | `width u16, height u16, scale_q8 u16, status u8 (FIT, LETTERBOX), reserved u8, epoch u32, generation u32` (16) | — | 64 |
| `ui.prims` | `ui.paint` → `ui.dlist`; outlet | `count u16 (COUNT ≤ 2,046), reserved[6]` (8) | records 32 B: `slot u16, op u8, region u8`, prim 24 B (`x0 y0 x1 y1 i16, kind radius stroke icon u8, colour u32, glyph_first u16, glyph_count u16, scale u8, align u8, reserved u16`), `reserved u32` | 65,528 |
| `ui.hits` | `ui.paint` → `ui.dlist`; outlet | `count u16 (COUNT ≤ 2,729), reserved[6]` (8) | records 24 B: `node u16, region u8, flags u8, key u32, rect i16×4, clip i16×4` | 65,552 |
| `ui.glyphs` | `ui.paint` → `ui.dlist`; outlet | `first u32, count u16 (COUNT ≤ 32,748), reserved u16` (8) | u16 glyph ids | 65,552 |
| `ui.regions` | `ui.paint` → `ui.dlist`; outlet | `count u16 (COUNT ≤ 32), reserved[6]` (8) | records 16 B: `region u8, flags u8, reserved u16, dx i16, dy i16, epoch u32, reserved u32` | 568 |
| `ui.show` | `ui.paint` → `ui.dlist`, `ui.table`; outlet | `digest u64, table_digest u64, frame u32, base_frame u32, path u8, full u8, reserved[6]` (32) | — | 80 |
| `ui.shown`, `ui.fault` | `ui.paint` → `ui.dlist` | `frame u32, reason u8, failures u8, path u8, rung u8, digest_seen u64` (16) | — | 64 |

Reused entries: `clock.wake`, `clock.tick`, `rt.started`, `rt.step_refused` [F `runtime.md:630-631`].
`till.bill`'s and `bill.*`'s entries are the application's own.

### 4.1 Stable slots

- `screen_parts` gives each part a fixed index range and a fixed capacity. The plan for the demo:
  - header 0–31;
  - product grid 32–543;
  - bill 544–1,055 (64 lines × 8 nodes);
  - pay 1,056–1,311;
  - modal 3,584–4,095.
- A screen switch hides and shows parts by a flag and never renumbers, so deltas stay local.
- Each node also has a fixed glyph range and text range from its capacity, so `glyph_first`, `text_off` and the
  slots stay where they are.

### 4.2 Canonical digests (M1)

- **The table digest** is computed over, in this order:
  - viewport, scale and epoch;
  - tracks;
  - for each live node in index order: the row, then its own text bytes `[text_off, text_off + len)`.

  It never covers raw arena bytes or holes.
- **The display-list digest** is computed over, in this order:
  - viewport;
  - the 32 regions;
  - for each node *i*: hit row *i*, then prims 4*i*..4*i*+3, then its glyph range.
- **Speed:** each node's part is kept as a CRC-32C in state (16 KB). The 64-bit digest then hashes about 20 KB a
  frame, not 590 KB.
- **One function.** `ui.paint` (in the fold) and the driver (over its mirror) call the same `lib/ui/digest`.
- **Test:** for every frame of every scenario, the module's digest equals the hostsim driver's.

### 4.3 Text: UTF-8 and Cyrillic (M11)

The venue is Bulgarian.
- **Encoding.** All text in events is UTF-8.
- **Invalid input.** `lib/ui/text` decodes with **replacement**: each maximal invalid subpart (overlong, surrogate,
  above U+10FFFF, truncated) becomes U+FFFD.
  - `ui.pointer` applies it to `ui.text` before emitting `ui.edit`, so stored edits are always valid.
  - `screen.view` applies it to text from mirrored facts.
  - Fuzz: every byte string decodes, and the output is valid UTF-8.
- **Atlas.** DejaVu Sans Mono, monospace, which has Cyrillic. It covers:
  - U+0020–007E and U+00A0–00FF;
  - U+0400–045F, which holds the Bulgarian letters including Ѝ/ѝ;
  - „ “ – — € № … and U+FFFD.

  That is about 300 glyphs with u16 ids. A code point the atlas lacks shows U+FFFD. There is no shaping and no
  combining, and Bulgarian needs neither.
- **Capacities** are in bytes (a Cyrillic letter is 2) and in glyphs. Truncation happens at a code point boundary
  with "…", and sets the overflow flag that `lib/ui/check` counts.
- **Keyboard text** comes from the OS layout (§2.8). The driver never maps layouts, and the module decides: insert at
  the caret, or refuse non-digits in a numeric field.

## 5. Host integration [P]

| Concern | How |
|---|---|
| Driver slots | clock, then `display` **last**: its input half blocks in `poll` on the X11/evdev fd for `drvloop_wait_ms` [F `lib/drv/loop/README.md:142`] |
| Bindings | outlets `ui.prims`, `ui.hits`, `ui.glyphs`, `ui.regions`, `ui.show`, `ui.frame_wanted` → display; `clock.wake` → clock |
| One thread (D13) | acquire with timeout 0, poll the previous fence; a fence past N ms is a device fault (rung 1) |
| Group | input step + vsync step = 1 group of 2 steps; the club host already allows 8 steps and 4 MiB [F `apps/club/app/README.md:54`] |
| Start | the driver uploads `ui.dlist` whole (the last stored frame shows at once); `ui.paint`'s `rt.started` step settles waits (§5.1) and emits `ui.show {full}`; `screen.view`'s rebuilds the table |
| Vulkan | the loader linked (`-lvulkan`), N2 via the `symbols` policy per module, one function-table struct per phase for extensions; all structs in caller storage (`vkdrv` in the root's static block) [F build.md §7.1] |

### 5.1 The ladder under V1 and BI4 (M2)

`ui.paint` holds, in `ui.dlist`'s part, one **presented wait**: the latest frame shown and not yet answered, its
seconds left, the failure count and the path. Rules:

- **Opening a wait.**
  - A `ui.show` while no wait is open opens one, for 5 s, and posts `clock.wake {5}`. Later shows move the awaited
    frame and post no wake. So BI4's "a wait is never open without a wake pending" holds with one wake per burst.
  - A `ui.presented` that matches the awaited frame emits `ui.shown`, and the fold closes the wait.
  - The tick that then arrives finds no wait and does nothing: this is the cost in §2.6, about 2,600 ticks a day.
- **Rung 1, inside the driver; no decision.**
  - Triggers: `OUT_OF_DATE`, `SURFACE_LOST`, `DEVICE_LOST`, a fence timeout, or a desktop resize.
  - Re-seal: re-run startup steps 8–11 (one N2 path and its test), then a full upload through the root reader, and
    present.
  - If the size changed, push `ui.surface_seen`.
- **Rung 2: a digest mismatch, or no answer by the deadline.**
  - `ui.paint` emits `ui.fault {DIGEST | NO_ANSWER}`; the fold adds a failure. It posts `clock.wake {1}` and **does
    not re-emit `ui.show`** in that step (host.md:108).
  - In the next `clock.tick` step it emits `ui.show {full = 1}`, which opens a wait and posts a wake. The driver
    answers with a full upload.
- **Rung 3, after 3 consecutive failures.**
  - The tick step emits `ui.show {path = CPU, full = 1}`. The driver rasterises the same `ui.dlist` with
    `lib/ui/raster` and blits it. The digest is the same, since it covers inputs.
  - Three more failures end in `ui.fault {DEAD}` and no further requests until `rt.started`.
- **`rt.started`.** Every open wait ends as unknown. `ui.fault {UNKNOWN}` and `ui.show {full}` are emitted in the
  start step; a start is not an answer step.
- **Tests:**
  - `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline` and
    `an_answer_after_the_wait_ended_changes_nothing` (host.md's three);
  - `a_mismatch_never_reshows_in_its_answer_step`;
  - the BI4 invariant `wait_open ⇒ wake_pending`, checked in fuzz on dense and sparse ticks.

### 5.2 Size and resize (M4)

- **Till.** It runs full screen at a designed size, listed in `ui.paint`'s `initial` (for example 1280×800 and
  1920×1080).
  - `ui.surface_seen` at a listed size gives `ui.surface {FIT}`.
  - At any other size it gives `ui.surface {LETTERBOX}` at the largest listed size that fits. It never lays out at
    an undesigned size.
- **Desktop.**
  - Phase 1 is a fixed-size X11 window (min = max) (build.md §7.2).
  - A later resizable window treats a resize as rung 1. The driver pushes at most one `ui.surface_seen` a refresh.
  - `ui.paint` then emits `ui.surface` (viewport and epoch, and `cover_frame` moves) and `ui.frame_wanted`.
- **Counted.** `ui.surface_seen` is one of the 8 inbox inputs in D. Its step bound is 184 B, and the repaint after
  it is inside the vsync bound.

### 5.3 Out of service (M8)

- **When.** The loop reports a stopped host: `LOW_SPACE`/`FULL` past a hold, the refusal limit, `POISONED`, or
  closed. It reads `evhost_space_read` at each turn [F `lib/drv/loop/README.md:42,92`]. The display half then stops
  waiting for outlets.
- **What it draws.** A constant scene: the last frame dimmed, plus a banner "Касата не работи — повикайте управител
  / Till out of service". It is a prim list compiled into the driver, drawn with `lib/ui/raster` so that it works
  without the GPU state.
- **Taps** are dropped and counted, not pushed.
- **Recovery.** When the host serves again, the next `ui.show` (`rt.started` or `full`) does a full upload.
- **Tests:** one per stop reason. Each shows the scene and pushes nothing.

### 5.4 wasm: the port model of build.md §6.0, verbatim in substance

- **One `c_wasm` module.**
  - It holds the host core (evhost, the plan, the system's modules), `lib/ui` (view selectors, layout, hit, check,
    emit, the display-list fold, the CPU raster) and a web root composition. The web root replaces
    `lib/drv/root`'s POSIX parts.
  - **Exports:** `web_open()`, `web_push(bytes)` and `web_turn(now_wait)`, plus buffer accessors (input area,
    display-list slot table and dirty-range list, glyph arena, CPU framebuffer).
- **Imports:** one fixed, **synchronous** module, `simple_port`, with ports only:
  - kfs: `read_at`, `size`, `truncate`, `append_sync`, `replace`, `remove`, `list`, `free_bytes`;
  - clock: `wall_ns`, `monotonic_ns`;
  - `random_fill`.

  Nothing else is imported, and nothing touches the GPU, the DOM or the network. The import section is checked
  against the table (`--expect-import`).
- **Storage.** OPFS sync access handles in a **dedicated Worker** that owns the `OffscreenCanvas`. Every file is
  pre-opened. `replace` uses two slots. `free_bytes` comes from the last `estimate()`. Async work runs only between
  turns.
- **Status of the browser log.** It is a **copy that counts only once the server holds it**, because `persist()`
  is unavailable in a Worker [F build.md §6.3]. There are **no blobs** in the first browser target.
- **Display.**
  - Emit and the dlist fold run in C/wasm.
  - JS (≤ 350 lines) reads the dirty slot ranges after each turn, does `writeBuffer` for exactly those bytes, runs
    bin and raster, and presents. The display list it uploads is wasm state, the same `ui.dlist`.
  - Without an adapter, the CPU raster in wasm fills the framebuffer, which JS draws with `putImageData`.
  - The BV1 argument (§R.2) applies unchanged.
- **Blocker M6 [F build.md §6.2]:**
  - the gate's mbedTLS fails freestanding;
  - `evcat` needs a gate-owned `mbedtls:sha256` target;
  - `evinbox` needs two narrowing fixes;
  - `root_flock.c`/`root_main.c` are replaced by the web root.

  These are lead and gate changes before the wasm core builds.

## 6. Reuse and additions

| Existing | Use | Change |
|---|---|---|
| `evtest_kit` bench (T521b) [F `host.md:107`] | every till module; preset `ui.table`, `ui.dlist` | none |
| `hostsim`, `simfs` crash points, `evreplay` verify | whole-app runs; verify re-runs `screen.view`, `ui.paint` and `ui.pointer` byte for byte | a fake `display` driver (mirror + digest, no GPU) |
| `tools/wave5-check.sh` (evlock, evborders, evlimits) [F `tools/wave5-check.sh:26-30`] | locks, borders, limits | the scope lines of §3.1 |
| fuzz `toolchains//:linux_fuzz` | folds and handlers (T1), `lib/ui/{layout,emit,text,hit,check,raster}`, UTF-8 | none |
| `perf_bench`, `attribute.py` [F `perf.md` §0] | bytes per part, syncs per tap; replaces §2.6 by measurements | roles: input, decisions, table, dlist, show, report, timing |
| `evplan_step_bound` | the pinned bounds of §2.5 | none |
| Missing | naga or checked-in SPIR-V plus a hash test; lavapipe lane with validation and SC ICD; frame-time bench; CPU pixel goldens; C-vs-WGSL vectors (build.md) | |

## 7. Sequencing against wave 5

| Step [P] | Waits for |
|---|---|
| U1 `lib/ui/{node,build,layout,emit,text,hit,check,digest}` in C with fuzz | the lead accepting `lib/ui` and its scope lines |
| U2 `lib/ui/{raster,font}` + CPU goldens | U1 |
| U3 `lib/io/vkdev` linked, on lavapipe | gate sysroot `libvulkan` (build.md §7.1); the owner's go for any real-GPU run |
| U4 `lib/mod/ui/*` on `evtest_kit`; pinned step-bound test | U1; **rulings BV1 (§R.2) and BI2 (§R.3)** |
| U5 `lib/drv/display` on `drvloop`, with the fake for hostsim | U3, U4; P751 (sparse ticks) settled |
| U6 `systems/till` + `apps/uidemo` | U4, U5 |
| U7 wasm core + JS drivers | U6; M6 changes (gate + lead) |
| U8 measured bytes and syncs; owner budget | U6; ideally after file format 2 (B2/BY) |
| U9 a real till linked to Money | links between machines (a non-goal of wave 5) |

Conflict rules (unchanged):
- own branch and worktree, never `wave5`;
- own application;
- nothing under `lib/rt`, `lib/drv/loop` or `lib/drv/clock`;
- scope-file and gate edits only by the lead;
- the machine's four agents and 20 GB cap are shared.

## 8. Sequence: tap a product → frame presented [P]

```mermaid
sequenceDiagram
    participant OS as OS (X11)
    participant DR as display driver (input + display halves)
    participant H as evhost (till)
    participant P as ui.pointer
    participant B as bill.lines
    participant V as screen.view
    participant PA as ui.paint
    participant F as event file
    participant C as clock driver
    OS->>DR: button up (x, y)
    Note over DR: next refresh: batch stamped frame 41
    DR->>H: push ui.timing (due), ui.input {frame 41, 1 record}, ui.vsync
    H->>P: ui.input (state as of seq-1)
    P->>P: hit on ui.dlist hit rows; region epoch ≤ 41 and cover ≤ 41
    P-->>H: ui.press(up), ui.activate {key 7}, ui.frame_wanted
    H->>B: ui.activate {key 7} (absolute kind of subsystem ui)
    B-->>H: bill.line_added, ui.frame_wanted
    Note over H: folds: ui.interact, till.bill
    H->>V: ui.vsync (next step: line folded)
    V->>V: build table in scratch, diff with ui.table
    V-->>H: ui.nodes ×1, ui.strings, ui.table_set {digest}
    Note over H: ui.table folds the deltas
    H->>PA: ui.table_set (all deltas folded)
    PA->>PA: digest ≠ painted: C layout + C emit, diff with ui.dlist
    PA-->>H: ui.prims, ui.hits, ui.glyphs, ui.show {42, base 41, digest}
    Note over H: ui.dlist folds (frame 42); wait open → clock.wake {5} if none pending
    H->>F: records, then COMMIT (2 fsyncs)
    H->>DR: outlets: slot deltas, ui.show 42, wants (dropped: seq < show)
    DR->>DR: write dirty slots, run fixed bin + raster, present at vblank
    DR->>DR: digest over the uploaded mirror
    DR->>H: push ui.presented {42, dlist_digest} (may wait)
    Note over H: rides with the next group, or alone after 1,000 ms
    H->>PA: ui.presented: equal → ui.shown 42 (closes the wait)
    C-->>H: clock.tick (5 s later): no wait open, nothing
```

## 9. Top risks and what still blocks

1. **Syncs on the critical path.** Every frame waits for its group (2 fsyncs); a tap is 6. A busy day is about
   46,000 fsyncs against an idle-day target of 16,164; a drag is 120 a second. The Pi's eMMC or SD storage is
   unmeasured. *Owner:* a budget, after U8.
2. **Bytes.** 21.4–35.5 MB a demo day, about 40% of it for the stored display list (UR5's price), and 5.6 GB a day for
   a drag that never stops. Wave 5 already calls the new code disk-heavy [F `perf.md:8`]. File format 2 (B2) changes
   every figure.
3. **Rulings still open (blockers for U4):**
   - BV1 (§R.2), by the wave-5 lead and the owner;
   - the BI2 entry (§R.3), by the wave-5 lead;
   - the UR6 and UR8 refinements in §R (paint on `ui.table_set`; `most` = events of a full table, not 1), by the
     UI lead.
4. **The cost of the presented wait.** BI4 requires a wake for every open wait. One wake per burst gives about
   2,600 tick groups a day. Alternatives for the lead:
   - a longer deadline;
   - accept that a frame needs no answer, and wait only on ladder requests. That would weaken the "driver dead"
     detection to the next ladder event.
5. **Toolchain and wasm.** No naga, Vulkan loader, layers or WebGPU runner in the gate yet; `lib/rt` cannot build
   freestanding until M6's gate and lead changes; OPFS durability is browser policy, so the browser log is only a
   copy. Real-GPU runs need the owner's go.

## 10. Not changed from revision 1

These are unchanged:
- §2.7's placement argument;
- the conflict rules;
- the reuse of `evtest_kit`, hostsim and the perf tools;
- "Front gets a `ui` subsystem later for its own admin screens", which is still valid with the same generic
  instances.

## 11. Review findings → fixes

| Finding | Fix |
|---|---|
| B1 | §R UR7, §2.4: the handler decides; `ui.interact` is shared and fold-only |
| B2 | §R UR6: one writer per step, on `ui.vsync`; frames numbered by the `ui.dlist` fold; "the second redraw finds the digest unchanged" withdrawn |
| B3 | §R UR8, §2.5: K = 8, pinned bounds, largest step 1.48 MB, BN3 → P714 |
| B4 | §R UR5, §R.2: emit in C, stored dlist, `dlist_digest`, BV1 question |
| B5 | §R UR9, §R.3: `ui.timing` recorded only; no `cpu_ns`/`gpu_ns` |
| M1 | §4.2, §2.4: viewport, scale, tracks and epoch in `ui.table`; canonical digests; one layout |
| M2 | §5.1 |
| M3 | §4: `ui.strings` separate, u32 offsets, counts in §2.5 |
| M4 | §5.2 |
| M8 | §5.3 |
| M11 | §4.3 |
| M5, M6, M7 (in this file) | §5 Vulkan row; §5.4 (build.md §6.0) |
| m1 | §2.6: per frame and per tap |
| m2 | one name, `ui.presented`, 16 B fixed, 64 B a record, no timings |
| m5 | §3.1: scope lines corrected, `[[application]]` added |
| m6 | §2.6: a lone report group per tap burst and per minute label |
