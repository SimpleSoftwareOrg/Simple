# checkproof

Would this check have caught the fault, and is it quiet on good code?

Run `python3 -I -B tools/checkproof/checkproof.py` with `--out DIR` and one command:

| Command | Runs |
|---|---|
| `pairs PAIRS CHECKS` | every check on the code before and after each repair |
| `good N CHECKS` | every check on the last N first-parent commits, newest first |
| `new CHECK PAIR` | one check and one repair: 1 broken, 20 repaired, 1 taken out, 300 good versions |
| `more N` | adds N older good versions to the question in DIR |

Options: `--repo DIR` (else current directory), `--tip COMMIT` (`good` and `new`), `--carry FILE` and `--carry-from COMMIT` (not `more`), `--good N` (`new`, up to 1,000), `--began COMMIT` (`new`, leaves out versions holding the fault before counting), `--out-of COMMIT` (`new`, commit to take the repair out of), `--copies N` (at most N trees at a time, default 2), `--seconds N` (timeout per run, default 3600). Unknown options for a command exit 2.

`PAIRS` (tab-separated, optional fourth field for the test name; lines starting with `# ` ignored):

```
sample-fix	0123456789abcdef	fedcba9876543210	sample_test
```

`CHECKS` (tab-separated; `CHECK` and `PAIR` take one line):

```
lib/example/item:item_test	checkrows-producing-command
```

Each command runs under `bash -c` in a detached tree with `CHECKPROOF_CHECK`, `CHECKPROOF_COMMIT`, `CHECKPROOF_TEST`, and `CHECKPROOF_OUT`. It is not told whether the tree is broken. It must print a whole block of `tools/checkrows` (`question`, `check` lines, `end` with count) on standard output; its exit code is never read. All checks and all repeats on one commit run one after the other in the same folder. So a command must leave the files of the tree as they are, put its own files into `CHECKPROOF_OUT`, and wait for all that it starts. Missing, duplicate, malformed, truncated, timed-out, or over-16-MiB output is `machine failed`.

`DIR/table.tsv` starts with `checkproof\t1`, followed by 13 tab-separated fields per run:

1. `run`: 1, 2, 3 in plan order
2. `check`: check name
3. `where`: `broken`, `repaired`, `taken out`, or `good`
4. `repair`: repair name, or `-` for good versions
5. `commit`: commit id
6. `tree`: git digest of the tree as it was made, before the first command ran in it
7. `carried`: comma-separated carried files, or `-`
8. `repeat`: 1, or 1 to 20 on repaired trees
9. `version`: from the check line
10. `key`: findings key from the check line
11. `findings`: count from the check line
12. `said`: `red`, `green`, `left out`, `did not build`, `machine failed`, or `nothing to judge`
13. `ms`: runtime in milliseconds

Summary lines per repair:

- `blocked a good repair`: red on the repaired tree, even once.
- `caught`: red before and always green after.
- `not caught`: only `green` or `nothing to judge` on both.
- `no answer`: everything else, including `did not build` before all.

Exit 0 when every run has a line; exit 1 when any run says `machine failed`; exit 2 on usage or I/O errors; exit 143 when stopped with SIGTERM.

Stopped and started again: Ctrl-C and SIGTERM end the running command with its whole session. After any other stop (SIGKILL, a closed terminal) it goes on until the next call: that call ends it, if the process in `DIR/running` still has the same start time. A process that left the session (`setsid`) goes on. Then the same `pairs`, `good`, or `new` call cuts a half last line, checks the rest against `plan.json`, removes only trees listed in `made.tsv` (never symlinks or foreign files), and runs what remains. A stopped `more` is continued with the call that began the question, because `more N` always adds N.

- It judges nothing. Whether a proof holds is the work of `lib/ds/proofrule`.
- Another repair, another check, a changed command: a new DIR. A run that says `machine failed` stays in the table. For good versions ask with `more`; for the others begin again in a new DIR.
- One run after the other. 300 versions of a check that builds take hours.
- The store borrows the objects of the repository: do not move that while a question is open.
- Real faults and their numbers do not belong into this repository.
- Run tests with `python3 -I -B -m unittest discover -s tools/checkproof/tests -p 'test_*.py'`.
