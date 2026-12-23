# run.disk

Pure module of the `run` subsystem of the `factory` system (#772).
It starts the program row `factory-disk-watch`, reads its output lines, and writes `run.disk.free`, `run.disk.size`, and `run.disk.same`.
Its state is `run_disk_state` (selector `run.disk`, 35,952 bytes): `disk_book` (35,920 bytes) followed by `run_disk_look` (32 bytes).
It does no I/O, allocates nothing, holds no writable static data, and never recurses.

## Watch setting

- `run.disk.watch` carries one byte `watch` with no bound in the catalog.
- Values today: 1 on, 2 off because the program is missing, 3 off because the work directory is too long.
- The module stores `watch` as received, so an unknown value such as 4 is stored and read back.
- Only 1 means on. Zero and every other value mean off, both in the fold and in the module.
- While off, the module emits no records and no wakes.

## Starting a look

- A look starts only when `watch` is 1 and no look is running.
- The first look runs on the first tick after a start or after `watch` became 1, never in the start itself.
- A look that ran when the factory stopped keeps its step id over the restart. `run.keep` reports its loss; until then no second look starts.
- After a good learning look the next look runs on the next tick, at most 8 times in a row.
- After a good normal look the module rests 60 seconds. The program normally lives 900 seconds; one that ends at once with 0 is then started about once a minute and not every second.
- After a failure the wait is 1, 2, 4, 8, 16, then 30 minutes. A good look resets the count to 0.
- The request uses step id `steps_id(tick_seq, STEPS_DISK)` (field 42), program `factory-disk-watch`, cwd `hooks`, wall limit 3,900,000 ms, both streams, and two arguments: the least life in seconds and the list.
- **A normal look** has the life `900` and the list from `disk_look_write`.
- **A learning look** has the life `0` and the list `none`: it lists the places and folders and ends at once. The very first look is one, and so is the look after one that found 32 new folders or more, because there may be more of them. After 8 learning looks in a row, as many as fill the table, a normal look comes in any case.
- The room for `disk_look` (32 `disk_book_due_item` and 1,024 bytes of text) lies in the scratch room.
- `last_read_us` is the time of the last `run.disk.size` with a reading or of the last `run.disk.same`. Before anything was ever read it is the time of the first look asked for, so that `-now` also comes on a machine that is under pressure from its first minute.

## Reading lines

- Each `proc.output_stored` of stdout for the running look is split with `diskline_next`. A line that is not whole or not valid is skipped; its folder is asked again.
- `FREE`: `run.disk.free` when `disk_book_free_news` is true, with the level from `disk_book_level`.
- `SIZE`: `run.disk.size` labelled by `run_disk_label` when `disk_book_news` is true, otherwise the number goes into one `run.disk.same`.
- `FOUND`: `run.disk.size` with state `FOUND` and all numbers 0 (including label, reason, and run id), for a folder without a row, or when its root, hidden mark or name changed.
- `GONE`: `run.disk.size` with state `GONE` (label, reason, and run id 0) when a row exists.
- `END` names the last place the program was given. Each active place of the table with a higher number gets `run.disk.free` with state `GONE`. `END` with `done` 0 is no failure.
- A folder of a place the table does not know, and a new folder when the table is full (256 rows), gives no record. Such a folder does not count as found either. A full table therefore means: perhaps not all folders are listed. A folder that is gone gives its row back.
- Each record is folded into the scratch copy before the next line is judged.

## Labels

Before `disk_book_news` runs on a `SIZE` line, `run_disk_label` fills `run_id`, `label`, and `reason` using `disk_rules_run`, `run_ledger_find`, and `disk_rules_judge`.
`FOUND` and `GONE` records always keep `label`, `reason`, and `run_id` at 0.

- `place`: root 0 is `DISK_PLACE_WORK`, root 1 is `DISK_PLACE_RUNS`, root 2 is `DISK_PLACE_CACHES`, and every other root is `DISK_PLACE_OTHER`.
- `name`: from the line; the program sends a hidden name empty.
- `bytes`, `rebuild_bytes`, and `newest_us`: from the line.
- `whole`: true when `state` is `RUN_DISK_STATE_WHOLE`.
- `changed`: `disk_book_changed` against the row before this reading (a first reading counts as changed).
- `now_us`: `ev_head.time_us` of the output event.
- `mirror_whole`: asked only for names starting with `mirror.` or `gate-mirror.`. True when the table holds another row (another number) of root 0 named exactly `mirror` or `gate-mirror`, read whole and within the last 24 hours.
- `run_preparing`: true when any row of `run.ledger` is in `RUN_PHASE_PREPARING`.
- `stage`: mapped from the ledger row's phase; preparing, running, harvesting, publishing, and discarding map to `DISK_STAGE_AT_WORK`; ready, published, failed, and discarded map to their own stage; every other value maps to `DISK_STAGE_NONE`.

A label only names what was true at the moment of that reading.
Nothing may be deleted by a label alone.
A folder is judged again only when it is read again. A new name takes the label away at once: the record `FOUND` carries label 0, and the next reading judges the folder by its new name.

## Endings

`proc.exited` with exit 0 is good. All other endings are failures. An ending is taken also when the watch is off by then; nothing new is asked for.

## The gap of the hurry look

The hurry look goes by what is known: folders that moved before come first, then the large ones.
A small folder that never moved before is asked for only in one of the next looks, 8 folders at a time.

## Limits

| Step | Records at most |
|---|---|
| tick | 1 `run.wanted`, 1 `clock.wake` |
| output | 16 `run.disk.free` (8 from lines, 8 places gone), 64 `run.disk.size` (32 answers, 32 found), 1 `run.disk.same` |
| any other | 1 `clock.wake` |

What is over a limit is left out and comes again in a later look. `EV_MAX_MOST` allows 64 records of one kind in a step.
`run_disk_clock_probe` names `run.disk` and `look.wake_s`.
