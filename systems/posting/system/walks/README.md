# Posting walk tests

The advice kit in `tests/` plays histories of one post, takes each step a
product sentence names, and reports refused steps, repeated advice, unknown
sentences and bad ends.

## Judge rules

A step name is taken only from a sentence position that names a tool: behind
`call`, inside back quotes, or in `action=`. A tool probe without a new answer
does not read an older reply left by the replay setup.

The audit table in `tests/posting_advice_kit_audit.c` lists every remaining
kind as `{answering tool, named step, reason code, count per program, why it is
known}`. Findings are counted per program across its cases through a small file
under the shared temporary directory, keyed by the parent process. The last
case of a program compares each row count (more or fewer is a red check with
both numbers) and turns every kind outside the table into a red check printing
its shortest history. A custom reporter cannot bypass this check.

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
- The audit table has 27 rows. A record scan checks at most 512 records per
  case file and 512 records per program file; each table lookup scans 27 rows,
  and the unknown-kind scan compares a record against at most 512 stored
  records. The outer row scan therefore pairs 27 rows with 512 records, and
  the unknown scan pairs 512 records with 512 records and 27 rows, all fixed
  by the kit buffers.
- The init and step loops in `advice_check_tool_range` and
  `advice_gather_reads` iterate the fixed 11-entry tool table, and the way
  loops iterate at most 10 ways with at most 10 steps each.
