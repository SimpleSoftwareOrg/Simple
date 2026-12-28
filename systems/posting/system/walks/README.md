# Posting walk tests

The advice kit in `tests/` plays histories of one post, takes each step a
product sentence names, and reports refused steps, repeated advice, unknown
sentences and bad ends.

## Judge rules

A step name is taken only from a sentence position that names a tool: behind
`call`, inside back quotes, or in `action=`. A tool probe without a new answer
does not read an older reply left by the replay setup.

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

`tests/posting_advice_kit_check_test.c` checks those red paths through the
audit reporter, so the kit test itself stays green. The four program totals
(29, 19, 25, 9 cases) are unchanged.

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
- The audit has 27 kinds and 122 count rows. `advice_case_done` scans at most
  122 rows; each matching row scans at most 512 stored findings and at most 27
  kinds. The unknown scan visits at most 512 findings; for each, the earlier
  scan is bounded by its position (at most 512), the row scan by 122 rows, and
  the shortest-history scan by 512 findings. All are fixed kit bounds.
- The init and step loops in `advice_check_tool_range` and
  `advice_gather_reads` iterate the fixed 11-entry tool table, and the way
  loops iterate at most 10 ways with at most 10 steps each.
