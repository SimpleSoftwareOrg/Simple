# tools/lake/toolwords

Turns `called` and `answered` events from a copy of a worktree event log into the lake table `toolcalls`, and prints a seven-day report on which shell commands our own words answer and which go to the box. The text of commands is never stored.

## Commands

```
toolwords-rows 3 1009 1010 COPY > ROWS
python3 -I -B tools/lake/toolwords/toolwords.py CONFIG import ROWS
python3 -I -B tools/lake/toolwords/toolwords.py CONFIG report 2026-01-20
```

The three numbers are those of the program that wrote the log; the ones here are invented. `COPY` is a copy of the event file, never the live file.

## Table `toolcalls`

Columns: `machine`, `run`, `ticket`, `time`, `call`, `workspace`, `began`, `kind`, `part`, `place`, `state`, `code`, `duration_ms`, `answer_size`, `short`. Empty means not known.

## Groups

Shares are in a hundred. The old numbers are measured shares of the old shell: 31 read, 27 git, 14 own scripts, 12 build and test, 9 waiting, 5 change, 2 other. Here build and test and waiting are one group `results` (21).

```
toolwords: 7 days to 2026-01-20: 200 calls
in a hundred   now  before
read            47      31
git             20      27
results         15      21
own scripts     10      14
change           7       5
other            1       2
answered by our words: 84 in a hundred; place not known: 1 calls
most often to the box:
    20  count.py
     9  awk
     1  cat
     1  replace
again within a minute after an error:
     2  replace  (exit code 1 2)
not judged, a time is not known: 1 errors
```

An error is not judged when its own end is not known, or when no second try is proven but a later call of the same kind in the same workspace has no known beginning and was not written before that end.

## Known faults

- The kind is a guess (`../command/kind`); a file written with `>` does not count as a change.
- `ws` behind a blank in quoted text, in front of a real `ws`, gives the word of the quoted text.
- `grep`, `diff` and `test` say 1 for nothing found, and that counts as an error.
- The import checks the form of a row, not where its words come from: a row written by hand with the kind `cat word` is taken. `toolwords-rows` writes no such row.
- A second try after the last midnight of the report is not seen.
- Shares are rounded, so the sum can be 99 or 101.
- An import writes each day it has anew, so give it the whole log: the first day of a log that begins at noon replaces a fuller one.

## Exit codes

`toolwords-rows`: 0 done, 1 usage, 2 missing file, 3 cannot be read, 4 damaged or wrong numbers, 5 output failed, 6 more than 4,096 open calls.
`toolwords.py`: 0 done, 1 usage, 2 configuration, 3 lake, 4 bad rows, 5 disk full, 6 program error, 7 busy (same as `../tables`).

## Tests

- `toolwords_run_test`: invented log rows, answers in another order than their calls, privacy, foreign records, torn end, open-call limit, read-only file.
- `toolwords_kind_test`: command kinds and our eight `ws` words.
- `toolwords_kind_fuzz`: allowed characters, length, and `ws` word checks on arbitrary bytes.
- `test_toolwords.py`: import, report, retries, week edges, no argument of the invented commands in the Parquet file, and refusal of rows that do not have the form of `toolwords-rows`.
