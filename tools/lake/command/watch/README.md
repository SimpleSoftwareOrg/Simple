# tools/lake/command/watch

Shows, while agents work, every open shell command that runs longer than 99 of 100 of its kind, and whether it works slowly, is stuck
or waits. Some of them become an alarm. `alarms.py` joins and judges, `processes.py` looks at processes, `command_answer.py` holds the
table of answers, `alarm_book.py` the rules of alarms, `command_state.py` the files.

```
gate/tools/buck2 build //tools/lake/command/read:command-rows --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/command/watch/alarms.py CONFIG PROGRAM_DIRECTORY [--once]
python3 -I -B tools/lake/command/watch/alarms.py show CONFIG [SESSION]
```

`PROGRAM_DIRECTORY` is the folder of the built `command-rows`. Only Python's standard library is used. A look comes every 30 seconds;
`--once` ends after the first. `show` prints the open alarms, of one session or of all, in plain words and nothing when there is none;
it needs no lock, so a hook of an agent program can call it.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out.

| Line | What |
|---|---|
| `claude DIR` | a folder with transcripts (`*.jsonl`, also in the folders below); may begin with `~`; at least one |
| `pass NAME` | a program that only starts another one and is passed over; at most 16 |
| `groups DIR` | the folder below `/sys/fs/cgroup` with one control group per command; without it no late command gets an answer |
| `state DIR` | a folder for rows and alarms, made with mode 0700; without it nothing is kept, a start reads 14 days again, and there are no alarms |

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
| *gone* | no process fits at two looks in a row that are 20 seconds or more apart, and no unknown group of the session is younger. Such a command is not late any more |
| `cannot tell: not seen at this look`, `no process found` | no process fits |
| `cannot tell:` and a reason | processes cannot be read or are not recognised; two processes or two commands fit; the group is no own one; a group vanished; the text of the command is not known |
| `cannot tell: watched for less than a minute` | the command is late only since then, or the look before had no answer |
| `working slowly` | 0.1 thread or more, or a file that standard output or error goes to grew |
| `waiting: lock`, `waiting: disk`, `waiting: sleep` | blocked in `/proc/locks`, in disk wait, or a `sleep` runs |
| `cannot tell: elsewhere` | a program of a table runs (`ssh`, `docker`, `buck2`, `gh`, agent programs...), or a network connection is established |
| `stuck` | under 0.02 thread, and at no look a process that just ran |
| `cannot tell: little work` | else |

- The 60 seconds lie between two readings of the processes, not between the begins of two looks: a look that has many transcripts to
  read comes late to the processes, and the next one follows at once. They are taken from a clock that nobody sets and that stands
  still while the machine sleeps.
- **Finding the process:** a shell with the session's id in its environment (only this one name is looked at), whose arguments hold the
  letters and digits of the command, compared by length and digest. Times can differ by minutes, so time decides only between two that
  fit, and only when one is more than 60 seconds nearer.
- A process that cannot be read or understood is left out.
- Counted are the control group of this shell and all groups with descendants of its processes.
- An unknown group keeps a command from being *gone* only when it may be the command: an agent holds it, and its first program is not a
  shell whose arguments can be read. Not so are what a finished command left behind (the system took it over), a group that another
  command of the session began, and a new command whose call is not read yet.
- If shells of agents run and none fits any open command, a note says "processes not recognised" and nothing is *gone*.
- A gone command is in no limit. A real end that is read later wins.

## Alarm

| Alarm | Opens when | Closes when |
|---|---|---|
| `stuck` | the answer is `stuck` | the command ended or is *gone* |
| `long` | open longer than 3 times the limit and than 10 minutes | the same |
| `again` | one agent asked the same command 10 times within 10 minutes and got the same answer | the question was not asked for 10 minutes |

- `long` is not for watchers that somebody wants: never when the answer is `waiting: sleep` or the kind begins with `sleep:`. It waits
  while the answer is `not seen at this look` or `watched for less than a minute`.
- A command has one alarm at most, also when it is first `long` and then `stuck`.
- Another answer begins a new count. An answer without a digest is never the same as another one.

## Files in `state`

| File | What |
|---|---|
| `rows/commands-<yyyymmdd>.tsv` | the rows of `../read` and rows `gone`, by the UTC day of the row, only added to |
| `alarms.tsv` | `open` or `close`, time_ms, alarm, session, agent, id (of the command, or the digest of the question), kind, answer, since_ms, limit_ms |
| `last` | the time of the last whole look |
| `lock` | held by the one run that works here |

- Rows and alarms are synced after each look, and only then `last` is written. A torn last line is cut at the next start.
- A start loads the rows of 14 days and the open alarms. Then it reads every transcript that changed since two hours before `last`, from
  its beginning. Known rows are not written again.
- Rows of other tools are not kept: an `end` is written when its `start` or `stop` is known, so it may stand before it.
- A command that began more than 14 days ago is not known after a start, and its alarm closes. Nothing here deletes old files.

## Not known here

- Commands in containers or on other machines: transcripts of another machine must not be named, their commands would be *gone*.
- A command that waits for a person's yes has no process and is *gone*, until its real end is read.
- Processor time of a group that began and ended between two looks.
- A file that became shorter and then longer than before between two looks is read on in the middle.

Exit codes: 0 done, 1 usage, 2 the configuration cannot be used, 3 another run works on `state`, 5 `state` cannot be used,
6 `command-rows` failed or the output is closed.

## Tests

The job `checks` of the CI runs the last three when something below `tools/lake` changed, and not the first two, which need the built
program. From the repository root:

```
COMMAND_PROGRAMS=PROGRAM_DIRECTORY python3 -I -B tools/lake/command/watch/tests/test_alarms.py -v
COMMAND_PROGRAMS=PROGRAM_DIRECTORY python3 -I -B tools/lake/command/watch/tests/test_command_state.py -v
python3 -I -B tools/lake/command/watch/tests/test_alarm_book.py -v
python3 -I -B tools/lake/command/watch/tests/test_command_answer.py -v
python3 -I -B tools/lake/command/watch/tests/test_processes.py -v
```
