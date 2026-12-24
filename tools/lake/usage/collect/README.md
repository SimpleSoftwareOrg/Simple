# tools/lake/usage/collect

`usage-collect STATE_DIRECTORY` reads a list of transcripts from standard input (`tools/lake/usage/list`) and adds one row to
`answers.tsv` for each answer that is not there yet. Transcripts repeat the same usage on several lines and in several files.

- **The ids alone make it right.** All ids of `answers.tsv` are loaded first. So every file may be read again at any time, and a
  stop at any moment loses and doubles nothing.
- The first row of an id wins, in the order of the list. The same id with other tokens adds no row and is counted in `different`.
- A torn last row is cut. A whole row that cannot be read, or an id that stands there twice, stops the run before any row is
  added.
- A refused call goes to `refusals.tsv`. It has no id: **each run writes it again, the reader of that table removes repeats.**
- The sources are opened for reading only. Reading stops at the size in the list; an unfinished last line waits for a later run.
- Only one run at a time may use a state folder. The program takes no lock, `tools/lake/usage/command` does.

`usage_kinds.c` is the table of the kinds of files: word and rank in the list, bytes that a line must hold before any JSON is
read, reader. A later kind adds a row. Today there is `claude` with `"usage"`. An account in the list goes into the rows; the
model of the list is not used by this kind.

## Counters, on standard error

| Word | What |
|---|---|
| files, unreadable | sources read to their size, and sources that could not be |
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
| 5 | a limit is full; the rows before that are written |
| 6 | the state folder cannot be written |

## Memory, all of it static

| Buffer | Limit | MiB |
|---|---|---:|
| set of ids | 6,000,000 ids in 8,388,608 slots of 12 bytes | 96 |
| window for lines | 8 MiB, the longest line | 8 |
| text of the list | 8 MiB | 8 |
| table of sources and index of paths | 16,384 files | 1.9 |
| two blocks of rows | 1 MiB each | 2 |
| kept free for the marks of a later issue | old and new text | 16 |
| **Together** | | **about 132** |

## Tests

`usage_collect_test` (once each, a stop at every step of the state folder) and `usage_collect_edge_test` (limits, damage,
missing files), both in memory.
