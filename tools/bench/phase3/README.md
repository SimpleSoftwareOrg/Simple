# tools/bench/phase3: the phase 3 measurement (T609a)

Measures phase 3 of the port against the old code and writes `plan/wave5/phase3-measure.md`: the tables of
`plan/wave5/port.md` 4.9 (M1 to M4 and the prediction of M3b), filled, and nothing else. Contract: the T609a row of
port.md 11.1, section 4.9, rulings AW4, AY1, AZ1 and BA1.

Phase 6 (T695a) deleted the old half (`phase3_old`, its tests and `tests/data/small.dlog`) and the Python driver
that timed the two sides (`bench.py`, `eventfile.py`, `lines.py`, `report.py` and their tests): they ran
`tools/parity/old`. `cases.py` (the workloads, `tests/test_cases.py`) stays: `tools/bench/perf` uses it. The measurement stays in `plan/wave5/phase3-measure.md`; the driver is in the history before the
tag `wave5-old-final`. What stays is the new half, whose tests pin the club's plan and replay.

## Programs

| Program | Command | Prints |
|---|---|---|
| `phase3_new` | `plan` | `system <n> <name> step_bytes <b> inbox_inputs <i> bound <b>` per system (the largest static step bound of `evplan` over `rt.started`, the inputs, a routed refusal and the routed kinds, as `club_wiring_test`); `marks floor <F> step <S> drain <D> push <P>` (host 7.3's formulas over the declared budgets, as `club_host_test`); `tick <system> <subsystem>` per `clock.tick` input; `kind <system> <kind> <entry>` per kind of the plan |
| `phase3_new` | `replay <event file> verify\|fold\|refold <rounds>` | loads the file into `simfs` once and runs `evreplay_run` verifying (`verify`), `evreplay_run` with `fold_only` (`fold`) or `evhost_open` and `evhost_close` with the club's template (`refold`, the file cut back to its length after each round) `rounds` times; `replay <pass> rounds <k> bytes <b> records <n> result <code>` |

Exit 0, 1 when a round failed (the line is printed on standard error), 2 for usage or a file that cannot be read.
Files up to 16 MiB; at most 100,000 rounds. A program reads the clock nowhere: `bench.py` times it with and without
its rounds.

## Tests

- C: `phase3_plan_test` (the pinned bounds and marks, twenty tick bindings, a name for every kind),
  `phase3_replay_test` (on `tests/data/small.raw`, written by the new runner from `tests/data/small.case`, and
  `small-prev.raw`, below), `phase3_new_program_test`. `small.raw` replays only on the
  application that wrote it (ruling BF2): after any change of `apps/club/app` or a system's subsystems it is written
  again with `e2e_app sim tools/bench/phase3/tests/data/small.case - <transcript> tools/bench/phase3/tests/data/small.raw`
  (`//tools/e2e/app:e2e_app`, release), which gives the same bytes on every run; then its size and record count
  are pinned again in the replay tests. With Money and Outside (T650c) it went from 131,392 bytes and 450 records to
  406,800 bytes and 1,611 records (1,610 folded); the embed bound `max_bytes` and the damage test's copy room went from
  262,144 to 524,288. With Money's inbox of five inputs (ruling CI1) it was written again: 407,848 bytes, 1,628 records
  (1,627 folded). With the iCash request session of 80 bytes (T677a) it was written again: the same size and records, 117 bytes changed. With the wakes of `shifts` (P741) it was written again: 409,232 bytes, 1,652 records (1,651 folded). With the wakes of `staff.labourwatch` (P742) it was written again: 410,576 bytes, 1,676 records (1,675 folded). With the wakes of `bank.payreq` (P743) it was written again: 411,920 bytes, 1,700 records (1,699 folded). With the wakes of `viva_sync` (P751) it was written again: 413,320 bytes, 1,725 records (1,724 folded). With the wakes of `books.monthcheck` and `books.monthchange` (P744) it was written again: 416,008 bytes, 1,773 records (1,772 folded). With the wakes of `invoices.watch` (P745) it was written again: 417,352 bytes, 1,797 records (1,796 folded). With the wakes of `d1_sync` (P746) it was written again: 417,576 bytes, 1,801 records (1,800 folded). `d1_parse` (P747) left it byte-identical. With the wakes of `icash_sync` (P748) it was written again: 419,032 bytes, 1,827 records (1,826 folded). With the wakes of `outcall` (P734) it was written again: 419,648 bytes, 1,838 records (1,837 folded). With the wakes of `signin` (P736) it was written again: 420,936 bytes, 1,861 records (1,860 folded). With the wakes of `declare` (P735) it was written again: 423,064 bytes, 1,899 records (1,898 folded). With the wakes of `signin.fetch` (P737) it was written again: 424,296 bytes, 1,921 records (1,920 folded). With the wakes of `mcpserve` (P738) it was written again: 424,464 bytes, 1,924 records (1,923 folded). The wakes of `people.seed` (P739) left it byte-identical (its directory fits one batch, so the seed is done at the start). The asked clock of P751 (from CU3, 5e84f838) moved the runner's ticks and left the transcript the same, so the file was not written again until Viva's merchant id became an identity (CW5) and changed one template byte of each classic `outcall.request`: written again at the CW8 tip, 395,424 bytes, 1,451 records (1,450 folded), and the 260,000-byte prefix holds 516. `a_verifying_replay_of_a_club_file_is_same` (ruling CI3) verifies the whole file once (its bytes the
  file's length and its record count pinned and equal to a fold-only replay's, so the first round cannot stop covering
  the file) and then, as the same-twice check, the file's first 260,000 bytes in the same room: a cut inside a group, so
  the replay stops at the last whole commit, 516 records; both `SAME`, the same in release and san. The fold-only
  replay runs last: run first, it doubled the verifying replay after it (2.1 to 4.0 s in release).
  With the Trade system (F512) it was written again: 423,560 bytes, 1,691 records (1,690 folded), and the 260,000-byte
  prefix holds 578. Against the CW8 file, Venue's and Money's own events are byte-identical. Every system receives 3
  more `endpoints.verdict` copies, because Front's declared rows now include Trade's, and Front's `declare.row` grows
  from 118 to 120. Outside's outcall records differ only in seq references, moved by those inserted records. The
  file it replaces is kept as `tests/data/small-prev.raw` (395,424 bytes, 1,451 records), the file of the previous
  build. `the_file_of_the_previous_build_folds_same_and_refolds` (lead ruling, F512) reads it with the new build
  exactly as production does on a deploy: fold-only `EVREPLAY_SAME` with every record, and a refold through
  `evhost_open` that is `EVHOST_OK`. Each later rewrite moves the replaced `small.raw` to `small-prev.raw`, so this
  cross-version check stays.
  With the sales views (F514) it was written again: 433,488 bytes, 1,747 records (1,746 folded), prefix 578 -> 582.
  By count per system and kind, the differences are of the same kind: Front declares 4 more rows (102 received, 124 emitted `declare.row`), every
  system receives 8 more `endpoints.verdict` copies, Front takes one more `clock.tick` and 3 more `clock.wake`, and
  Outside's outcall records differ only in seq references. The F512/F513 file (423,560 bytes, 1,691 records) is
  `small-prev.raw` now.
  With the House system (F532) main's F514 file no longer verified, `EVREPLAY_DIFFERENT` at Front's step 243 (the tick of
  second 41), offset 319,656, byte 4 (the record's size): there the file holds the first action row (`calendar
  upcoming`, 208 bytes) and today's step emits the `knowhow` family row. Front declares its rows families
  first, and House appends the family `knowhow` (index 16, after `sales`) and the action `knowhow status` (104, after the
  sales views at 99 to 103). No index on main moves: each of main's 124 Front `declare.row` records is byte-identical
  in the new file. It was written again: 463,440 bytes, 2,004 records (2,003 folded), and the 260,000-byte prefix holds
  647. Main's own rewrite equals main's file byte for byte. Against it, the only differences are these:
  - House's own records (`rt.started`, its `declare.row`, two `clock.tick` and two `clock.wake`) and the copies routed
    to it (2 `people.added`, 1 `people.named`, 1 `notify.opened` and all 229 `endpoints.verdict`);
  - Front's 2 added rows (`declare.row` from 124 to 126) and House's row it receives. 13 of Front's rows fall in
    another declare tick, the same bytes, with no extra tick;
  - `endpoints.verdict` from 226 to 229, so every system receives 3 more copies;
  - seq references only (Outside's 11 records, the verdicts, and 5 signin and outcall records that only changed place).
  Venue's, Money's and Trade's events are byte-identical, the sales views included. The F514 file (433,488 bytes, 1,747
  records) is `small-prev.raw` now, and the F512/F513 file is dropped.
  With Trade's `recipes` subsystem (F521, after House) it was written again: 479,768 bytes, 2,094 records (2,093 folded),
  and the 260,000-byte prefix holds 653; `small-prev.raw` is now F532's file (463,440 bytes, 2,004 records), which the
  F521 build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With `recipes.sold` (F522) it was written again: 485,808 bytes, 2,124 records (2,123 folded), and the 260,000-byte
  prefix holds 581; `small-prev.raw` is now F521's file (479,768 bytes, 2,094 records), which this build folds
  `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With invoice lines (F523) and Trade's `supply` subsystem (F524) it was written again: 513,448 bytes, 2,259 records
  (2,258 folded), and the 260,000-byte prefix held 590; `small-prev.raw` was F522's file then.
  With the backfill tool (F515, after F524) it was written again: 516,600 bytes, 2,274 records (2,273 folded), and the
  prefix holds 591. Front declares one more row (one more `declare.row` emitted, one more received), Trade one more, and
  every system receives 2 more `endpoints.verdict` copies; no other count moves and no kind is new. `small-prev.raw` is
  now F524's file (513,448 bytes, 2,259 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With F525's report instances (`recipes.drained`, `supply.staff`, `supply.nights`, `supply.report`), three more supply
  tools and Venue's staff and calendar routes into Trade taking their history, it was written again: 526,736 bytes, 2,323 records
  (2,322 folded), and the prefix holds 594; the embed bound `max_bytes` and the damage test's copy room went from 524,288 to
  1,048,576. `small-prev.raw` was F515's file then. Trade's bound is 789,072.
  With the know-how article tools (F533, after F525) it was written again: 546,800 bytes, 2,432 records (2,431 folded),
  and the prefix holds 601. Against F525's own rewrite (equal to its file) the changes are only: House's `declare.row`
  (the status row rewritten, 7 tools added) and Front's received copies; Front's own `declare.row` (the `knowhow` family
  summary rewritten, 7 actions added) and its declare ticks (one more `clock.tick`, one at another second, 3 more
  `clock.wake`); 14 more `endpoints.verdict`, so every system receives 14 more copies; and seq-only shifts (Outside's 11
  records and the verdict copies). Venue's, Money's and Trade's own records are byte-identical. `small-prev.raw` is now
  F525's file (526,736 bytes, 2,323 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the attendance tools (F516, after F533) it was written again: 555,600 bytes, 2,477 records (2,476 folded), and the
  prefix holds 604. Front declares three more rows, Trade three more, and every system receives 6 more
  `endpoints.verdict` copies; no other count moves and no kind is new (`mix.entries_set` is only emitted on a call).
  `small-prev.raw` is now F533's file (546,800 bytes, 2,432 records), which this build folds `EVREPLAY_SAME` and refolds
  `EVHOST_OK`.
  With the know-how marks (F534, after F516: links, check, archive, required reading of everyone, named people, roles or
  positions, read marks) it was written again: 570,656 bytes, 2,556 records (2,555 folded), and the prefix holds 609.
  Against main's own rewrite (equal to its file) the changes are only: House's `declare.row` (the `get` and `list` rows
  rewritten, 5 tools added), one House `clock.tick` payload, and Front's received copies (+7 -2); Front's own
  `declare.row` (the `list` action's summary rewritten, actions 134 to 138 added) and its declare ticks (+2 -1
  `clock.tick`, 3 more `clock.wake`); 10 more `endpoints.verdict` (+13 -3), so every system receives 10 more copies; and
  seq-only shifts (12 Trade records, one House `clock.wake`, the verdicts and their copies). Venue's, Money's and
  Outside's own records are byte-identical. `small-prev.raw` is now F516's file (555,600 bytes, 2,477 records), which this
  build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the case files (F536, after F534) it was written again: 589,344 bytes, 2,661 records (2,660 folded), and the
  260,000-byte prefix holds 543. The changes are only: House's own records (6 `declare.row` of `cases`, 2 more `clock.tick`,
  2 more `clock.wake`) and Front's 6 received copies; Front's own `declare.row` (the `cases` family and actions 139 to 144)
  and its declare ticks (+2 -1 `clock.tick`, 3 more `clock.wake`); 13 more `endpoints.verdict`, so every system receives 13
  more copies; and seq-only shifts (Outside's 11 records, the verdicts and their copies). No other payload changed.
  `small-prev.raw` was F534's file (570,656 bytes, 2,556 records) then.
  With the price schemes (F522's `mix.scheme`, after F536) it was written again: 596,328 bytes, 2,691 records (2,690 folded),
  and the prefix holds 545. Front declares two more rows, Trade two more, and every system receives 4 more
  `endpoints.verdict` copies; no other count moves and no kind is new (`mix.scheme_set` is only emitted on a call).
  `small-prev.raw` was F536's file (589,344 bytes, 2,661 records) then.
  With the texts for supplier articles as recipe parts (F526) it was written again: 597,144 bytes and the same 2,691 records
  (2,690 folded), and the prefix still holds 545. Only three of Trade's `declare.row` (`set_recipe`, `list_missing_recipes`,
  `set_article`) and Front's copies of them changed. `small-prev.raw` was F522's file (596,328 bytes, 2,691 records) then.
  With the case people, entries, actions, outcomes and bans (F537) it was written again: 631,968
  bytes, 2,865 records (2,864 folded), and the 260,000-byte prefix holds 556. The changes are only: House's own records (the `open_case`
  row rewritten, 11 `declare.row` added, its ticks and wakes: `cases.due` now asks for the next midnight or noon) and Front's received
  copies of the rows; Front's own `declare.row` (actions 147 to 157) and its declare ticks; 22 more `endpoints.verdict`, so
  every system receives 22 more copies; and seq-only shifts. `small-prev.raw` was the file before it (597,144 bytes,
  2,691 records) then.
  With the case audit and erase (F538, after F537) it was written again: 640,176 bytes, 2,895 records (2,894 folded), and the
  prefix holds 556. The changes are only: two more `declare.row` of House and of Front (actions 158 and 159) with their ticks,
  4 more `endpoints.verdict`, so every system receives 4 more copies, and seq-only shifts. `small-prev.raw` was F537's file
  (631,968 bytes, 2,865 records) then.
  With the files of the case files (F540, after F538) it was written again: 640,192 bytes and the same 2,895 records. The list of
  catalogs at its head is 16 bytes longer (the `cases` catalog holds more kinds); no record was added, removed or given another
  payload. `small-prev.raw` was F538's file (640,176 bytes, 2,895 records) then.
  With staff creating know-how articles (after F540) it was written again: 640,272 bytes and the same 2,895 records. Only two
  of Front's `declare.row` grew (the `knowhow` family summary and the `create` action's summary); no record was added or
  removed. `small-prev.raw` is now F540's file (640,192 bytes, 2,895 records), which this build folds `EVREPLAY_SAME` and
  refolds `EVHOST_OK`.
  With calendar content (`venue.calendar_content` and `get_event_content`) it was written again: 643,240 bytes, 2,914
  records (2,913 folded), and the prefix holds 557. Only the `calendar` catalog header (25 to 32 kinds), one Venue
  `declare.row` and Front's copy, one Front `declare.row`, Front's ticks and wakes (+1 tick, +3 wakes), 2 more
  `endpoints.verdict` copies per system, and seq-only shifts changed. `small-prev.raw` is now the file before it
  (640,272 bytes, 2,895 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With `assist.manual_ask` and `desk_blob` (5 posting actions, `assist` catalog 26 entries, `CLUB_BINDINGS` 82)
  it was written again: 787,072 bytes, 3,894 records (3,893 folded), prefix 516. `small-prev.raw` is now the file
  before it (773,464 bytes, 3,805 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the channel address entry (`channels.address`, `channels` catalog 27 entries) it was written again: 787,072 bytes
  and the same 3,894 records (3,893 folded), and the prefix holds 516. `small-prev.raw` is now the file before it
  (787,072 bytes, 3,894 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With posting's open-alert list and the `alerts` and `waiting_all` actions (`posting_alerts`, `CLUB_BINDINGS` 80)
  it was written again: 792,240 bytes, 3,928 records (3,927 folded), prefix 516. `small-prev.raw` is now the file
  before it (787,072 bytes, 3,894 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the channel `status` action (posting channels tools 4, front actions 199) it was written again: 794,880 bytes,
  3,945 records (3,944 folded), prefix 517. `small-prev.raw` is now the file before it (792,240 bytes, 3,928 records),
  which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the desk-stop alert and `clear` action (posting editorial tools 22, front actions 200) it was written again:
  797,936 bytes, 3,966 records (3,965 folded), prefix 517. `small-prev.raw` is now the file before it (794,880 bytes,
  3,945 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the weekly batch rules (`editorial.rule_week_batch_set` and `editorial.week_batch_released`, editorial catalog
  61 to 63 entries) it was written again: 798,032 bytes, 3,966 records (3,965 folded), prefix 517. `small-prev.raw`
  is now the file before it (797,936 bytes, 3,966 records), which this build folds `EVREPLAY_SAME` and refolds
  `EVHOST_OK`.
  With the Instagram carousel and publishing limit (`channels` catalog 27 to 30 entries) it was written again:
  798,032 bytes, 3,966 records (3,965 folded), prefix 517. `small-prev.raw` is now the file before it (798,032 bytes,
  3,966 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With live-post follow (`pub_follow`, `posting.editorial` catalog 63 to 66 entries) it was written again:
  798,032 bytes and the same 3,966 records (3,965 folded), and the prefix holds 517. `small-prev.raw` is now the
  file before it (798,032 bytes, 3,966 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the Viber header pair (`outcall.request_headers`, `outcall.answered_headers`, channels catalog 30 to 32
  entries) it was written again: 798,040 bytes and the same 3,966 records (3,965 folded), prefix 517.
  `small-prev.raw` is now the file before it (798,032 bytes, 3,966 records), which this build folds `EVREPLAY_SAME`
  and refolds `EVHOST_OK`.
  With Instagram stories (`editorial.route_story_set`, `channels.story_refused`, editorial catalog 66 to 67
  entries, channels catalog 32 to 33 entries) it was written again: 798,120 bytes and the same 3,966 records
  (3,965 folded), prefix 517. `small-prev.raw` is now the file before it (798,040 bytes, 3,966 records), which this
  build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the `hooks.received` library entry at index 49 of `inbox.sources` it was written again: 930,824 bytes and
  the same 4,900 records (4,899 folded), and the prefix holds 542; only catalog header bytes changed. `small-prev.raw`
  is the byte copy of `small.raw` at HEAD (930,824 bytes, 4,900 records), which this build folds `EVREPLAY_SAME` and
  refolds `EVHOST_OK`.
  With the new mail waiting-for-posting entry (`inbox.mail` 61 to 62 entries) it was written again: 930,992 bytes and
  4,902 records (4,901 folded), and the prefix holds 543. `small-prev.raw` is the byte copy of `small.raw` at HEAD
  (930,824 bytes, 4,900 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the inline text of `posting_edit` it was written again: 931,072 bytes and the same 4,902 records (4,901 folded),
  and the prefix holds 543. Only Posting's `declare.row` of `posting_edit` (title, description, schema: 707 to 746 bytes),
  Front's copy of it, the row's hash in its `endpoints.verdict` and that verdict's copies, and the places in the file that follow
  from the 40 bytes more changed. `small-prev.raw` is now the file before it (930,992 bytes, 4,902 records), which this
  build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the tool `posting_compose` and its action `compose` it was written again: 934,672 bytes and 4,921 records (4,920
  folded), and the prefix holds 543. New are Posting's `declare.row` of the tool, Front's copy of it, Front's row of the
  action (index 225), and their two verdicts with a copy for each system. The summary of the action `edit` changed, so its
  row and verdict did too. The other verdicts differ only in their row counter, and four records of Outside in a seq
  reference, moved by one. `small-prev.raw` is now the file before it (931,072 bytes, 4,902 records), which this build
  folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the argument `route_id` in the served schema of `posting_rule_set` it was written again: 934,944 bytes; the 4,921
  records (4,920 folded) and the prefix of 543 stay. Ten payloads changed: the tool's `declare.row`, Front's copy of it,
  and the verdict with a copy for each system. `small-prev.raw` is now the file before it (934,672 bytes, 4,921 records),
  which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the tool `posting_keys`, its action `keys` and two entries of `posting.channels` (33 to 35) it was written again:
  937,960 bytes and 4,940 records (4,939 folded), and the prefix holds 544. New are Posting's `declare.row` of the tool,
  Front's copy of it, Front's row of the action (index 226), and their two verdicts with a copy for each system. The other
  verdicts differ only in their row counter, and eleven records of Outside in a seq reference, both moved by one; the OPEN
  record holds the longer catalog. `small-prev.raw` is now the file before it (934,944 bytes, 4,921 records), which this
  build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
  With the argument `at` of `posting_schedule` it was written again: 938,456 bytes and the same 4,940 records (4,939
  folded), and the prefix holds 544. Only Posting's `declare.row` of `posting_schedule` (description and schema: 411 to 654
  bytes) and Front's copy of it, Front's row of the action (summary: 154 to 175 bytes), their hashes in their two
  `endpoints.verdict` and those verdicts' copies changed, and the places in the file that follow from the bytes more.
  `small-prev.raw` is now the file before it (937,960 bytes, 4,940 records), which this build folds `EVREPLAY_SAME` and
  refolds `EVHOST_OK`.
- The `posting_compose` row changed: its description names the picture, and its schema takes `post_id` and `image_url`.
  938,456 to 938,616 bytes; records 4,940 and prefix 544 unchanged. 10 payloads changed: the row, its copy and 8 verdicts.
  `small-prev.raw` is now the file before it (938,456 bytes, 4,940 records), which this build folds `EVREPLAY_SAME` and
  refolds `EVHOST_OK`.
- With the kinds `route_form` and `image_form` of `posting_rule_set` it was written again: 939,840 bytes and the same 4,940
  records (4,939 folded), and the prefix holds 544. Only Posting's `declare.row` of `posting_rule_set` (description and
  schema: 1,691 to 2,281 bytes) and Front's copy of it, Front's row of the action (summary: 159 to 196 bytes), their
  hashes in their two `endpoints.verdict` and those verdicts' copies changed, and the places in the file that follow from
  the bytes more. `small-prev.raw` is now the file before it (938,616 bytes, 4,940 records), which this build folds
  `EVREPLAY_SAME` and refolds `EVHOST_OK`.
- With the tool `posting_resolve` and its action `resolve` it was written again: 943,368 bytes and 4,959 records (4,958
  folded), and the prefix holds 544. New are Posting's `declare.row` of the tool, Front's copy of it, Front's row of the
  action (index 227), and their two verdicts with a copy for each system. The other verdicts differ only in their row
  counter, and four records of Outside in a seq reference, both moved by one. `small-prev.raw` is now the file before it
  (939,840 bytes, 4,940 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`.
- With `account_id` and `location_id` of `inbox_source_set` and the kind `notices` of `posting_rule_set` it was written again: 944,360
  bytes and the same 4,959 records (4,958 folded), and the prefix holds 544. 21 payloads changed: for each of the two tools its
  `declare.row` (description and schema), Front's copy of it, their verdict and its copy for each system (20), and the OPEN record,
  for three new entries of `posting.editorial` and the reason 6 of `editorial.post_stale`. `small-prev.raw` is now the file before
  it (943,368 bytes, 4,959 records), which this build folds `EVREPLAY_SAME` and refolds `EVHOST_OK`. Inbox's bound went from
  2,193,960 to 2,521,720: `reviews_send` may ask for a token, so each of five calls started in a step may carry one more
  `outcall.request`. Posting's went from 2,769,896 to 2,863,024 with the two instances for staff notices.
- With the new words of `posting_rule_set` for staff notices it was written again: 944,648 bytes and the same 4,959 records (4,958 folded),
  and the prefix holds 544. 11 payloads changed: the tool's `declare.row`, Front's copy of it, their verdict and its copy for each system
  (8), and the OPEN record. `small-prev.raw` is now the file before it (944,360 bytes, 4,959 records). Posting's bound went from 2,863,024
  to 3,286,352, 78 % of its budget, with the instance `notice_send`. As with Inbox above, one more handler of
  `outcall.go` counts as one more `outcall.request` for each of the five calls that may start in a step (5 x 65,552 bytes).
- With the new words of `posting_manual_pack` it was written again: 944,656 bytes and the same 4,959 records (4,958 folded), and the prefix
  holds 544. 10 payloads changed: the tool's `declare.row`, its verdict and the copy of that for each of the seven other systems, and the
  OPEN record. The file before it had 944,648 bytes and 4,959 records. No bound changed.
- With the test bot in the words of `posting_rule_set` it was written again: 944,912 bytes and the same 4,959 records (4,958 folded), and the
  prefix holds 544. 10 payloads changed, the same ones as above, for that tool. The file before it had 944,656 bytes and
  4,959 records. No bound changed.
- With the new words of `posting_approve_period` it was written again: 945,056 bytes and the same 4,959 records (4,958 folded), and the
  prefix holds 544. 10 payloads changed, the same ones as above, for that tool; no sequence number and no time moved, only the places in
  the file (72 bytes for each of the two rows). `small-prev.raw` is now the file before it (944,912 bytes, 4,959 records). No bound changed.
- A step that approves posts may now release sixteen ready weeks instead of one (`editorial.week_batch_released`, `week_batch`):
  system 7 posting's bound moved from 3295480 to 3482920 (15 more rows of 12496). The recording did not change.

## Layout

`phase3_new.h`, `phase3_new_program.h`: the interfaces. `src/phase3_plan.c`, `src/phase3_marks.c`: the plan.
`src/phase3_replay.c`: replay and refold. `src/phase3_files.*`: reading a file and a count. `src/*_program.c`,
`src/*_main.c`: the programs. `cases.py`: the workloads of `tools/bench/perf`.
