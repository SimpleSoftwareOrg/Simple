# gatetrial

Before we move to another version of the gate: what does it say about our code?

## Call

```sh
tools/gatetrial/gatetrial.sh --work DIR [OPTION]... OLD DEBT NEW [PACKAGE...]
```

Run from inside the repository. `OLD`, `DEBT`, and `NEW` are 40-digit commit hashes of the gate.
Three commits are needed because the repository uses two today: `OLD` builds and tests, `DEBT` judges structure, and `NEW` would replace both.
`PACKAGE` is a folder such as `lib/ds/due`; without one it checks `lib apps systems`.

Options: `--work DIR` (required, empty or the same question), `--product COMMIT` (`HEAD`), `--base COMMIT` (`product~100`), `--gate PLACE` (default GitHub URL), `--modes LIST` (`release san`), `--without-tests`.
Environment: `RIGOR_CLANG`, `RIGOR_SYSROOT`, `RIGOR_MBEDTLS` for `tools/debt.sh`, plus `BUCK2_OLD` and `BUCK2_NEW` for the two pinned Buck2 binaries.
Exit codes: `0` every check ran or did not exist; `1` tables were written, and a check did not run or a test target gave no answer; `2` bad call or nothing to compare.

## What runs where

| Check | Before | After | Command |
|---|---|---|---|
| `structure` | `DEBT` | `NEW` | `tools/debt.sh --cell simple --baseline tools/debt/baseline.tsv --work ...` |
| `buckfiles`, `suppressions` | `OLD` | `NEW` | `gate/rigor` (Python) without `native/`, else `out/release/rigor` built by `native/tools/cc_build.sh` |
| `tests-release`, `tests-san` | `OLD` | `NEW` | `.github/ci/test.sh MODE OUT PATTERN...` |
| `random` | `OLD` | `NEW` | `kind(fuzz_run, ...)` then `.github/ci/fuzz.sh` |
| `versions` | `OLD` | `NEW` | read from `rules/c.bzl`, `toolchains/BUCK`, `tools/buck2.version` |

`gatetrial.sh` fetches, builds, and runs into `DIR/gates`, `DIR/trees`, and `DIR/out`.
`compare.sh DIR TESTS MODES` only reads `DIR/out` and writes the tables.

## Words and tables

A cell in `table.tsv` is a count, `did not exist`, or `did not run`.
A check `did not exist` only when decided before running (missing `tools/debt.sh`, name absent from `gate/order.txt`, or no fuzz target).
A rule `did not exist` when the check ran, reported zero of it, and no non-test program of that gate names it in quotes.
`structure`, `buckfiles` and `suppressions` `did not run` when their output is missing or unreadable, or when exit code, status and findings contradict each other.
`tests-MODE` `did not run` when the build listed no test or was stopped, `random` when its verdicts or the names of its targets are missing or unreadable.
Single targets are judged alone. A test target that the build lists but whose result file is missing or invalid, and a fuzz target without a valid verdict (also when it was not built), count once as `no-answer` and make exit code `1`.
A target of `tests-MODE` that does not build is not counted and does not change the exit code. So read `tests.tsv` too, even when `table.tsv` says `0`: when the build of `tests-MODE` did not end with 0 on a side, it has a row there with target and test `*`, such as `build ended with 0`, `build ended with 3`. A test target that builds on one side only has a row of its own there.

Output files in `DIR`:
- `table.tsv`: `check`, `rule`, `before`, `after`, `new keys` (row `all`, then one row per rule).
- `new-keys.tsv`: `check`, `rule`, `module`, `file`, `function` only `NEW` finds (baseline keys excluded).
- `tests.tsv`: `check`, `target`, `test`, `before`, `after` for differing answers, `built`/`did not build`, `build ended with N`, and `*` for `no answer` (even on both sides).
- `versions.tsv`: flags, pinned downloads (with their `overlay_` parts) and Buck2, present on one side only.
- `seconds.tsv`: step timings before and after.

Example (`table.tsv`):

```text
check          rule             before         after  new keys
structure      all              3              3      1
structure      function-length  3              2      0
structure      lost-result      did not exist  1      1
tests-release  all              0              1      1
tests-release  failed           0              1      1
```

## Stopping and resuming

Each step writes `DIR/out/SIDE/NAME.log`, `.err`, `.seconds`, and last `.code`.
Repeat the same command to resume where it stopped.
Delete `DIR/out/SIDE/NAME.code` to rerun one step.

## Tests

Needs bash, git, jq, and awk (no network, no C build):

```sh
tools/gatetrial/tests/run.sh
```

`tests/test_gatetrial.py`: removed on 31 December 2026, last in 63113b7d2.

## Limits

- `structure` before and after comes from two versions that look differently: the newer one judges rules across targets once over all of them. A new key may be an old fault that nobody could see.
- A target that is no test (a library, a program) and does not build, and a test that builds on neither side, have no name in any table. `tests.tsv` only says that the build did not end with 0; the names stand in `out/SIDE/tests-MODE.err`.
- It decides nothing. Keep, repair first, or start as a trial: a person or the lead writes that beside the table.
- It needs room for two trees with their builds, and both Buck2 programs. The first build fetches the toolchains.
