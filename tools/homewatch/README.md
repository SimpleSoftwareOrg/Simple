# tools/homewatch

Follows one branch from one address into one or more homes, logs each run on one line, and summarizes each day with gaps, restarts, lag, and missed commits.

```
tools/homewatch/homewatch follow --state DIR [--branch NAME] [--to-branch NAME] [--log FILE] FROM HOME [HOME...]
tools/homewatch/homewatch days [--state DIR | --log FILE] [--limit SECONDS] [--since EPOCH] [--until EPOCH]
```

It needs Python 3 and git. Standard library only.

## Commands

| Command | Does |
|---|---|
| `follow` | Takes a non-blocking lock at `DIR/homewatch.lock`, fetches `refs/heads/BRANCH` from `FROM` once into `DIR/mirror.git`, hands it on to each `HOME` as `refs/heads/TO_BRANCH`, and appends one tab-separated line to the log. Never uses `--force` or `+` in a refspec. |
| `days` | Reads the log without changing anything or calling git. Prints one line per UTC day from the first day through the last (including silent days with zero lines), then a `streak` line. |

`HOMEWATCH_STATE` supplies `--state` when the flag is omitted. `--log` defaults to `DIR/homewatch.log`. `--branch` defaults to `main`, `--to-branch` defaults to `--branch`, and `--limit` defaults to `120` seconds.

## How commits are handed on

- Local directory `HOME`: runs `git --git-dir=HOME fetch --no-tags -- DIR/mirror.git refs/heads/BRANCH:refs/heads/TO_BRANCH` (no `+`). This works with `tools/repohome` bare repositories whose `pre-receive` hook refuses direct pushes.
- Remote address `HOME` (contains `://`, or a colon before the first slash as in `host:path`; write `./a:b` for a local folder with such a name): runs `git --git-dir=DIR/mirror.git push -- HOME refs/heads/BRANCH:refs/heads/TO_BRANCH` (no `--force`, no `+`). A push rejected by the remote (such as a `pre-receive` hook) is logged as `error`, while an unreachable remote is logged as `away`. Nothing is pushed while `DIR/mirror.git` has no commit yet; every remote home is `error` then.
- When `FROM` is not a fast-forward over `DIR/mirror.git`, `follow` stops with exit 1, says the branch went back, leaves the mirror and every home alone, and logs `rewound`.
- When `FROM` is unreachable, `follow` logs `from_error` with `from_oid=-` (never guessing the old commit), still tries to deliver whatever `DIR/mirror.git` already holds to behind homes, and exits 1.
- All homes are served at the same time. When one home is away, missing, diverged, read-only, or hangs, the other homes still get the commit. A home that was away receives all missed commits on a later run.
- For a local directory home, when it already contains `FROM`'s commit as an ancestor, its state is logged as `ahead`. Remote homes do not check ancestry: a non-fast-forward push (including when the remote is ahead) is logged as `diverged` and counts as behind.

## Time limit of a run

A run has 50 seconds, so that it ends before the next one starts. `FROM` may use 40 % of them (20 seconds); the homes may use all that is left. `HOMEWATCH_RUN_SECONDS` (1 to 3600) sets another limit, for example for the first run with a large repository. With a limit above about 55 seconds the next runs of a timer can meet the lock, and those minutes are gaps.

- `FROM` gives no answer in time: `from_error`, as when it is unreachable.
- A home gives no answer in time: `away` for this home only.
- git ends with any other failure, also by a signal, at one home: `error` for this home only. At `FROM`: `from_error`.

When the time is over, git and the programs it started (`ssh`) get `SIGTERM`, and `SIGKILL` after at most 2 seconds.

## Log line

Each run appends one line in a single `os.write` call with `O_APPEND`:

```
hw1	EPOCH	BOOT_ID	STATUS	FROM_OID	MIRROR_OID	HOME_COUNT	LABEL,STATE,OID,BEHIND_S...
```

No line is written when the arguments are refused, the lock is held, git is missing, or `DIR` or the log cannot be used. Such a minute shows up as a gap. When the log ends in a cut line, the next run starts a new line first.

- `STATUS` is `ok`, `partial`, `home_error`, `rewound`, or `from_error`.
- `STATE` is `ok`, `ahead`, `away`, `diverged`, `held`, or `error`.
- `BEHIND_S` is seconds since the oldest commit the home still lacks was first seen by `homewatch`, or `0` when caught up (and in the run that first sees the commit), or `-` when unknown: with `from_error` and `held`, and for a home that had every commit (logged as `ok` or `ahead`) and is now `away`, or `error` while it still holds `FROM`'s commit (`OID` is that commit, for example when only writing is refused).
- A home that had `FROM`'s commit and is now `diverged`, or `error` with another `OID` or with `-`, has lost it. `error` with `-` means that the home was reached but its branch could not be read: a wiped folder, a deleted branch, or git failing there. It is behind again, counted from the run that saw the loss.
- A cut or malformed line is named on stderr (`homewatch: cut line N: REASON`), counted in `cut=`, and `days` continues with the rest of the log.

## Time and boot id

`current_time()` returns Unix seconds (overridable via `HOMEWATCH_NOW`). `current_boot_id()` reads `/proc/sys/kernel/random/boot_id`, or `-` if unreadable (overridable via `HOMEWATCH_BOOT_ID`).

## Days output

One line per UTC day:

```
day	YYYY-MM-DD	max_lag=SECONDS|-	gaps=N	restarts=N	never_got=N	rewound=N	from_errors=N	clock_back=N	status=ok|fail
```

- Every calendar minute without a valid log line between the start and end of the range is counted as a gap. For a single log without `--since`/`--until`, day 1 starts at its first valid line, middle days cover all 1440 minutes (so a silent day counts as `gaps=1440`), and the last day ends at its last valid line. With `--since` or `--until`, bounds are rounded down to whole UTC minutes (`start_min = since // 60` inclusive, `end_min_excl = until // 60` exclusive), and record filtering, `never_got` charging, and gap counting all use `[start_min, end_min_excl)` (with `start_min` defaulting to the first record's minute and `end_min_excl` to the last record's minute plus 1 when omitted). An empty minute range fails with exit 1. A window without any valid line is reported as all gaps with exit 0 when both bounds are given; with only one bound it fails with exit 1.
- A change of `BOOT_ID` between consecutive valid lines counts as a restart and a gap.
- A timestamp earlier than the previous valid line increments `clock_back`.
- `never_got` counts distinct commits seen on `FROM` that at least one home did not hold (as `ok` or `ahead`) by the end of the log, charged to the day the commit was first seen, or, when the home had it and lost it, to the day the loss was seen. Several homes without the same commit count once per day. Of a home that lost several commits at once only `FROM`'s commit at that run is counted, because the log does not tell how many older ones went with it.
- `max_lag` is `-` (unknown, never `0`) on days with no lag observation.
- A day has `status=ok` only when `max_lag` is known and `<= LIMIT`, `gaps == 0`, `restarts == 0`, `never_got == 0`, `rewound == 0`, `from_errors == 0`, and `clock_back == 0`.
- The last line is:

```
streak	DAYS_IN_ROW	limit=LIMIT	days=TOTAL_DAYS	cut=CUT_LINES
```

`DAYS_IN_ROW` counts consecutive `status=ok` days ending at the last day.

## What it refuses

- Missing git.
- `HOMEWATCH_RUN_SECONDS` outside of 1 to 3600.
- More than 32 homes, 0 homes, or duplicate home addresses.
- Invalid branch names, empty addresses, addresses starting with `-`, or strings with control characters. (In the log label, basename characters outside `[A-Za-z0-9._-]` are replaced with `_`, truncated to 20 characters, and followed by `-` and an 8-hex-digit hash of the canonical home address so labels stay stable across reordered arguments and distinct for equal basenames.)
- Non-integer (including non-ASCII digits), negative, or out-of-range timestamps (`HOMEWATCH_NOW`, `--since`, `--until`), `--limit`, `--until 0`, or `--since >= --until`.
- A `follow` run while `DIR/homewatch.lock` is held (exits immediately with code 3).
- A missing log file, or a log with no valid lines in `days` (exits 1).
- A rewound branch on `FROM` or a diverged home (never forced, never overwritten).
- A log line longer than 4096 bytes.

## What it does NOT do

- Pushing to a public host (`landcopy`).
- Creating or configuring a home (`tools/repohome`).
- Sending messages or alerts to a person.
- Checking `tools/repohome` settings or running `tidy`.
- Ending a wait inside the system for a local folder on a network disk that hangs: only git commands have a time limit.
- Resolving a rewound branch or diverged home automatically.

## Limits

- `MAX_HOMES = 32`. Many remote homes on one ssh server mean as many connections at once; its `MaxStartups` must allow them.
- `MAX_LOG_LINE_BYTES = 4096`
- `MAX_EPOCH = 4102444800` (2100-01-01 UTC)
- `MAX_LIMIT_SECONDS = 8640000` (100 days)
- `MAX_BOOT_ID_LEN = 64`
- `RUN_SECONDS = 50`, `MAX_RUN_SECONDS = 3600`, `FROM_SHARE_PERCENT = 40`, `STOP_GRACE_SECONDS = 2`

## Exit codes

| Code | Meaning |
|---|---|
| 0 | `follow` fetched and every home is `ok` or `ahead`; or `days` printed the report |
| 1 | `follow` refused a rewound branch, `FROM` failed, a home failed/diverged, or a command failed; or `days` found no log or no valid lines |
| 2 | Wrong command-line arguments |
| 3 | Another `homewatch follow` holds the lock; ended at once |

## Tests

`tools/homewatch/tests/real_git.sh` runs `tools/homewatch/tests/test_homewatch.py` against the real git with no network and no leftover directories.
