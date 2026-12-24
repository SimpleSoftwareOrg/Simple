# tools/lake/command/watch

Shows, while agents work, every open shell command that runs longer than 99 of 100 of its kind, and whether it works slowly, is stuck
or waits. `alarms.py` joins and judges, `processes.py` looks at processes, `command_answer.py` holds the table of answers.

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
| `groups DIR` | the folder below `/sys/fs/cgroup` with one control group per command; without it no late command gets an answer |

## Output

Columns with tabs. Times are in seconds.

| Line | Columns | When |
|---|---|---|
| `kind` | rung, name, `foreground` or `background`, ends, stopped ones among them, median, 90th and 99th percentile | at the start and once an hour |
| `note` | a sentence | when the history is full; while results name no background task; when no process is recognised |
| `late` | open for, limit, rung, name, ends of the rung, kind, place, session, agent, id, task, answer | each look, the longest first |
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

## Answer

The first line that fits, over the last 60 seconds: a reason counts when it was seen at any look of this minute. It comes from the
running processes, never from the kind.

| Answer | When |
|---|---|
| *gone* | no process fits at two looks in a row, and no unknown group of the session is younger. Such a command is not late any more |
| `cannot tell: not seen at this look`, `no process found` | no process fits |
| `cannot tell:` and a reason | processes cannot be read or are not recognised; two processes or two commands fit; the group is no own one; a group vanished; the text of the command is not known |
| `cannot tell: watched for less than a minute` | the command is late only since then, or the look before had no answer |
| `working slowly` | 0.1 thread or more, or a file that standard output or error goes to grew |
| `waiting: lock`, `waiting: disk`, `waiting: sleep` | blocked in `/proc/locks`, in disk wait, or a `sleep` runs |
| `cannot tell: elsewhere` | a program of a table runs (`ssh`, `docker`, `buck2`, `gh`, agent programs...), or a network connection is established |
| `stuck` | under 0.02 thread, and at no look a process that just ran |
| `cannot tell: little work` | else |

- **Finding the process:** a shell with the session's id in its environment (only this one name is looked at), whose arguments hold the
  letters and digits of the command, compared by length and digest. Times can differ by minutes, so time decides only between two that
  fit, and only when one is more than 60 seconds nearer.
- Counted are the control group of this shell and all groups with descendants of its processes.
- An unknown group keeps a command from being *gone* only when it may be the command: an agent holds it, and its first program is not a
  shell whose arguments can be read. Not so are what a finished command left behind (the system took it over), a group that another
  command of the session began, and a new command whose call is not read yet.
- If shells of agents run and none fits any open command, a note says "processes not recognised" and nothing is *gone*.
- A gone command is in no limit. A real end that is read later wins.

## Not known here

- Commands in containers or on other machines: transcripts of another machine must not be named, their commands would be *gone*.
- A command that waits for a person's yes has no process and is *gone*, until its real end is read.
- Processor time of a group that began and ended between two looks.
- A file that became shorter and then longer than before between two looks is read on in the middle.

Exit codes: 0 done, 1 usage, 2 the configuration cannot be used, 6 `command-rows` failed or the output is closed.

## Tests

CI does not run them. From the repository root, with the built program:

```
COMMAND_PROGRAMS=PROGRAM_DIRECTORY python3 -I -B tools/lake/command/watch/tests/test_alarms.py -v
python3 -I -B tools/lake/command/watch/tests/test_command_answer.py -v
python3 -I -B tools/lake/command/watch/tests/test_processes.py -v
```
