# tools/startcopy

A copy that nobody ever started is a hope. This starts a program from the copy that [eventcopy](../eventcopy/README.md) keeps, asks it something, ends it
and writes one line. A timer does it once a week, without hands.

```
startcopy SETTINGS
```

It needs bash 5, coreutils, awk, `unshare`, `setpriv`, `mount` and `pivot_root` of util-linux, `ip` of iproute2, a kernel that lets
a user make namespaces, and the `boxgate` program that stands beside it (or in `STARTCOPY_BOXGATE`).

## What a trial does

1. It holds the lock of the copy and takes the last good state into a folder of its own: the first `whole` bytes of the events, and the blobs,
   each of which must fit its name.
2. The program of `prove` opens this state. Its digest must be the one in the copy's `STATUS`.
3. The program starts in the box and gets the question until the wanted answer comes. Then SIGTERM; it has to end with 0.
4. The old events must be the same bytes as before, and `prove` must be able to open what is there now.
5. The folder goes, also after a failure or a signal.

The copy is only read.

## The box

The box has a network with nothing but itself, its own processes, `/usr` for reading, the folder of the trial as `/work`, and four devices. No home, no
`/run`, no `/etc`, so no login, no key, no socket of another program. Its environment is `PATH`, `HOME` and `LANG`.
The program has no right to mount or to change the box, and the calls for keys that the kernel keeps for the user are refused. Before it starts, the first
process in the box looks at its open files, the network, the folders and its rights. When something else is there, nothing starts.

The program can write down that it could not reach something. It does so in the trial's folder, which goes.

## Settings

Words on a line as in a shell; `#` begins a comment.

| Line | Meaning |
|---|---|
| `copy DIR` | the home of `eventcopy take` |
| `room DIR` | where the folder of a trial, `startcopy.trial`, is made and removed; it needs room for one more copy |
| `bring FILE` | a file for `/work`, such as the program; may stand more than once |
| `write FILE LINE` | adds a line to a file below `/work`; `{secret}` in it is a random word, new in each trial and the same in all lines |
| `start COMMAND...` | the program, with paths in the box; the state is `/work/state` |
| `ask COMMAND...` | the question, also in the box |
| `want PATTERN` | a line of the right answer, in quotes when it has spaces; the record says how many there were. It is a POSIX extended regular expression, the kind `grep -E` takes, not a Python one: a `\d`, a `(?:` group, a lazy `*?` and the like are refused at reading, not matched |
| `prove COMMAND...` | the program of `eventcopy --prove`, outside of the box |
| `seconds N` | the longest wait for the answer |
| `record FILE` | gets the line of every trial |

## The line

```
ok at=TIME good=TIME events=BYTES new=BYTES blobs=N held=N digest=FIRST-16 ready_ms=N lines=N seconds=N
FAIL at=TIME REASON
```

`good` is the age of the state that was started, `ready_ms` the time from the start to the wanted answer, `new` what the program wrote in the trial, `held` the blobs
that the copy says it did not take.

Exit code: 0; 1: the trial failed; 2: wrong settings; 3: another trial is at work.

## A real move

This tool never moves anything: a person decides, and only when the first machine is surely off. Two running programs with one past are worse than none. Then:

1. When the first machine is off, `STATUS` of the copy says `FAIL ... the other side ended early`. Then the last `ok` line in its `log` is the state that goes
   on, and what came after its `good` is lost. When it says `held` above 0, so many blobs are not in the copy. With any other reason in `STATUS`, find out why
   first.
2. Copy the copy (`events.raw` cut to `whole`, `blobs`) to where the program keeps its state. Keep the copy itself.
3. Give the program its real settings and logins. They are in no copy, so keep a list of their names beside the copy, without the values.
4. Start it as on the first machine, and ask it what `ask` asks.
5. Point the copy at the new machine before the old one is switched on again.

Tests: `bash tools/startcopy/tests/test_startcopy.sh BOXGATE KEYS`, with the two programs built by Buck2. `checks-git` runs them with a real box
(`tests/real_git.sh`). `--no-box` leaves out the cases that need one.
