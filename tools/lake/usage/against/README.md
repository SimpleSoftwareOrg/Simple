# tools/lake/usage/against

`usage-against STATE_DIRECTORY FIRST_DAY` puts our tokens of one week beside the totals that the agent programs give themselves.
The week is the seven days in UTC from `FIRST_DAY` (for example `2026-01-05`) on.
It reads `answers.tsv` and `theirs.tsv` in the state folder and writes `against.tsv` there. It has no clock.

## `theirs.tsv`, 8 columns

Tabs between the columns, a line end after each line, any order. At most 1,048,577 bytes.

| Column | What |
|---|---|
| program | `claude`, `agy` or `opencode` |
| first_day | the first day of the week the line belongs to; lines of another week are checked and passed over |
| scope | `week`, `day` or `session` |
| key | empty for `week`; a day inside the seven for `day`; 1 to 64 printable ASCII signs for `session` |
| fresh, cache_read, cache_write, output | tokens, 0 to 10,000,000,000,000, no leading zero; empty means not known |

Four kinds are compared: `cache_write` is `write_5m` plus `write_1h`, and `output` is `out_text` plus `out_think`.
A kind is known in an answer when at least one of its two parts is known. A missing `theirs.tsv` counts as an empty one.
The same program, scope and key twice for the week is refused.

## `against.tsv`, 9 columns, no head line

| Column | What |
|---|---|
| program, scope, key, kind | the key of a week is its first day |
| ours, theirs | tokens; empty when not known |
| difference_ppm | `(ours - theirs)` as millionths of `theirs`, `-` when ours is smaller, rounded away from 0; empty when unknown or `theirs` is 0 and `ours` is not |
| word | `fits` (at most 50000), `differs` (more, or `theirs` is 0 and `ours` is not), `no-total` (`theirs` unknown), `not-counted` (`theirs` known, `ours` unknown), `look` (below `differs`) |
| without | how many of our answers in the group do not have this kind |

Order: `claude`, `agy`, `opencode`, then the four kinds. A program with neither answers nor a line for the week has no line.
Behind `differs`, at most five days and then at most five sessions appear as `look`: named ones first (largest token gap first), then unnamed ones (most of our tokens first), ties by key. A gap of 0 is left out.

## What makes a difference without a fault of ours

What we do: each answer id counts once, also when a session was copied or resumed; the running total of Antigravity is left out; calls that were refused are not counted; days are UTC.
Not looked at yet: which of these each program counts in its own total. The first real comparison goes here.

- OpenCode gives thinking beside the output: whoever writes its line adds both for `output`.
- Answers of Antigravity know only the change time of their file, so they may lie in another day or week.
- All accounts of a program are one sum, so `theirs.tsv` must hold the sum over all accounts too.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done; standard error prints `fits N, differs N, no-total N, not-counted N` |
| 1 | bad arguments or `FIRST_DAY` is not a day |
| 2 | `theirs.tsv` cannot be read or has a bad line (its number is printed) |
| 3 | `answers.tsv` is damaged or has no line end at its end |
| 5 | more than 65,536 groups, or more than 10,000,000,000,000 tokens in one group and kind |
| 6 | the state folder cannot be written |

On any code but 0 `against.tsv` stays as before.

## Memory and tests

All memory is static, about 14 MB (65,536 groups, 0.5 MiB index, 1 MiB text).

- `usage_against_judge_test`: 5% border, largest numbers and rounding, 0 vs unknown.
- `usage_against_test`: hand-worked week (re-run safe), missing `theirs.tsv`, five largest ties, zero gaps left out.
- `usage_against_edge_test`: bad lines, other weeks, `(no session)`, full table and sum limit, damaged answers, failing folder.
- `usage_against_fuzz`: `theirs.tsv` parser invariants and `usage_against_ppm` against `gap * 20 <= theirs`.
