# tools/lake/command/watch

Shows, while agents work, every open shell command that runs longer than 99 of 100 of its kind.

```
gate/tools/buck2 build //tools/lake/command/read:command-rows --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/command/watch/alarms.py CONFIG PROGRAM_DIRECTORY [--once]
```

`PROGRAM_DIRECTORY` is the folder of the built `command-rows`. Only Python's standard library is used. A look comes every 30 seconds;
`--once` ends after the first. Everything is in memory, so a start reads the transcripts of 14 days again.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out.

| Line | What |
|---|---|
| `claude DIR` | a folder with transcripts (`*.jsonl`, also in the folders below); may begin with `~`; at least one |
| `pass NAME` | a program that only starts another one and is passed over; at most 16 |

## Output

Columns with tabs. Times are in seconds.

| Line | Columns | When |
|---|---|---|
| `kind` | rung, name, `foreground` or `background`, ends, stopped ones among them, median, 90th and 99th percentile | at the start and once an hour |
| `note` | a sentence | when the history is full; while results name no background task |
| `late` | open for, limit, rung, name, ends of the rung, kind, place, session, agent, id, task | each look, the longest first |
| `look` | time, commands, open ones, late ones, transcript lines that could not be read | each look, the last line |

`kind` lines are printed for rungs with 100 ends or more, and for all commands together.

## Rules

- Rows are joined by id in any order; the first row of each phase and id counts. An end without a start waits one hour.
- A stop ends the command with that task when its own end is no error. A real end wins over a stop, whichever is read first.
- *Background*: asked for, or moved there later. It has its own limits.
- **Limit** = 99th percentile by nearest rank of the first rung with 100 ends or more: the kind, then its first program (`git log+make`
  is `git`, `sleep:git log` is `sleep:git`). If neither has 100, all commands of this place count, however few they are.
- Commands with the exit `error` never ran and are in no limit.
- *Late*: open longer than 60 seconds and longer than the limit.
- History: 14 days by the day of the start in UTC, at most 1,000,000 commands. Above that the oldest day of ended commands is dropped.
  Commands of that day that are read later go too. Each look says how many went; one that is read twice may count twice.
  Open commands are never dropped.
- A file is read on from its last whole line when its inode is the same and it is not shorter, else from the start.

## Not known here

- **Whether a late command still runs.** A command whose session ended without a word stays open and late until the next start, and
  after it as long as its transcript is younger than 14 days. Nobody looks at processes here.
- A file that became shorter and then longer than before between two looks is read on in the middle.

Exit codes: 0 done, 1 usage, 2 the configuration cannot be used, 6 `command-rows` failed or the output is closed.

## Tests

CI does not run them. From the repository root, with the built program:

```
COMMAND_PROGRAMS=PROGRAM_DIRECTORY python3 -I -B tools/lake/command/watch/tests/test_alarms.py -v
```
