# tools/measure/print

`measureprint KIND FILE [AFTER]` prints the records of one kind out of a measurement file (`tools/measure/file`) as lines with tabs, the names of the columns first. Any table program can read them.

## Rows

`KIND` is the name of an entry without `measure.`: `source`, `machine`, `step`, `wire`, `tap`, `visit`, `seen`, `trouble`, `count`, `lost`, `closed`. Each line begins with seven columns, then come the fields of the entry in the order of the catalog.

| Column | From |
|---|---|
| `start`, `machine`, `program`, `version` | the newest `source` record before the row with the number that the row names: `starts`, `machine`, the label, the 32 bytes as 64 hexadecimal digits, empty when all are 0 |
| `writer`, `number` | the system in the file, 1: handed over, 2: what the file says itself; and the number in the head. The two count apart, so only both together name a record |
| `time_us` | the time in the head; empty for `INT64_MIN`, not known |

- Left out: reserved fields; `machine`, `starts`, `version` and `label_bytes` of `source`, because they stand in front already; `known` and `count` of `machine`.
- A field `screen_bytes` becomes the column `screen` with the text itself; so do `element`, `brand` and `name`.
- `machine` has after `source span_ms seen fold` the 53 columns of `hwline` by their names there; one that is not known is empty, never 0.
- Codes stay numbers. `-1` in a time of `tap` stays `-1`: it did not happen.
- Text: bytes `0x20` to `0x7E` as they are, but a backslash becomes two; every other byte becomes `\x` and two small hexadecimal digits, a tab `\x09`. So a text can make neither a column nor a line, and can be turned back.
- `AFTER` (0 when left out): rows with this number or a smaller one are left out. It counts the numbers of writer 1; `closed` exists only from writer 2, so there it counts those. A `lost` of writer 2 is always printed: its numbers are another row, and leaving it out would be a loss that nobody sees.

## Exit codes

| Exit code | Meaning |
|---|---|
| 0 | done, perhaps with no row |
| 1 | wrong call: kind, number of words, AFTER |
| 2 | the file cannot be read, is no such file, or is damaged in a whole group. Mostly nothing is printed |
| 3 | a record is no sound measurement |
| 4 | a record names a source that was not told before |
| 5 | more than 1,024 sources in one file |
| 6 | the output cannot be written |

After any code but 0 the output is a part only and is thrown away.

## Behaviour

- It only reads: the program opens the folder with a system table that refuses everything else. A file that is still being written may be read; the group that is not whole yet is left out and comes the next time. Ask again with the last `number` of writer 1 as `AFTER`.
- A row whose source was not told is an error and never a row without a version.
- A record of another kind with an unknown source does not disturb.
- One file holds at most 1,024 sources. All memory is static, about 270 KB.
- Not here: Parquet, sums, following without end, names for codes.

## Tests

- `tests/measureprint_rows_test.c`: smallest and largest records of all 11 kinds, column counts, unknown `machine` columns and mask mismatch, escaping of the label and of the texts of a record, unknown times, and newest source replacement.
- `tests/measureprint_file_test.c`: unknown and late sources, other kinds, cutting at every byte, bit flips, `AFTER` for `step`, `lost`, and `closed`, foreign records, future kinds, bad values, 1,024-source limit, wrong arguments and missing files, output failures, and reading a file from `measurefile`.
- `tests/measureprint_fuzz.c`: mostly sound records of all 11 kinds with fields and texts out of the input, a few records and files of raw bytes, checking tab counts, allowed bytes, repeatability, and prefix property on cuts.
