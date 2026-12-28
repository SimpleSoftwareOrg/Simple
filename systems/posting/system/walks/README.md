# Posting walk tests

The advice kit in `tests/` plays histories of one post, takes each step a
product sentence names, and reports refused steps, repeated advice, unknown
sentences and bad ends.

## Judge rules

A step name is taken only from a sentence position that names a tool: behind
`call`, inside back quotes, or in `action=`. A tool probe without a new answer
does not read an older reply left by the replay setup.

Every advice row is read for the post it belongs to. `post <id>`, `post=<id>`,
`post_id=<id>` and `pub_id=<id>` (resolved through its publication record) name
the post. A row of another post is not played on the story's own post: it is
counted as "of another post" and is no finding. A row of the story's own post,
or a row with no post id, keeps its findings. The same rule is used by the
normal reply walk and the followed reply walk.

Only rows whose advice is not a tool step of the kit stay unknown leads:
"leave the channel as it is: this text does not go out any more, and in a
moment this row says what to change" and "...; `show` says why and what to do"
leave the channel alone; "check whether the key for this channel is set on the
server" asks a person to check the server key; "switch publishing on with
switch_set", its `: then Simple deletes it by itself...` form and its
`, or withdraw it` form ask for the owner channel action `switch_set` outside
the posting tools. The sentences "today became a quiet day...", "proposed: no
free time..." and the `ch=... goes out:...` where row are read as leads because
they name withdraw or schedule, steps the kit knows.

The audit in `tests/posting_advice_kit_audit.c` has one table of kinds
(`{answering tool, named step, reason code, why it is known}`) and one table
of counts (`{program, case, answering tool, named step, reason code, count}`).
Each case keeps its findings in static memory and gives its program and short
case text to `advice_case_done(test, program, case)`; a case with no finding
needs no count row. There is no file, environment variable or process number.

`advice_case_done` compares at once: a kind seen in this case and not in its
rows is red and prints its shortest history; a row whose count differs from the
one seen is red with both numbers; more than `ADVICE_MAX_SEEN` (512) findings
is red with the total and the limit, never cut in silence. A kind without a
text is red, and the kinds table size is a static assertion. A case that uses
the kit and does not call `advice_case_done` fails at process exit.

The "of another post" counts live in `tests/posting_advice_kit_other.c`, one
row per case with such rows (31 rows); a case absent from the table expects
zero. `advice_case_done` fails red when the observed count differs, so a new
row of another post cannot appear in silence. The per-program totals are 30
(every), 15 (pairs), 66 (full pairs), 0 (triples), 1 (followed), 2 (stories)
and 244 (weekly), and the test `other_program_totals_are_known` holds those
numbers.

`tests/posting_advice_kit_check_test.c` checks those red paths through the
audit reporter, so the kit test itself stays green. The four program totals
(29, 19, 25, 9 cases) are unchanged. `tests/posting_advice_kit_other_test.c`
checks the row ownership forms, the publication lookup, the own-post finding,
the other-post count and the kept outside-tool leads.

`tests/posting_advice_rights_test.c` expects exactly 4 `EDITOR_DENIED` calls.

## Search bounds

- `advice_parse_way` copies the sentence into a 384-byte buffer first; scans
  of verbs, phrases, leads and unplayable phrases run over that copy, so the
  longest parsed way is 383 bytes. `advice_scan_verbs` tests each byte against
  the 15-entry verb table; its look back for negation and info phrases scans
  at most 383 bytes.
- `advice_split_ways` makes at most `ADVICE_MAX_WAYS` (10) ways; each split
  searches the rest of the sentence of at most 639 bytes with three `strstr`
  calls.
- `advice_check_reply` visits at most one line at a time from a reply capped
  at 8192 bytes; each line is clipped to 639 bytes before parsing.
- The way pool and the current way hold at most 10 ways, each with at most
  10 steps (`ADVICE_MAX_STEPS`); `advice_push_step` drops extra steps.
- The audit has 15 kinds and 42 count rows. `advice_case_done` scans at most
  42 rows; each matching row scans at most 512 stored findings and at most 15
  kinds. The unknown scan visits at most 512 findings; for each, the earlier
  scan is bounded by its position (at most 512), the row scan by 42 rows, and
  the shortest-history scan by 512 findings. All are fixed kit bounds.
- Every reply line, clipped to 639 bytes, is checked once for "is a quiet day"
  with one `strstr`. A row with the phrase is read once through four fixed
  labels, at most 639 bytes per label; a `pub_id=` does one publication lookup.
  The post is found in at most `POSTS_CAP` rows, and
  `schedule_choice_all_days_quiet` visits at most `RULES_QUIET_DATES_MAX + 7`
  days or the seven weekdays.
- `advice_row_find_label` scans the row (at most 639 bytes) once per label
  (`post `, `post_id=`, `post=`, `pub_id=`), moving past each hit and checking
  at most 32 hex bytes; `advice_row_pub_is_own` does one hash lookup in the
  publications book. Each call is bounded by one pass over the line cap.
- `advice_other_expected`, `advice_other_program_total` and `advice_other_check`
  scan at most the 31-row other-post table once per call.
- The init and step loops in `advice_check_tool_range` and
  `advice_gather_reads` iterate the fixed 11-entry tool table, and the way
  loops iterate at most 10 ways with at most 10 steps each.
- The followed-pair loops visit a fixed act list (17, 13 or 8 bytes) and at
  most 10 ways; each inner loop advances by one byte.

## The held stories

`tests/posting_walk_held.c` adds the letters `5` to `9` and `0` for a post without an event. They change the public
event of its week, or add another event with `0`; `tests/posting_walk_held_runner.c` plays each start and change with
each act of the weekly runner and the six new letters.

### Bounds of the held stories

- Each held case runs the base story and one continuation per act in the fixed `HELD_ACT_TOTAL` (45) set; there is no
  nested search or repeated scan of a growing input.
- `posting_walk_held_runner.c` loops over that fixed act set and scans no text from outside.
- `tests/posting_walk_held_plain_test.c` scans the fixed `WALK_REPLY` reply text: the outer line loop advances by each
  line and the inner line search stops at the line end, so the work is linear in the reply length. Its event name lookup
  stops after the fixed `POSTING_CONTENT_EVENTS_CAP` seats.
