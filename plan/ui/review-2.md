# Review 2 of the UI plan (revision 2)

*2026-12-06 · independent, read-only · branch `ui/plan` at aad10854 (wave5 838159d6) · gate read at `origin/main`
eb59ec7a through `/data/gate-wt/lane1-main` (`git show`). Paths are relative to `/data/simple-wt/UIPLAN`;
`sf` = `plan/ui/simple-fit.md`, `bd` = `plan/ui/build.md`, `ep` = `plan/ui/enforce-perf.md`.*

**Verdict: not ready for owner sign-off.** Revision 2 fixes the shape of the frame path: the vsync → view →
`table_set` → paint chain is correct under the runtime's fold order, the catalog is expressible, and the bounds add
up. But raising K to 8 brings back a breadth-first hazard that can double a payment. The start step still makes two
frames. The stale-tap rule misses changed keys. `enforce-perf.md` still describes the revision-1 design. 1 blocker,
10 major, 14 minor.

**Checked and correct.**
- **The chain.** A handler sees state as of seq − 1, folds run after the handlers, and the queue is FIFO
  (`plan/wave5/runtime.md:40`, decision 1 at `:66`). So `ui.paint` on `ui.table_set` sees every delta of the
  view's call folded.
- **The figures.** `C(ui.table_set)` = 64 + 9·65,528 + 2·65,552 + 2·65,552 + 568 + 80 = 852,672.
  `C(ui.vsync)` = 56 + 7·65,528 + 2·65,552 + 32,824 + 852,672 = **1,475,352**. That is 8.8 % of
  `EV_MAX_STEP_BYTES` (`lib/rt/evdecl/evdecl.h:38`) and under `step_bytes` 2,097,152 with the 80 B of P714
  (`lib/rt/evstep/src/evstep_run.c:28-33`).
- **The catalog.** Every §4 fixed part and record sum is right: 96, 32, 24 and 16 B. Every largest record is
  ≤ 65,504 B of payload (`EVCAT_TOO_LARGE`, `runtime.md:758`). Tails follow `EVCAT_TAIL`/`EVCAT_ROLE`.
- **The tap.** The §2.6 sums are 808 and 2,416 B.
- **Reads.** Every read the plan names is legal under decision 2 (`runtime.md:67`). `ui.timing` as
  `EV_RECORDED_ONLY` passes finding 22 (`runtime.md:4427`) and architecture §4.3 (`docs/architecture.md:305-316`).
- **The gate.** `system_libs` allows only `pthread` and `X11` (`gate:docs/product-checks.md:199-201`). `c_wasm`
  fails on undefined symbols and has fixed memory (`gate:docs/toolchain.md:285-303`).

## 1. Round-1 findings

| # | State | Evidence and what is left |
|---|---|---|
| B1 | closed | The handler decides; `ui.interact` is shared and fold-only (`sf:60`); the tap down is recounted (`sf:272`). `ep:168` still names `ui.pressed`/`ui.focused`/`ui.scrolled` and calls `ui.text` a decision |
| B2 | partly | The vsync path is closed (`sf:58-59`). The start step makes two frames (**N-M1**). `ep:196` and N21 (`ep:250`) still say "paint handles only `ui.vsync`" and "`ui.table` numbers frames" |
| B3 | partly | The bounds are pinned and correct, but K = 8 creates **N-B1**. `ep:197` and N21 still require `most` = 1 and closing each batch at an up. `rt.started` is not computed (`sf:248`). `C(ui.table_set)` leaves out the `clock.wake` that paint posts with `ui.show` (`sf:491`) |
| B4 | closed in design, ruling pending | Emit runs in C, the dlist is stored, and `dlist_digest` exists (`sf:57`, §R.2). Bin stays on the GPU against C twins (N5); that is an acceptable deviation. The ruling question (`sf:109-110`) is too narrow (**N-M5**) |
| B5 | partly | §R.3 lists two readers. It misses the fence deadline (`sf:480`), GPU timestamps (still in `ui.md:283`, `ep:380-382`, `bd:399`) and the browser's JS clocks (`bd:297`). `ui.md:306` builds the reader in phase B, before the ruling (**N-M7**) |
| M1 | closed | The viewport, tracks and epoch are in `ui.table`; the digests are canonical; there is one layout (`sf:63`, §4.2). The epoch's meaning is wrong (**N-M2**) |
| M2 | partly | Retries go through ticks and the answer step never re-shows (`sf:500-504`). The BI4 holes are **N-M3** |
| M3 | closed | `ui.strings`, u32 offsets, counts; all checked above |
| M4 | closed | A fixed window, letterboxing, and rung 1 for a later resize (`sf:517-529`). R5 (`ui.md:130`) needs the re-seal exception; `ep:162` still says "the lead picks one" |
| M5 | partly | The linked loader is in `bd:331-351` and `sf:335`. `ep:232`, step 3 (`ep:285`) and `ep:591` still describe `dlopen` and `dl` |
| M6 | closed as a plan | The owners are named (`bd:227-233`); `ui.md:338-339` names the two `lib/rt` fixes. The `c_wasm` probe needs the gate and lead changes first, so it is not "phase A now" |
| M7 | partly | The table is fixed and synchronous, and replace uses two slots. Its gaps are **m3**. Durability is **N-M6** |
| M8 | partly | The scene exists, but the driver decides (**N-M5**) |
| M9 | closed pending the lead | `ui-check.sh` and the verify grep (`ep:268-311`). The phase-A step set is in **N-M10** |
| M10 | closed | M13–M17, D8, `perf-delta` inputs, `ui-release.sh`. The per-tap figure is still split (m1 below) |
| M11 | closed in `sf` | `ep:193-194` contradict it (the fold validates; the driver maps keysyms). New: **N-M4** |
| M12 | closed | `bd:306-327` |

**Round-1 minors.**
- **m1 not closed.** 3 groups and 6 fsyncs a tap (`ui.md:289`, `sf:274`) against 4 groups and 8 fsyncs
  (`ep:366`).
- **m2 partly closed.** `ep:396` gives `ui.timing` `cpu_us/gpu_us/lag_us`; `sf:403` has other fields.
- **m8 partly closed.** `ep:242` still says identity with the pinned lld is unproven; `bd:41-44` proves it.
- m3–m7 and m9–m12 are closed.

## 2. Blocker

**N-B1. K = 8 activations in one step all decide on the same state.**
- *The plan:* `ui.pointer` emits up to 8 `ui.activate` in one call (`sf:61`, `ui.md:138`).
- *What the runtime does:* the cascade is breadth first, and each record's handlers see state as of seq − 1
  (`runtime.md:40,66`). So the handler of `activate_2` runs before the records that `activate_1`'s handler emitted
  are folded.
- *The effect:*
  - Two pay taps in one batch each see an open bill, and both emit `till.sale_closed`.
  - "+1" on a quantity loses an update.
  - Any handler that numbers lines from `till.bill` collides.
- *Not rare:* on `FULL` the batch is held and "grows coarser" (`sf:300-301`). A storage stall therefore merges
  several real taps into one batch.
- *Against the plan's own text:* the double-tap example (`sf:224`) holds only for handlers that never read the
  state.
- *Fix:* at most **one activation per `ui.input` step**. The driver closes a batch after each up or activating key
  (review 1's B3 fix). The batches of one refresh are several inputs, all before `ui.vsync`, in the same group, so
  the cost in groups is unchanged. Size `inbox_inputs` in entries a refresh, not in kinds (`sf:257`). Add a test:
  two pays in one refresh give one sale.

## 3. Major

**N-M1. The start step makes two frames with one number.**
- *The plan:* `ui.paint` emits `ui.show {full}` in its `rt.started` call, and `screen.view` rebuilds the table in
  the same step (`sf:482,509-510`). That rebuild ends in `ui.table_set`, then paint's handler, then a second
  `ui.show`.
- *Instance order decides the numbers.* If view runs first, its `ui.table_set` has a lower seq than paint's
  start-step `show_A`. Paint's handler then numbers `show_B` from a dlist that has not folded `show_A`. Both are
  `dlist.frame + 1`, and the "+1" fold check fails. That is B2 again, at every start.
- N21's "`ui.prims` only from `ui.vsync`, once" is false for this design.
- *Fix:*
  - In `rt.started`, paint only settles waits (`ui.fault {UNKNOWN}`) and folds a `full_next` flag. The next paint
    marks its `ui.show` `full`.
  - Alternatively, the view does not handle `rt.started` and posts `ui.frame_wanted` instead.
  - Pin `C(rt.started)`.

**N-M2. The region epoch moves only on geometry, so a changed key at the same rect is accepted.**
- *The plan:* "the frame of its last geometry change" (`sf:218-221`).
- *The effect:* switching a product-grid category keeps every rect and changes every key. A tap aimed at product 17
  at frame f then activates product 33, which the user never saw. Stale taps are the class this rule exists for
  (`ep:195`).
- *Fix:*
  - The epoch moves on any change of a hit row in the region: rect, clip, key, flags or visibility. Not on prims,
    or press highlights would make the tap up stale.
  - Stamp a batch with the oldest frame that may be on screen, not the last one queued for present (`sf:624`).
    The rule is monotone in f, so an older f only refuses more.
  - Test: same rects, new keys, tap → `ui.stale`.

**N-M3. The ladder still breaks BI4 and gives false faults.**
- *Answers lag the awaited frame.* A later show moves the awaited frame (`sf:491-493`), and only a
  `ui.presented` that matches it closes the wait. In a run of frames, the answers always lag by 1–2 frames. A
  drag or scroll longer than 5 s then ends in `NO_ANSWER`, and three of those reach the CPU rung.
- *A tick with seconds left posts nothing.* The plan covers only a tick that finds no wait (`sf:494`). A tick
  that finds the wait open with seconds left > 0 must post a new wake, or the wait is open with none pending
  (`rulings.md:1282`).
- *The start step.* The "wake pending" bit in the part is stale after a restart, so the start step must post a wake
  unconditionally (BI3).
- *A dead display.* `DEAD` (`sf:508`) freezes the screen while taps are still decided against the last frame.
- *Fix:*
  - `presented.frame ≥ awaited` closes the wait, and the countdown resets on each answer.
  - At a tick, open ⇒ post a wake.
  - At `rt.started`, always post a wake.
  - While `DEAD`, the pointer refuses activations.
  - Fuzz with long frame runs.

**N-M4. Keys and text in separate kinds lose their order.**
- *The plan:* layout-independent keys go in `ui.input`, and text goes in `ui.text`, one step later (`sf:303-308`).
- *The effect:* "5" then Enter in one refresh, or in a held batch, confirms before the "5" is inserted, so the wrong
  tendered amount is stored. Backspace runs before the earlier characters.
- *Fix:* one ordered stream. Put a text record in `ui.input` (`what = TEXT`, the code point in `code u32`) and drop
  `ui.text`. A test interleaves text, Backspace and Enter in one batch.

**N-M5. The driver still decides, and the BV1 question names only part of it.**
- *What the driver decides:*
  - when the host counts as stopped ("for N turns", `ep:192`);
  - what to draw: it dims the last frame and draws a hard-coded Bulgarian banner (`sf:536-538`), although "a driver
    is generic" (`docs/architecture.md:703`);
  - to drop taps, against host.md D22, "a driver never drops an input" (`plan/wave5/host.md:140`);
  - to re-seal on rung 1 with no event and no cap, against R9's "a GPU failure is an event" and against "retries
    ... are pure modules" (`architecture.md:701`).
- *The ruling question* (`sf:109`) names only "uploads a stored display list and runs a fixed rasteriser". It leaves
  out the read of `ui.dlist` (D1 is a ruling for the edge's key read), the digest and the scene.
- *Fix:*
  - The scene's prims come from the composition root, or from a stored record that paint emits at start. The
    trigger is the host's own status (`EVHOST_LOW_SPACE`, `POISONED`, closed), not a count of turns in the driver.
  - Every re-seal pushes a recorded `ui.device_event {reason}`, capped per wake.
  - D22 gets an explicit, counted exception for taps on a stopped host.
  - The BV1 question lists all five driver behaviours.

**N-M6. OPFS meets "stored before any reply" only against a crash of the tab.**
- *Not durable:* eviction and "clear site data" delete facts the cashier has already seen (`bd:269-276`).
- *Inverts §8.1:* "a copy that counts once the server holds it" reverses architecture §8.1, where a POS stream is
  the original and the server's is the copy, trimmed only after the ack (`architecture.md:506,514`).
- *No link yet:* there is no link until U9 (`sf:601`), so in phase D nothing ever "counts".
- *Fix:* owner decision D9. The browser build is a test and demo target only: no routed `till.sale_closed`, and
  refused as a till, until links and server acks exist. A standalone browser till needs a window-context
  `persist()` granted, and a fallback rule.

**N-M7. The BI2 entry and the order of work.**
- *The list is incomplete:*
  - the fence/acquire deadline (`sf:480`) is a deadline reader, as in BQ2;
  - GPU timestamps are still planned (`ui.md:273,283`; `ep:380-382`; `vkGetQueryPoolResults` in `ep:232`), while
    UR9 says "none in v1" (`sf:62`);
  - the JS drivers read `performance`/rAF/DOM stamps, which bypass the replaceable port (`bd:297`).
- *The order of work:*
  - `ui.md:306` puts `lib/drv/display`, which is the reader and the BV1 subject, in phase B, before the rulings
    (`ui.md:312-313`).
  - `sf:597` orders it after U4, which waits for the rulings.
  - BI2 says "before code changes" (`rulings.md:1271-1275`).
- *Fix:* list four readers (the display monotonic port for diagnostics and the fence deadline; OS stamps; GPU
  timestamps, nightly only, into `ui.timing`; JS clocks behind `simple_port`), or drop the GPU timestamps. Move U5
  behind the rulings in `ui.md`.

**N-M8. The periodic 600 s wake contradicts BQ3.** The plan adds `lib/mod/wake` from BJ8 (`sf:141,333,357`;
`sf:253`). The owner dropped it: "no subsystem gets a periodic wake" (`rulings.md:1614-1615`). *Fix:* remove the
module and its row in the tick bound. Every wake comes from paint's or `screen.clock`'s own need.

**N-M9. `enforce-perf.md` enforces the revision-1 design.**
- *Stale rows:* 5 (`ui.health`), 9, 15, 16 (animation on `ui.vsync` time), 40–41, 43–45 (`cover_frame` in
  `ui.table`); N2 (`dlopen`); N21 (`most` = 1, prims only from vsync); step 3; `lib/drv/input` (`ep:271`);
  §3.2 (4 groups a tap); §3.3 `ui.timing`; §5 (`dl`, "fixed window or re-seal"); §6 (claims about `ui.md` that are
  no longer true).
- *The effect:* as written, N21 fails the correct design and passes nothing useful.
- *Fix:* regenerate `ep` §2.2, §2.4, §3.2 and §3.3 from `sf` §R, §2 and §4. Then grep for every name in the
  catalog of `sf` §4.

**N-M10. Phase A cannot start, or cannot merge, as claimed** (`ui.md:304,312`; `ep:559-565`).
- *Scope lines:* `lib/ui` is in none of the scope lists (`tools/evscopes.toml:17-21,38`), so the first merge is an
  `evlimits` finding until the lead edits the file. `sf:593` says so; `ui.md:312` says "does not wait".
- *The target branch:* no document names it. `main` is closed (BR1, `rulings.md:1634`), and `wave5` belongs to the
  lead.
- *U3 `pipetab`:* it needs Vulkan headers that are not sysroot members yet (`bd:59,73`). In `lib/ui` it would also
  put Vulkan types in `module_may_use`.
- *U4's harness:* it needs `vulkan` in `system_libs` and a gate pin move (BR1), so it builds outside Buck2 only.
- *`ui-check.sh` in phase A:* step 0 pins VVL, Mesa and the SC stack (`ep:282`), which are built only in §4 item 2.
  Step 9 needs the S1–S6 till workloads (phase C). `verify_w5.sh` greps "10 of 10".
- *The exit check:* "C = Rust = GPU prototype" cannot cover Cyrillic, because the prototype is ASCII.
- *Fix:*
  - Phase A = U1/U2 pure C, merged after the lead's scope edit into a named branch.
  - Put `pipetab` in `lib/io/vkdev`.
  - Write per-phase step sets with a pass line "k of k".
  - Prototype equality on ASCII scenes only, until the Rust/WGSL atlas is updated.

## 4. Minor

1. **`ui.dlist`'s place.** It is a shared instance in `ui.md:64,116` (5 shared instances) and paint's own selector
   in `sf:30,57` (4). AE1 needs paint's own (its wait lives there). *Fix:* `ui.md` follows `sf`.
2. **Groups in the tap diagram.** `ui.md:100-101` commits the input step before the vsync arrives (2 groups);
   `sf:178-203` puts both steps in one group. *Fix:* redraw.
3. **The kfs import table against `ports_kfs_ops_t`** (`lib/base/ports/ports.h:193-202`).
   - `read_all` is missing, and `size` is not an op (`sf:552`, `bd:177`).
   - The lock port is unnamed.
   - `remove` as "truncate + an in-memory tombstone" (`bd:263`) breaks "removal durable" after a crash: the poison
     mark comes back as an empty file.
   - *Fix:* list the ops exactly; persist the tombstones in a two-slot file.
4. **Determinism of the Chrome replay.** "Same OPFS log as native" (`bd:316`) needs a scripted `wall_ns` (every
   step's `time_us`), scripted refresh points and a scripted `ui.timing`. *Fix:* say so in the harness.
5. **Wasm imports and §4.1/§3.4.**
   - Those sections govern modules (G1 on module objects), so the host core and the web root may import ports.
   - The gate's own `c_wasm` model is "everything through memory and exports" (`gate:docs/toolchain.md:274-276`).
   - *Fix:* `--expect-import` (already in G), plus a source rule that only the web root declares `import_module`.
6. **`lib/io` is limits-exempt** (`tools/evscopes.toml:41`), so `lib/io/vkdev` and `lib/io/surface` escape the
   20-line and 4-parameter rules that risk 4 relies on. *Fix:* add both to `limits.checked`.
7. **Wanted-frame coverage.** A routed `pos` menu change folded into `till.menu` has no handler, so nothing posts
   `ui.frame_wanted`, and the old price stays on screen. *Fix:* a static test over the plan: every kind folded by
   a selector the view reads has a handler that posts `ui.frame_wanted`.
8. **`C(ui.input)`.** It assumes "the demo's 2-record bill cascade" (`sf:249`), but `screen.nav` and `bill.pay`
   (routed `sale_closed`) also handle `ui.activate`. *Fix:* the pinned test takes every handler.
9. **The fold check.** "The fold … checks that it is +1" (`sf:201`): a fold cannot refuse. *Fix:* define it as a
   saturating fault counter in the part.
10. **The full upload.** After a group with two frames, the full upload reads a dlist newer than the
    `ui.show` it answers (`sf:207`). *Fix:* answer with `dlist.frame` read with it.
11. **Wording in R13 and UR6.** R13 (`ui.md:138`) says "one batch per presented frame"; it is per refresh. UR6
    (`ui.md:152`) says "a handler does not see its own step's deltas"; precisely, it does not see records emitted
    by its own call or later. "Lead" in §1.4 mixes the wave-5 lead and the UI lead (`sf:661`).
12. **The read tip.** `sf:3` read W5 at adfba535, and the plan base is 838159d6. *Fix:* re-check the cited lines
    at the base.
13. **Task numbers.** The U numbers and dependencies differ in `ui.md:304-310`, `sf:591-601`, `bd:483-498` and
    `ep:557-574`. *Fix:* one table in `ui.md`; the others refer to it.
14. **Unsolicited `ui.vsync`.** A refresh with input pushes a vsync with no want, so a long drag pushes 4 inbox
    entries each refresh; on slow storage that is `FULL`. *Fix:* push a vsync only when the previous `ui.show` was
    delivered.

## 5. What to do before sign-off

Fix N-B1, N-M1 to N-M4 in `sf` and `ui.md`. Rewrite `ep` (N-M9). Put N-M5 to N-M7 into the questions for the lead
and the owner (BV1 with its full list, BI2 with four readers, D9 browser durability). Drop the periodic wake
(N-M8). Restate phase A (N-M10). A third review can then be a short consistency pass.
