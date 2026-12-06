# Review 3 of the UI plan (revision 3): consistency pass

*2026-12-06 · read-only · branch `ui/plan` at 9f4e17d1 · `sf` = `plan/ui/simple-fit.md`, `bd` = `plan/ui/build.md`,
`ep` = `plan/ui/enforce-perf.md`; `rt` = `plan/wave5/runtime.md`, `ru` = `plan/wave5/rulings.md`.*

**Verdict: not ready for owner sign-off.** `sf` and `ui.md` now agree on the design, and every round-2 fix is in
`sf`. Three things stop sign-off. First, one new correctness hole (R3-B1, a one-line fix). Second, the integration
branch name, which git refuses (R3-M1). Third, `ep` still enforces parts of the revision-2 design: its N21, N19 and
N24 would fail the design that `sf` specifies. All the edits are mechanical and listed in §5.

## 1. Round-2 findings

| # | State | Evidence; what is left |
|---|---|---|
| N-B1 | closed | `sf:70`, §2.3, §2.5; `ui.md:140,151`; `ep:173,202,259` |
| N-M1 | partly | Closed in `sf:72,467` and `ui.md:154`. In `ep`, three places contradict UR12. `ep:163`: `ui.fault {UNKNOWN}` and "always posts a wake". `ep:261`: "`rt.started` posts a wake", against `sf:480`. `ep:258`: N21 says "`ui.table_set` only from `screen.view`'s `ui.vsync` handler", but `screen.view`'s `rt.started` handler emits `ui.table_set {START}` (`sf:72`), so N21 fails the design. `ep:667` says "paint's start step shows nothing", but it makes the one show |
| N-M2 | closed | `sf:73,215-226`; `ep:200`; `ui.md:154` |
| N-M3 | partly | Closed in `sf:74,459-481`. `ep:163,259,261` refuse only "activations while `DEAD`"; `sf:227,473` and `ui.md:136` refuse every input while `failed`. See R3-B1 for the digest check |
| N-M4 | closed | No `ui.text` remains, apart from history notes (`sf:19,71`; `ep:9,19,646`) |
| N-M5 | partly | Closed in `sf` §R.2 and §5.3 and in `ui.md:136,156,327`. `ep:197`, `ep:256` (N19) and `ep:630` still say "taps … dropped and counted, an exception to D22", against UR15 (hold, push later, refuse as stale: `sf:497-503`). `ep:628` lists five driver behaviours; `sf` §R.2 and `ui.md:327` list ten |
| N-M6 | partly | `sf:528-532`, `bd:235-238`, `ep:205` and `ui.md:335` are right. `ui.md:210-211` ("counts as durable only once the server holds it") and `ui.md:358` ("the server copy is the durable one") still invert architecture §8.1 and contradict D9 |
| N-M7 | partly | `sf:117-123` and `ui.md:147` list five readers, and U5 waits for the rulings (`ui.md:310-312`). `ep:16,174,629` list four, so the reader numbers differ: `ep:413` makes GPU timestamps reader 3, `ep:415` makes OS stamps 2, `ep:427` makes JS 4; in `sf` they are 4, 3 and 5. `ui.md:147` says every reader writes only `ui.timing`, but `sf:120` sends the fence deadline to `ui.device` |
| N-M8 | closed | `sf:74,243`; `ep:12,258` |
| N-M9 | partly | Most of `ep` is regenerated, with the gaps listed above. Still stale: the header (`ep:7-8,19-20`, "follows … rev 2"), all of §6 (`ep:646-656`, which describes rev-2 text that no longer exists), the #44 bounds (`ep:202`: 1,475,352 and 852,672, where `sf:237-238` has 1,475,408 and 852,728), and the §3.2 figures (`ep:397-400`, see m-a) |
| N-M10 | partly | Closed: a branch is named, `pipetab` is in `lib/io/vkdev`, the step sets are staged by phase, and prototype equality is ASCII only. Left: R3-M1 (the branch name), R3-M2 (who writes the scope lines), R3-M3 (ui-check runs before `verify_w5.sh` but reads its results) |
| m1 (r1) | partly | `ui.md:284` = `sf:265` = 3,208 B. `ep:397-400` has 3,224 B, 1,072 B, 21.4–35.5 MB and 23,000/46,000 |
| m2 (r1) | partly | `ep:429-432` lists the rev-2 `ui.timing` fields and marks the rest **[sf3]**; `sf:374` has `gpu_raster_max_us` |
| m1, m2, m4–m10, m12 | closed | `ui.md:64,118`; `ui.md:102,107`; `bd:272-276`; `bd:165-172`; `bd:427`; `sf:77`; `sf:239-240`; `sf:196`; `sf:471`; `sf:4-5` |
| m3 | partly | Tombstones are durable (`bd:225-228`). `sf:520-521` omits `lock_held` and names the clock imports `wall_ns`/`monotonic_ns`, also used in `ep:260`. `bd:157-160` and `ports.h:44,72,257` have `clock_now_ms`, `wall_now_utc` and `held`, and `bd:146` says `sf` follows `bd` |
| m11 | partly | `sf:66` is fixed. `ui.md:148` keeps "does not see its own step's deltas (runtime.md:4228)" |
| m13 | partly | See §2, task ids |
| m14 | partly | `sf:178` and §R.2 #5 push a vsync on "a want **or an input**". `ep:207,256` say "only after a `ui.frame_wanted`" |

## 2. Contradictions between the four documents

- **Kind names.** The kinds are consistent: no `ui.text`, `lib/drv/input`, `dlopen` or `ui.device_event`; one
  driver, `lib/drv/display`; `pipetab` under `lib/io/vkdev` everywhere. Two exceptions:
  - `ui.md:79` draws the re-seal → `ui.device` edge from the input half; it belongs to the display half.
  - `ep:163` has `ui.fault {UNKNOWN}`, where the `sf:391` catalog has `START`.
- **Numbers.**
  - Step bounds, the inbox (40), the burst (32), per tap (3,208 B, 3 groups, 6 fsyncs) and the step counts per phase
    (A 5, B 9, C 10, D 12) agree across `ui.md` and `sf`, and `ep:310` matches `ui.md:227,299`. I re-added the
    `sf` §2.5 and §2.6 arithmetic: correct.
  - **Drag all day:** 5.6 GB in `ui.md:288` and `ep:400`, 5.5 GB in `sf:273`. Both are 24 h × 1,064 B × 60; the
    model's day is 12 h (`sf:160`), which gives 2.8 GB.
  - **Day groups:** the `sf:271` rows sum to 22,760 (14,400 + 3,600 + 2,160 + 2,600), not ≈ 22,900. Nit.
  - **Glyphs:** 289 in `ui.md:139,308`, `bd:35,97`; "about 300" in `sf:432`. The 289 set (`bd:34`) has no U+2026 "…",
    which truncation draws (`sf:433`, `ep:182`), and no U+FFFD, which the decoder produces (`sf:423`, `ep:171`).
    With „ “ – — … and U+FFFD it is 295. Re-run the atlas probe for 295 glyphs (marked [U] until it is re-run).
- **Task ids and what each task waits for.**
  - The offscreen Vulkan harness is U3 in `ui.md:309` and `sf:558`, but "U4's harness" in `bd:462` and `ep:319`.
  - `[[application]] uidemo` "comes with U7" (`bd:434`); `uidemo` is U6.
  - U7 waits for the phase-D gate items (`ui.md:314`), but `bd:454` and `ep:322,615` put U7 in phase C, whose gate
    items are "none beyond B". Move U7 to D.
  - U9 waits for D8 in `ui.md:316` only; U10's scope differs (`ui.md:317` against `sf:566`). Nits.
  - U3's exit check "C = GPU (bin)" needs U2's C bin twin, and "one run on the real GPU" needs the owner's go
    (`sf:621`). Neither is in "Waits for".
- **Coordination owners.**
  - **The scope lines (R3-M2):** `ui.md:293-295` and `bd:20-21,438` say the UI lead writes them on `ui` and the wave-5
    lead accepts them at merge-back. `sf:320,556` and `ep:316,625` say the wave-5 lead makes the edit, and
    `ep:625` adds "Phase A cannot merge without" it. `bd:424` adds `view_may_use`, which `sf:321` omits.
  - **The D22 question:** `ui.md:339` and `sf:505` say "is the dead-host reading acceptable"; `ep:630` asks for a
    drop-and-count exception. See N-M5.
  - **`verify_w5.sh`'s new grep and counts (`ep:325`):** no owner is named. It is the wave-5 lead's script
    (`/data/simple-wt/verify_w5.sh`, which today greps only "5 of 5 checks").

## 3. "Starts now" (`ui.md:319`)

- **R3-M1. Branch `ui` cannot be created.** The plan's own branch is `ui/plan`, and git refuses `ui` next to it:
  `fatal: cannot lock ref 'refs/heads/ui': 'refs/heads/ui/plan' exists` (reproduced in a scratch repository;
  worktrees share refs). So U1 and U2 cannot start as written. Rename one of them, for example integration branch
  `ui-int`, or rename `ui/plan` to `ui-plan` before cutting `ui`. Update `ui.md:292`, `bd:20` and `ep:317`.
- **U1:** can start once the branch exists. Merging it needs R3-M2 settled and R3-M3 fixed.
- **U2:** waits for U1 (`ui.md:308`). "Starts now" should say that the atlas generator and the goldens can start in
  parallel, and the rest after U1.
- **U3 outside Buck2:** can start; the SC stack is in `/data/simple-ui/vksc`. Plain VVL is not built yet
  (`ep:633`), the C = GPU check needs U2, and the real-GPU run needs the owner's go.
- **R3-M3. The merge order is circular.** `ui-check` runs before `verify_w5.sh` (`ui.md:297-300`, `ep:283`), and
  verify greps ui-check's last line. But the `ids` step checks ids "passed in both of verify's modes" (`ep:298`),
  and the `perf` step takes "head binaries from verify's build" (`ep:501`). On the first phase-A merge that output
  does not exist. Fix: verify builds and tests first; then `ui-check` runs on those outputs; then a final grep, kept
  in verify, checks ui-check's line.

## 4. New blocker

**R3-B1. Lagging answers fail the digest check, so a drag raises false DIGEST faults.**
- **What UR14 says:** any `ui.presented` with frame ≥ the oldest awaited answers the wait, and "digest equal" gives
  `ui.shown` (`sf:74,464`).
- **What `ui.dlist` holds:** only the current display list and its digest. The part list (`sf:451-457`) and §4.2
  keep no per-frame digests.
- **Why answers lag:** the driver pushes the next `ui.vsync` once the previous show is *delivered*, not presented
  (`sf:178`, §R.2 #5). Two frames are in flight (`bd:247`). `ui.presented` is may-wait, and inbox order is kept
  (`ru:1650-1653`).
- **The effect:**
  - The answer for frame N is often handled after frame N+1 has folded. Its handler sees state as of seq − 1
    (`rt:40,66`), so it compares digest(N) with digest(N+1).
  - That is a mismatch, so paint emits `ui.fault {DIGEST}` and sets `failed = 1` (`sf:465`). Every input is then
    refused (`sf:227`), and the ladder moves to the CPU path and to `DEAD`.
  - This breaks `a_long_drag_with_lagging_answers_never_faults` (`sf:478`), the very case UR14 exists for.
- **Fix:** paint's part keeps a ring of (frame, digest) for unanswered frames. It is sized by the frames in flight
  (for example 4: a `CAP` row, tested at cap and cap + 1). The fold of `ui.show` appends to it. An answer is checked
  against its own frame's entry. An answer for a frame not in the ring changes nothing. Add the ring to `sf:451-457`,
  `sf:464`, `ep` #5 and N24.

## 5. Edits needed before sign-off

1. **`sf` §5.1:** the digest ring (R3-B1). Also say whether the fold of `ui.fault {START}` sets `failed`. It must
   not, or every start refuses input until the first answer.
2. **Branch name:** rename per R3-M1 in `ui.md:292,319`, `bd:20,436-445` and `ep:317`.
3. **Scope lines:** pick one writer (R3-M2) and make `sf:320,556`, `ep:316,625`, `bd:20-21` and `ui.md:293-295`
   say the same. Add or drop `view_may_use` in both `bd` and `sf`.
4. **The merge order (R3-M3):** fix it in `ui.md:297-300`, `ep:283,298,325-332,501`. Name the owner of the
   `verify_w5.sh` change.
5. **`ep` against UR12, UR14, UR15 and UR16:**
   - #5 (`:163`), N22 and N24 (`:259,261`): `START`; no wake from paint's `rt.started` handler; refuse every input
     while `failed`.
   - N21 (`:258`): add `screen.view`'s `rt.started` handler as a table writer; "exactly one `ui.show` in the start
     step".
   - #39, N19 and §5 (`:197,256,630`): hold, push later, refuse as stale; no drop. Ask for the dead-host reading.
   - §5 (`:628`): ten behaviours.
   - `:16,174,629` and M3, M5, M17: five readers with `sf`'s numbers.
   - #44 (`:202`): `sf`'s bounds.
   - #49 and N19: "a want or an input".
   - §3.2 (`:397-400`) and the `ui.timing` fields (`:429-432`): `sf`'s values.
   - Header (`:7-8,19-20`): delete the rev-2 lines. §6 (`:646-656`): delete the first three bullets. `:667`: fix
     "shows nothing".
6. **`ui.md`:**
   - `:210-211` and `:358`: replace with the D9 statement.
   - `:148`: UR6 wording as `sf:66`.
   - `:147`: the fence deadline goes to `ui.device`.
   - `:79`: draw the re-seal edge from the display half.
   - `:288`: the drag figure for 12 h.
7. **Glyphs:** a 295-glyph atlas with "…" and U+FFFD (re-probe), in `ui.md:139,308`, `bd:34-35,97` and `sf:432`.
8. **Tasks:** harness = U3 (`bd:462`, `ep:319`); `uidemo` = U6 (`bd:434`); U7 in phase D (`bd:454`,
   `ep:322,615`); U3's exit check waits for U2 and needs the owner's go for the GPU run; `sf` §7 follows `ui.md` §5.
9. **Port names:** `sf:520-521` and `ep:260` follow `bd:157-160`.

With these done, I expect the plan to be ready for owner sign-off without another full review. A grep for the
names and numbers in this file is enough to confirm the edits.
