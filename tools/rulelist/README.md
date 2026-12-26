# tools/rulelist

Says which agreed rules of an app are really checked, and is red when a list says more than is there.

```sh
python3 -I -B tools/rulelist/rulelist.py [--root DIR] show [APP...]
python3 -I -B tools/rulelist/rulelist.py [--root DIR] check BASE
```

No `BUCK` file and no outside packages (Python 3.12 standard library only). It writes no file and reads git only for `BASE` (`rev-parse`, `ls-tree`, `cat-file`).

## Exit codes

| Exit | When |
|---|---|
| 0 | Nothing found; also when no app has a list (the last line says `nothing judged`). |
| 1 | Findings, one per line: `<finding> <file>:<line>: <detail>`; `too-many-rules`, `list-misplaced` and `rule-gone` have no `:<line>`. `show` fails only on form faults. |
| 2 | Input cannot be read or understood, unknown commit or app, bad usage. Nothing on stdout; one line on stderr (line breaks in it become spaces), for bad usage the usage and the error. |

## What it reads

| What | Where | How |
|---|---|---|
| List | `apps/NAME/rules/rules.tsv` | Bytes cut at LF; four tab-separated fields (part <= 64 bytes, number 1-999 without leading zeros, <= 64 rules not `ended`, non-empty UTF-8 sentence with no 0x00-0x1F, 0x7F, or edge spaces). |
| Table | `.c`/`.h` below `apps/NAME/rules/` outside `tests` | Each `apprules_rule NAME[...] = { ... }`: `.part`, `.number`, `.check`. |
| Tests | `.c`/`.h` below `apps/NAME/rules/` inside `tests` | Strings after `{` inside `CTEST_SUITE( ... )`. |

Comments, hidden folders, `buck-out`, `__pycache__`, and links are skipped. Exit 2 instead: `apps`, an `apps/NAME/rules` or a list that is a link, a list that is a link in `BASE`, and a `BASE` list with form faults.

Exit 2 also for a table that cannot be read for sure:

- a part or sentence that is no plain text, a number that is no plain digits;
- a `.check` or `.check_end` that is no single name;
- a `.memory_bytes` other than numbers, names, `sizeof NAME`, `sizeof(...)`, brackets and casts to `size_t`, `int`, `long`, `unsigned`, `intN_t` or `uintN_t` (N 8 to 64), with `+ - * /` between them;
- rows in another form than `apprules_rule NAME[...] = { ... }`: a macro in place of `{ ... }`, a word between `]` and `=`, a single rule, a compound literal;
- an unnamed, unknown or repeated field, a `#` directive, a macro in place of a row or behind a complete value.

## Findings

| Finding | Means |
|---|---|
| `list-form`, `number-used-twice`, `too-many-rules` | List breaks the form in `lib/sim/apprules/README.md`, repeats a number in one part, or has over 64 rules not `ended`. |
| `list-misplaced` | A `rules/rules.tsv` below `apps` at another path; nobody would judge it. |
| `check-missing`, `test-missing` | Rule says `checked`, but lacks a function in the table or a matching test. |
| `rule-not-in-list`, `table-row-twice` | Table row without a list line, or the same rule twice in the tables. |
| `check-not-said`, `check-of-ended-rule` | Rule is `not checked` yet has a function, or is `ended` yet still sits in a table. |
| `test-of-two-parts` | A test name matches rules in more than one part; it counts for none. |
| `rule-gone`, `sentence-changed` | A rule from `BASE` is missing or its sentence changed without a new number. |

A test name begins with `r3_...`, or with the part (dots as `_`) like `shop_orders_r3_...`, which is required as soon as a number stands in two parts. `show` displays `checked` only when both function and test exist; otherwise `not checked, the list is wrong`. The last line of both commands counts all three states; it says `nothing judged` when there is no rule, and `show` leaves it out when a list has a form fault.

**Never red:** a `not checked` rule (even without a table row), an app without a list, or `ended` set back to another state.

## Limits and notes

- `nothing judged` is not the same as good. It means that no app has a rule in a list.
- What it does not see: whether a check checks what its sentence says; whether the sentence in the table in C is the one of the list; whether the build runs the test (it reads the name in `CTEST_SUITE`, not the `BUCK` file); what a macro stands for: any single name but `NULL` in `.check` counts as a function, also a macro that means `NULL`; a table or a single rule that a macro writes, or whose type has another name (`typedef`) or stands behind `typeof`; a table inside a `struct`; that a table is switched off: one inside `#if 0` is read and counts like any other; a test of the rule outside `apps/NAME/rules`.
- An app that is deleted takes its list with it: this is said and not red.
- Another question, `tools/rulerows` (#1365): does every agreed rule have a line? This program only asks whether the lines are true.
- Tests: `python3 -B tools/rulelist/tests/test_rulelist.py -v`. They do not run in the hosted checks yet (`.github/ci/tool-tests.sh` runs only `tools/tests`).
