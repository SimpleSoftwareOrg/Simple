# tools/lake/usage/collect

`usage-collect STATE_DIRECTORY` reads a list of files from standard input (`tools/lake/usage/list`) and adds one row to
`answers.tsv` for each answer that is not there yet. Transcripts repeat the same usage on several lines and in several files.

- **The ids alone make it right.** All ids of `answers.tsv` are loaded first. So every file may be read again at any time, and a
  stop at any moment loses and doubles nothing.
- The first row of an id wins, in the order of the list. The same id with other tokens adds no row and is counted in `different`.
- A torn last row is cut. A whole row that cannot be read, or an id that stands there twice, stops the run before any row is
  added.
- A refused call goes to `refusals.tsv`. It has no id: **each reading of its file writes it again, the reader of that table
  removes repeats.**
- The sources are opened for reading only. Reading stops at the size in the list; an unfinished last line waits for a later run.
- **Marks save time, never rows.** `marks` (`tools/lake/usage/marks`) says how far each file was read. A file that did not change
  is not opened, a file that grew is read from there on. They are replaced atomically after all rows are written, so a stop
  before that only means a second reading. A file that is no longer in the list loses its mark and keeps its rows.
- Damaged marks, or an `answers.tsv` shorter than the marks say, are told; the marks are removed and all files are read again.
  Delete `marks` by hand to get the same, for example after `refusals.tsv` was lost or a new version reads more of a line.
- Only one run at a time may use a state folder. The program takes no lock (`tools/lake/usage/command` was removed on 31 December 2026, last in 63113b7d2).

`usage_kinds.c` is the table of the kinds of files: word and rank in the list, bytes that a line must hold before any JSON is
read, reader, and whether a grown file goes on at its mark or is always read whole. A later kind adds a row.

| Word | What | Rank | A line must hold | When it grew |
|---|---|---:|---|---|
| `rows` | lines in the form of `answers.tsv` | 0 | | read whole |
| `claude` | transcripts of Claude Code | 1 | `"usage"` | goes on |
| `agy-stream` | event streams of Antigravity | 1 | | read whole, the model stands in the first line |
| `opencode-stream` | event streams of OpenCode | 1 | `"step_finish"` | read whole |

An account in the list goes into the rows. The model of the list is used by the two streams (`tools/lake/usage/read`). `rows`
come first, so an answer that is found there and in a stream keeps the model of the rows.

## Counters, on standard error

| Word | What |
|---|---|
| files, unreadable | sources read to their size, and sources that could not be |
| unchanged | sources that were not opened, because their mark says so |
| marks-ignored | 1 when the marks could not be used |
| lines | whole lines |
| answers, repeats, different | new rows; ids that were known; ids that were known with other tokens |
| odd | lines with usage that gave no record, or one with a doubt (`tools/lake/usage/read`) |
| malformed | lines that hold the needed bytes and are no JSON |
| too-long | lines above 8 MiB, skipped |
| refused | refused calls that name a limit |

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | the list is not valid or not in order; nothing is touched |
| 3 | `answers.tsv` or `refusals.tsv` is damaged; no row was added |
| 4 | a source could not be read; the others are done |
| 5 | a limit is full; the rows before that are written, the marks stay as they were |
| 6 | the state folder cannot be written |

## Memory, all of it static

| Buffer | Limit | MiB |
|---|---|---:|
| set of ids | 6,000,000 ids in 8,388,608 slots of 12 bytes | 96 |
| window for lines | 8 MiB, the longest line | 8 |
| text of the list | 8 MiB | 8 |
| table of sources and index of paths | 16,384 files | 1.9 |
| two blocks of rows | 1 MiB each | 2 |
| text of the marks, old and new | 9 MiB each: enough for every list | 18 |
| table of marks and index of their paths | 16,384 files | 2 |
| **Together** | | **about 136** |

## Time

Measured on a busy workstation with invented data, 24 December 2026, in seconds of wall time:

| Run | Time |
|---|---:|
| first run: 200 transcripts, 1.1 GB, 102,800 answers | 11.9 |
| second run, nothing changed | 1.1 |
| first run beside an `answers.tsv` of 2,000,000 rows | 8.4 |
| second run with 2,102,800 rows, nothing changed | 1.7 |

The files were in the memory of the machine already. A later run mostly loads the ids of `answers.tsv`. The largest memory was
107 MiB.

## Tests

`usage_collect_test` (once each, a stop at every step of the state folder), `usage_collect_marks_test` (a line cut at every byte,
replaced files, lost marks and rows), `usage_collect_streams_test` (the other kinds) and `usage_collect_edge_test` (limits,
damage, missing files), all in memory.
