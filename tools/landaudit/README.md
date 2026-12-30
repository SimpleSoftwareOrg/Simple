# tools/landaudit

Checks afterwards that every commit on a branch matches its landing record, and lists any difference without stopping at the first one. It only reads.

```
landaudit [--git PROGRAM] [--now SECONDS] REPO BRANCH FROM_COMMIT RECORDS [OLD_TIMES]
landaudit [--git PROGRAM] --from-branch REPO BRANCH FROM_COMMIT
```

It opens git with fixed words and no shell, using `lib/io/gitrun` and `lib/fmt/landmark`. It writes nothing to the repository and moves no ref.

## Input

- `--now`: the present time in UTC epoch seconds (`0` to `253402300799`). Without it the system clock is read. Only the missing readings of `unread_undo` depend on it.
- `REPO`: absolute path of a bare git repository, or of the `.git` folder of a checkout.
- `BRANCH`: branch name (`latest` resolves to `refs/heads/latest`) or full `refs/...` name.
- `FROM_COMMIT`: 40 lowercase hex commit ID. Must exist in `REPO` and be an ancestor of `BRANCH`. The audited range is commits reachable from `BRANCH` and not from `FROM_COMMIT` (`FROM_COMMIT..BRANCH`), read in reverse topological order.
- `RECORDS`: tab-separated text file (no header line, LF line endings) with 10 fields per line:

```
landing	commit	tree	question	offered_s	landed_s	good_s	takes_back	undo_kind	read_after_s
```

| Field | Form |
|---|---|
| `landing` | decimal integer, 1 to 4294967295, no leading zero |
| `commit` | 40 lowercase hex digits (final commit of the landing) |
| `tree` | 40 lowercase hex digits (proven tree) |
| `question` | 64 lowercase hex digits (without `sha256:`) |
| `offered_s` | UTC epoch seconds (`0` to `253402300799`, `1970-01-01T00:00:00Z` to `9999-12-31T23:59:59Z`), or `-` when unknown |
| `landed_s` | UTC epoch seconds (`0` to `253402300799`, `>= offered_s` when `offered_s` is known) |
| `good_s` | UTC epoch seconds (`0` to `253402300799`, `>= offered_s` when `offered_s` is known), or `-` when not yet `good` |
| `takes_back` | `0` when not an undoing, or landing number `>= 1` |
| `undo_kind` | `none` when `takes_back` is `0`; `plain` or `rule` when `takes_back` is `>= 1` |
| `read_after_s` | UTC epoch seconds (`0` to `253402300799`) of a `read-after` reading, or `-` when there is none |

`RECORDS` may hold the whole log. A record whose `commit` is `FROM_COMMIT` or an ancestor of it does not count: it gives no finding, no day and no time. It only marks where the numbers and the days go on, and the records that count are compared with it: one that has its number again is a `duplicate_number`, one that stands before it in `RECORDS` is an `order_differs`. When both records of a number, or both of a wrong order, are in `FROM_COMMIT`, nothing is named: only an audit from an earlier commit names them. Without the records before `FROM_COMMIT` a number that is given again is not seen either: give the whole log. A record whose commit is neither there nor in `FROM_COMMIT..BRANCH` counts as a lost landing. So an undoing by rule that is younger than 24 hours at one audit must stand after the `FROM_COMMIT` of the next one, or nobody asks for its reading again.

When a record has `undo_kind` equal to `rule` and `read_after_s` is `-`, it counts as not read, and is named as `unread_undo` as soon as more than 86400 s have passed since `landed_s`. A `read-after` reading counts as within 24 hours when `0 <= read_after_s - landed_s <= 86400`.

- `OLD_TIMES` (optional): tab-separated text file (no header line, LF line endings) with 2 fields per line:

```
metric	seconds
```

`metric` is `offered_to_landed` or `offered_to_good`; `seconds` is a decimal integer (`0` to `18446744073709551615`, no leading zero except `0`).

## Findings

Both git history and `RECORDS` are read completely before comparing. Never stops at the first finding.

| Finding | Meaning |
|---|---|
| `commit_without_landing` | A commit on the branch has no valid `Landing*` block, an incomplete multi-commit landing, an inconsistent total, or a landing number absent from the records that count |
| `landing_without_commit` | The recorded commit of a landing is not on the branch (a lost push): no commit there has its number (`missing_on_branch`), or the final commit with its number is another one (`branch_has:` and that commit) |
| `wrong_tree` | The tree of the landing's final commit on the branch differs from `tree` in `RECORDS` |
| `missing_number` | A landing number strictly between the smallest and largest seen is absent from both the branch and `RECORDS`. Numbers below the largest one that `FROM_COMMIT` contains are not looked at |
| `duplicate_number` | A landing number stands twice on the branch (duplicate `(landing, place)` or non-contiguous group) or twice in `RECORDS`, also when `FROM_COMMIT` contains the first of the two |
| `unknown_proof` | A commit's `Landing-question:` digest differs from `question` in `RECORDS` for that landing |
| `order_differs` | A landing present on both sides appears in `RECORDS` before an earlier matched landing on the branch, not only the one right before it, and also when `FROM_COMMIT` contains that one (reported on the later branch landing) |
| `unread_undo` | A landing that takes another one back, with `undo_kind` equal to `rule`, was not read within 24 hours (86400 s) after its own `landed_s`: more time has passed without a reading, or the reading came later, or it is older than the landing. The finding names the landing that takes back, not the one taken back |

The day of a finding on a commit is the committer date, but never earlier than the landings before it on the branch, nor than the `landed_s` of its own record: an old date does not hide a commit that was pushed past the order. The latest day of a landing before it is the later one of its `landed_s` and the committer date of its recorded commit. A finding on a record alone counts on the day of `landed_s`, a `duplicate_number` no earlier than the landings that `FROM_COMMIT` contains; a missing number counts on the day of the next number.

## Output

Tab-separated lines, ending with `clean_days`:

- `finding	KIND	YYYY-MM-DD	LANDING	COMMIT	DETAIL` (`-` when absent)
- `time	YYYY-MM-DD	METRIC	P50	P90	COUNT` for each UTC day (`landed_s`) with samples (`offered_to_landed`, `offered_to_good`). `P50` is the lower middle value; `P90` is nearest-rank `ceil(0.90 * COUNT)`.
- `compare	METRIC	NEW_P50	NEW_P90	OLD_P50	OLD_P90	RATIO	AIM` when `OLD_TIMES` is given. `RATIO` is `NEW_P50 / OLD_P50` cut to two decimals, or `-` when undefined. `AIM` (**R35**) is `met` when `NEW_P50 <= OLD_P50 / 2`, `not_met` when greater, and `unknown` when either side has no samples or `OLD_P50` is `0`.
- `day	YYYY-MM-DD	LANDINGS	FINDINGS` for each UTC day that has at least one landing or finding, sorted ascending.
- `clean_days	N` (always the last line): count of trailing days in the day list with zero findings (`0` if the last day has a finding or if no days exist).

With `--from-branch`, prints one `RECORDS` line per completed landing (all places `1..total` present) in branch order, with `-` for `offered_s`, `good_s`, and `read_after_s`, and `plain` when `takes_back` is non-zero (`none` when `0`).

## What it refuses

- Missing, unreadable, or oversized input files (`>= 4194304` bytes).
- Lines without LF, wrong field count, invalid hex IDs, leading zeros on numbers, integer overflow, timestamps above `253402300799`, unknown `undo_kind` or metric words, `takes_back == 0` with `undo_kind != none`, `takes_back > 0` with `undo_kind == none`, or `landed_s` / `good_s` earlier than `offered_s`.
- Unknown flags, wrong argument count, a `--now` that is no such time or stands with `--from-branch`, an unreadable system clock, invalid `FROM_COMMIT`, missing repository or branch, `FROM_COMMIT` not an ancestor of `BRANCH`, or a git that could not compare the two (said apart).
- More than 4096 commits, 4096 records, or 4096 `OLD_TIMES` lines.
- More than 4096 findings or 4096 distinct UTC days (refuses with exit 2 instead of dropping results).

## What it does NOT do

- Repairing, reverting, or moving any branch or ref.
- Writing to the repository or event log.
- Serving a web page or connecting to a network.
- Comparing `takes_back` in `RECORDS` with the `Landing-takes-back:` line of the commit.
- Determining whether a `read-after` reading came from an authorized account.

## Limits

- `LANDAUDIT_COMMITS_MOST`: 4096 commits in `FROM_COMMIT..BRANCH`.
- `LANDAUDIT_RECORDS_MOST`: 4096 records, those that do not count included. Each record whose commit is not in the range costs one call of git: 4000 of them took about a minute.
- `LANDAUDIT_OLD_TIMES_MOST`: 4096 lines in `OLD_TIMES`.
- `LANDAUDIT_FINDINGS_MOST`: 4096 findings.
- `LANDAUDIT_DAYS_MOST`: 4096 distinct UTC days.
- `LANDAUDIT_FILE_BYTES`: 4194304 bytes (4 MiB) max per input file (strictly less).
- `LANDAUDIT_LIST_BYTES`: 1048576 bytes (1 MiB) for `git rev-list` output.
- `LANDAUDIT_COMMIT_BYTES`: 131072 bytes (128 KiB) for one commit object.
- Git executable: `/usr/bin/git` (override with `--git PROGRAM`).
- Static memory only; no heap allocation in C code.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | Audit completed with 0 findings, or `--from-branch` succeeded |
| 1 | Audit completed and printed one or more findings |
| 2 | Usage error, bad/unreadable/oversized input, limit exceeded, or git failure |
| 3 | Output write failure |

## Tests

- Unit tests: `landaudit_parse_test`, `landaudit_check_test`, `landaudit_range_test`, `landaudit_report_test`.
- Fuzz target: `landaudit_fuzz`.
- Real git test: `tools/landaudit/tests/real_git.sh` (needs `//tools/landaudit:landaudit`).
