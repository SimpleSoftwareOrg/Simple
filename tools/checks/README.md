# tools/checks

Four tables say which checks are protected, in which stage we are, which part of the tree a path belongs to, and how many checks may go at once.
`known.py` finds what is wrong in them and prints them for the book of checks. Only Python's standard library is used.

```
python3 -I -B tools/checks/known.py check [--before OLDER-corners.tsv]
python3 -I -B tools/checks/known.py rows FILE
python3 -I -B tools/checks/known.py list [--versions FILE]
```

Exit 0: good. Exit 1: `check` found something, one line each. Exit 2: usage, or something cannot be read; then one line on standard error and
nothing else. `--root DIR` in front takes another tree. The job `checks` of the CI runs
`check --before` with `corners.tsv` of the base, so a new folder two levels deep brings its line in the same change.
Tests, by hand: `python3 -B tools/checks/tests/test_known.py -v`.

## `known.tsv` (tabs between the columns)

| Column | Content |
|---|---|
| name | a test target, `lib/ds/alpha:order_test`; a pattern of targets, `*` is any text; a check of the gate, `check:structure`; a house rule, `check:evlock-lint` |
| kind | `test`, `random` (random input), `stored` (stored inputs), `lock`, `border`, `end_to_end`; for `check:` names `gate`, `house` |
| group | `none`, or protected: `security` (who may do what, with the borders between modules), `memory` (memory faults), `lost_data` (what was stored stays), `secrets` (keys and private text), `sandbox` (the closed box of an agent), `old_logs` (stored events stay readable), `way_back` (back to an older version), `incident` (inputs that once found a fault) |
| state | `trial` (reports only), `always`, `removed` |
| proof | for `removed` the SHA-256 of the table that shows another check catches the same, else `-` |
| guards | one sentence |

- **Protected (R2)** means: never run seldom on an edit. One protected line that covers a check is enough, the order does not matter.
  A check without a line is `unknown` and counts as protected. Kind and state come from the exact name, else from the longest pattern.
- **For good (R7)** a check goes only by a line `removed`, which stays. Its table lies as `proofs/DIGITS.tsv` beside it, in the same change (none
  yet, so no folder); the daily program (#1489) will put it into the store. Ask the owner before it lands. No program asks yet (#1818, #1292), so
  a reader looks at each new `removed`, and at each new `trial` for a protected check: that check then stops nothing any more.
- **To add:** a new check of the gate or house rule gets its own line, and the two never share a name. A new test needs none, but if it keeps
  one of the eight promises, give it or its package a line, and `PACKAGE:*_fuzz` and lock tests in it lines of their own.

## `stage.tsv` and `corners.tsv`

The stages are `record`, `repair`, `add`, `switch` with the day each began; the last line is the present one. `repair` begins at least 30 days
after `record` (R3). A corner is a number, a path of two parts, and `here` or `gone`; at most 200. Number 1 is `.`, the whole tree, for all that
lies in no other corner. There is no gap, a new folder gets the next number at the end, and one that went away keeps its line with `gone`.

## `gone.tsv`

The book of checks refuses a list in which more than 20 checks and more than one in ten are gone: then more likely the program that made the
list is broken. Before a clean-up that takes out more on purpose, **the owner** says yes to one line here: how many checks may go at once
(1 to 999,999,999), a tab, and the day on which the line is written. It lands before the clean-up or with it, and counts for 14 days from that
day; the book looks at that. **Take the line out as soon as the clean-up is in the book.** `check` prints a note when it is older, and stays
green, else the main line would turn red by itself. The normal state is a file without a line. No program asks the owner yet (#1292), so a reader looks at each
change of this file.

## What `check` finds

A wrong form or word, a corner path without two parts, a name twice, a line that names nothing that exists, `removed` without its proof, a proof
file with another SHA-256, a stage too early, a folder two levels deep without a number, a corner whose folder is not as said, a name of more than
160 bytes, a check with the number 0, a second line in `gone.tsv`, a number there that is not a whole one above 0, a day that does not exist,
and with `--before` a number that changed its path or lost its line. A number is never used again.
**Not seen:** without `--before` a changed path or a deleted last line of `corners.tsv`; a day in `gone.tsv` that lies ahead; tests in Python or shell
(no targets, so unknown); whether a sentence is true; a check that belongs into a protected group but has no such line. That list is made by hand.

## What `rows` and `list` print

`rows` reads `check` lines (`check`, tab, name, ...; `tools/checkrows` removed on 31 December 2026, last in 63113b7d2) and prints number, name and `unknown` for each check without a line. `list` needs
the whole git history. Run `check` first: `list` does not look at the 160 bytes, the number 0, the proof files or the 200 corners.

1. `stage`, word, day, commit: the present stage.
2. `corner`, number, path, `here` or `gone`.
3. `gone`, number, day, commit: how many checks may go at once; only when there is a line.
4. `check`, number, name, group, kind, state, proof, commit, version: by the number as a u64, smallest byte first.

The number is that of `lib/fmt/nameno`: the first 16 hex digits of the SHA-256 of `simple:NAME`, `1b64c2597f61a408` for `lib/ds/checkrule:rule_test`,
`44c54cce5a29d03b` for `check:structure`. The commit is the merge that brought the line to the main line; `-` is no line or not committed.
`--versions` takes lines (name, tab, 64 digits) made on the same commit (`tools/checkrows` removed on 31 December 2026, last in 63113b7d2); a missing
one ends with exit 2, except for `removed`. Without it each version is `-`; never give such lines of checks to the book.
