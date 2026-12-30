# evreplay: verification replay of a raw event file

`evreplay_run` opens a raw event file read-only, builds a plan of its own from the application it is given (strict
mode), and re-runs every step stored in the file with today's code, comparing each produced record with the stored
one byte for byte (all but the version in its head, below). It never writes the file, the poison mark or anything else: it opens with `read_only`, so a
torn tail is reported and not cut, and a poison mark does not stop it. It allocates nothing, uses no recursion and
keeps all its working memory in the caller's `memory`. `evreplay.h` is section 3.11 of
`plan/wave5/runtime.md` plus the two lines of T520b (`unrouted_step` and its padding); the contract is section 10.2 and
10.3 there.

Source files, by concern: `src/evreplay_run.c` (memory, configuration, plan, open, report), `src/evreplay_walk.c`
(the visit, stored-record checks, end of the walk), `src/evreplay_step.c` (re-running a step and comparing),
`src/evreplay_fold.c` (folding stored records, the refold after a refusal), `src/evreplay_link.c` (`evlink`,
IMPORT marks, pending), `src/evreplay_report.c` (result mapping, report fields), `src/evreplay_query.c` (states
and numbers after a replay).

## What it proves and what it does not

A replay that ends `EVREPLAY_SAME` proves that:

- every committed group of the file is intact (CRC, framing, group commits), apart from a torn tail it reports;
- the systems and catalogs of every OPEN record match the build (section 8.5), and every routed record was
  delivered in the order, with the kind and with the bytes the routes of the OPEN in force require;
- every step outside the imported range, re-run by today's code on the state folded from all earlier records,
  produces exactly the stored records, CRCs included, but for the version in their heads, and no step crosses a group or is left unfinished;
- therefore the states replay ends with equal the fold of the file, which is what a host recovers.

A step that read blobs is re-run with the blob function of `evreplay_config`, under the host's rule of two blob
windows per handler call (`lib/rt/evstep/README.md` "Blobs"): a step the host refused with `EV_REFUSED_BLOB_WINDOWS`
is refused the same way and replays `SAME` (`evreplay_steps_test.c`, `replay_refuses_a_third_window_as_the_host_did`).

It does not prove:

- anything about the imported range beyond layout and `seq`: its records are folded, not re-run, and the links
  inside it are not checked (section 10.3);
- that a driver input is the one the outside world sent: the stored input is taken as given, so an input whose
  payload or stamp was changed and resealed still replays the same when its outputs do not depend on the change;
- anything about the fields of an OPEN record that only the host uses to place cursors or outlet sets beyond what
  `evlink_apply` checks (positions are checked not to skip a routed record, not to be exact);
- which version wrote a record: the number in its head (`ev_head_version`) is taken as stored, not judged. An `rt.version` record
  is a start step of its own, like `rt.started`, and its payload is taken as given (`a_file_with_rt_version_replays_same`);
- that the torn tail held nothing of value, or that records not yet delivered (`pending`) will ever be;
- anything about the steps of removed routes beyond layout, `seq` and links: they are folded, not re-run, and
  `report.unrouted` counts their records;
- anything when `fold_only` is set: then no step is re-run (below).

## The handle's state fields

- `in_step`: a step has been re-run and its produced records are being compared with the stored ones.
- `refused`: the step being compared was refused by `evstep_run`; at its end the system's states are refolded.
- `unrouted_step`: the records that follow belong to the step of a removed route and are folded, not re-run; cleared
  by any record that does not continue that step and by the end of the group.
- `unrouted_reserved`: padding, zero.
- `watched`: group mode is on for this run (below, "Step mode and group mode"); `stepped`: a step ran in the current
  group; `rerun`: the group check failed; `reran`: `evreplay_run` ran the file again in step mode.

All are zero when `evreplay_run` starts, whatever the handle held before.

## The walk

1. Check the configuration and compute the memory it needs; build the plan in strict mode (`WIRING` when it does
   not build); zero the step area; start `evlink` in replay mode (recovery mode with `fold_only`).
2. Open the file with `rawfile_open`, `read_only`, `group_max` = `group_bytes`; `rawfile` checks the header, the
   records and the group commits, and visits each record of a committed group after its COMMIT.
3. For each EVENT or RECEIVED record (with `fold_only`, except a newer build's, below): its system must be in the build (`SYSTEMS`); its kind must have an entry
   there and pass `evcat_layout`, and its `seq` must be the system's next number (`SEQUENCE`).
4. Inside a step: give the produced record the version of the stored one and seal it again (only when that number is not
   0), then compare the two, bytes 4 onward first and the CRC last
   (`DIFFERENT` with the first differing byte); a record of another group is `DIFFERENT` at byte 0. Then apply it to
   `evlink`. When every produced record has been matched the step ends; after a refused step, the system's states
   are cleared and refolded from byte 64 to the end of that step.
5. Outside a step, every record goes to `evlink_apply` first (OPEN and IMPORT records end there; an ended IMPORT
   mark's last `seq` of each system must equal the last one walked, `SEQUENCE`).
6. An EVENT or RECEIVED record inside the imported range, or any with `fold_only`, is folded with `evstep_fold`
   and counted in `imported` when in the range.
7. Otherwise it must start a step: an EVENT with `cause` 0 or a RECEIVED (`ORPHAN` otherwise). `evstep_run` runs
   it as a stored input at the record's place in its group, with `check_states` (below, "Step mode and group
   mode"). A RECEIVED whose route this build
   removed (the OPEN in force had it) is not an input any more (`EVSTEP_NOT_INPUT`): it is folded together with
   the EVENT records with a `cause` that follow it directly in the same system and group, the outputs the old
   build's step wrote; each goes through `evlink_apply` (so outputs routed onward are still delivered and checked),
   none is re-run, the step counts in `steps` and every record of it in `unrouted`. Any other `EVSTEP_NOT_INPUT`
   (an EVENT with `cause` 0) is `ORPHAN`.
8. At the end: a step still open is `DIFFERENT` at the offset where its next record should have been; a begun
   import without an ended mark is `IMPORT` (not with `fold_only`); then routed records not yet delivered are
   counted into `pending`.

## Results

| Result | Meaning | What the operator should conclude |
|---|---|---|
| `SAME` | every check passed | with `unrouted` 0, today's code reproduces the file; with `unrouted` N, it reproduces it apart from N records of steps of removed routes, folded and not re-run; `evreplay_state` gives the recovered states |
| `ARG` | a NULL or misaligned pointer, an empty or long name, a group or window size out of range, a system whose step does not fit a group, a file whose `group_max` exceeds `group_bytes` | fix the call; the file was not judged |
| `MEMORY` | `memory_bytes` below `evreplay_memory_bytes`, or plan tables too small | give more memory or larger tables |
| `WIRING` | the application does not build in strict mode; `report.wiring` says why | fix the application; the file was not read |
| `MISSING` | the file does not exist | check the name and the directory |
| `POISONED` | the guard says the file was poisoned in this process | a host failed a write; replay a copy after a restart |
| `IO` | a read failed | the storage failed; retry, then check the disk |
| `CORRUPT` | the header, a record, a CRC or a group commit is damaged, or an IMPORT body is malformed | the bytes on disk are not what a host wrote; restore from a copy |
| `CATALOG` | a catalog head of an OPEN record differs from the build's | the catalogs changed incompatibly since the file was written |
| `SYSTEMS` | a system name of an OPEN record, or a record's system number, does not match the build | the application's systems changed, or the file belongs to another application |
| `SEQUENCE` | a kind unknown to its system, a payload failing `evcat_layout`, a `seq` not next, IMPORT marks out of order, an ended mark whose last `seq` differs | the stream was edited or written by something other than a host or the converter |
| `ORPHAN` | a record outside a step that cannot start one (an EVENT with a `cause`), or a stored record left over after a step | the old code emitted something today's code does not, or records were inserted |
| `LINK` | a RECEIVED record not the next routed record, with the wrong kind or bytes, or with its origin in its own group, or an OPEN position past a routed record; `report.links` says which | delivery was wrong or the file was edited; the cursor of `report.system` is at fault |
| `IMPORT` | the file begins with an IMPORT mark and has no ended mark | the conversion did not finish; replay with `fold_only` to see its states |
| `DIFFERENT` | a re-run step produced other bytes, crossed a group, or did not finish | today's code would not write this file; see the difference report |

## Step mode and group mode

`evreplay_config.check_steps` picks how much of the state guard (`lib/rt/evstep/README.md`, "The near guard") runs
on each re-run step. False (the default) is group mode; true is step mode, the guard of every step as before.

- Step mode: every handler and fold call of a re-run step digests every state of the application before and after
  (`check_states`, no `near`). The host test kits keep it.
- Group mode: `evreplay_run` hands the engine `near`, a list of every stateful instance in address order
  (`evreplay.watches`, at most `EVREPLAY_WATCHES`, 512), with the replay's page cache. Each call checks the cheap
  regions as before (plan, step bytes, guard window, scratch, the area past the step) and, of the states, only its
  home state near the call (4 KiB on each side of the bytes a fold owns, or the first and last 4 KiB of a handler's
  state) and the 4 KiB edges of the two neighbouring states. From time to time a full pass compares every state with a
  running 64-bit word sum kept up to date by the owned bytes the folds changed (`evreplay_sums_hold`).
- A full pass reads every byte of every state, so it does not run after each group. It runs at the start of a group
  once 16 groups with a re-run step have passed since the last one (`EVREPLAY_SUM_GROUPS`) or once the walk is 65,536
  file bytes past it (`EVREPLAY_SUM_BYTES`), whichever comes first; when the walk ends; and before a refused step's
  states are cleared and refolded, which would otherwise start the sums afresh over a spoiled state.
- Folds of stored records outside a re-run step (the imported range, a removed route's step) are not checked call by
  call in either mode. Before the first re-run step, group mode marks the states they touch stale and that step sums
  them again (`evstep_near_settle`); from then on they move the sums by their owned bytes like any fold.
- When the full pass fails, or when a group-mode run ends `DIFFERENT` for any reason, `evreplay_run` runs the file
  again in step mode and returns that run's result and report: a failure is always reported exactly as step mode
  reports it (`evreplay.reran` says that it happened). A walk that stops at any other error (a damaged or wrong record,
  a broken link) takes a full pass first, so a far write made before it is not hidden behind the later error. A
  group-mode run that ends `SAME` is not re-run. With `evreplay_config.first_difference` a `DIFFERENT` run is not run
  again either: its report names the record where the files part, without the second, much slower run that names the
  call (a failed full pass is still run again).
- The pass before a refold sees the states while a refused step's own damage is still in them. A good log that holds a
  refusal by the guard itself (a handler wrote a state, a fold wrote past its bytes or changed its payload) therefore
  always runs a second time in step mode, and still ends `SAME`; it costs time only. Such a log needs `check_states`
  on the host that wrote it.
- `fold_only` re-runs no step, so it watches nothing in either mode.

What group mode gives up against step mode: a write into a state far from the writer that is taken back exactly
before the next full pass, so at most 16 groups or about 65 KiB of file later, is not seen (the pass finds the state as
it should be). Any other far write is found at a full pass instead of at its call, and the re-run then names the call:
one that stays, one the owner of the state later overwrites or clears (the sum moved by the difference of the owned
bytes, not to their new value), one taken back after a pass, and one into a state that is refolded afterwards. Tests:
`tests/evreplay_stride_test.c` and `tests/evreplay_near_test.c`
(`a_far_write_left_in_place_reruns_and_reports_the_step_refusal`, `a_different_file_in_group_mode_reruns_for_the_step_report`,
`a_clean_file_replays_same_in_group_mode_without_a_rerun`, `step_mode_watches_nothing`).

## The imported range and `fold_only`

A converted file begins with a begun IMPORT mark and ends its imported range with an ended mark. Every EVENT and
RECEIVED record before the ended mark (while `evlink_last_step_group` is 0) is checked for system, layout and `seq`
and folded; nothing is re-run and no link is checked. `report.imported` counts these records (the marks are not
counted). The ended mark lists each system's last `seq`, and replay checks them against the records it walked. A
file without IMPORT marks is replayed in full.

With `fold_only`, every record is treated as imported: checked, folded, never re-run; `evlink` runs in recovery mode
(identities and IMPORT order still checked, delivery not), and an unfinished import is not an error. The states it
ends with are the states a host recovers, so `fold_only` answers "what does this file hold" for files replay
cannot judge yet.

### A file a newer build wrote

With `fold_only`, a record of a system or kind that only a newer build has is skipped by the host's rule
(`lib/rt/evhost/README.md` "A file a newer build wrote"): `evlink_is_future` or `evlink_ahead_covers` says so from the
OPEN in force, the record's `seq` must still be the system's next number, its links are applied, and it is not folded.
`report.skipped` counts these records (`records` includes them), and `report.future_systems` and
`report.ahead_catalogs` say what the last OPEN carried. The result is `SAME`, so a caller that needs the whole file
must check that `skipped` is 0. A kind past the count an ahead catalog carries is still `SEQUENCE`, and a system no OPEN
listed is still `SYSTEMS`. Without `fold_only` nothing is skipped: a newer file is `CATALOG` or `SYSTEMS`, and
`skipped` stays 0.

## The difference report

On `DIFFERENT` (and on every failure of a record) the report names:

- `system` (index) and `step_seq`: the step being compared (the input's `seq`);
- `offset`: the file offset of the stored record that differs, or where the missing record should be;
- `byte`: the first differing byte inside that record (0 for a record of another group or a missing one; 0 to 3
  only when nothing but the CRC differs);
- `steps`, `records`, `imported`, `unrouted` so far, and `links` when `evlink` refused the record.

On `SAME`, `system`, `step_seq`, `offset` and `byte` are 0, and `torn_bytes`, `pending` and `unrouted` hold the
tail, the undelivered count and the records of removed routes folded without a re-run.

## A plan built once (`evreplay_plan`, ruling CJ1)

`evreplay_plan(replay, application, tables, wiring)` clears the handle and builds its plan exactly as a run does
(`evplan_build` in strict mode, so `evreach_check` and with it `evwire_check` and `evcat_check` of every catalog);
`wiring` gets the same report a run would hold. Only on `SAME` is the handle marked planned (`planned` holds `EVREPLAY_PLANNED`; a dirty handle holds anything
else and counts as unplanned). A later
`evreplay_run` on that handle with the same application and the same tables (pointers and caps) keeps the plan,
clears every state to its initial value as a build does, and copies the planned wiring report into its own report;
everything else in the handle is cleared as before. A run with another application or other tables clears the whole
handle and builds its own plan. The plan is evreplay's own check: no caller can hand in a plan, and a run never
starts without one that passed. A failed run keeps the plan, but the accessors still answer only after `SAME`.
Tests: `tests/evreplay_plan_test.c` (a planned handle gives the counts, `seq` and states of fresh runs, fold-only
and full, twice; other tables or another application rebuild; a failed plan is not kept).

## Memory

`evreplay_memory_bytes` is `2 × round8(group_bytes + 40) + (systems + 1) × window_bytes`: the step area (one group
and its COMMIT), the walk buffer `rawfile_open` reads groups into (the two cannot share, because steps are re-run
while the walk buffer still holds the group), one cursor window per system for `evlink`, and one spare window for the
refold and the import check. `scratch` is passed to the handlers. Nothing else is used: the `evreplay` value, the
plan tables and the guard are the caller's. Stack frames are below 512 bytes.
