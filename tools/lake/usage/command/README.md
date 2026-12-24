# tools/lake/usage/command

One command that shows how much of each limit window is used, when it resets and when it will be empty at the present pace.
It reads the usage history that the Claude desktop app keeps. It needs no transcript and no network.

```
gate/tools/buck2 build //tools/lake/usage/windows:usage-windows --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/usage/command/usage.py CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY
```

`PROGRAM_DIRECTORY` is the folder of the built `usage-windows`. Only Python's standard library is used.

**The history of the app reaches back about 30 days only.** Older samples stay in `limits.tsv`, so the first run should come
soon, and a later one at least every few weeks.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out. An unknown word or a wrong
line stops the script with the line number, before anything is written.

| Line | What |
|---|---|
| `history ACCOUNT FILE` | the usage history of one account; `FILE` may hold spaces and begin with `~` |
| `reset ACCOUNT WINDOW TIME` | a time at which this window did or will reset, in UTC, as `2026-01-02T03:04:05Z` |

`ACCOUNT` is a label of your own, at most 32 bytes without spaces. The history holds no reset, so a weekly window needs one
`reset` line; whole weeks are added to it. It is read from the configuration at each run and never stored.

```
history amber ~/invented/amber/plan-usage-history.json
history birch ~/invented/birch/plan-usage-history.json
reset amber seven_day 2026-01-02T03:00:00Z
```

prints, in the time zone of the machine:

```
ACCOUNT  WINDOW     USED  RESET                      POINTS/H  EMPTY AT                              STATE          NEWEST
amber    five_hour  30%   -                          10        2026-01-13 20:40 to 2026-01-13 21:22  unknown-reset  2026-01-13 14:00
amber    seven_day  44%   2026-01-16 03:00 inferred  2         2026-01-14 12:24 to 2026-01-15 03:20  empties        2026-01-13 14:00
birch    seven_day  100%  -                          -         -                                     empty          2026-01-13 14:00
```

## What it reads

Of a history file only the time and the shares of each sample: `sd` becomes `seven_day`, `fh` becomes `five_hour`, another
name stays as its own window. The owner of the samples is only compared: a file with samples of two owners is not used,
because their shares would be mixed. A value that is no share is left out and counted.

## State folder

Made with mode 0700; a folder with another mode is refused. A lock lets one run work at a time.

| File | What |
|---|---|
| `limits.tsv` | every sample ever seen, once, in the columns of `usage_limit` (`tools/lake/usage/record`), sorted by account, window and time; written only when something is new |
| `windows.tsv` | one line per window, in the columns of `tools/lake/usage/windows` |

Both are replaced atomically. When the program fails, `windows.tsv` stays as it was.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | the configuration cannot be read or has a wrong line |
| 3 | the state folder or `limits.tsv` cannot be used; nothing is changed |
| 4 | a history could not be used; the others are done |
| 6 | `usage-windows` failed or a file cannot be written |
| 7 | another run is at work; nothing is changed |

## Tests

CI does not run them. From the repository root, with the built program:

```
USAGE_PROGRAMS=PROGRAM_DIRECTORY python3 -I -B tools/lake/usage/command/tests/test_usage.py -v
```
