# tools/nightfind

Uses an idle machine to look for faults: it runs programs that play random input, each time with a new seed, and keeps what they find for a person.

```
nightfind run SETTINGS [SECONDS]    works for so long (3,600), ends earlier when enough finds wait
nightfind count SETTINGS            prints how many finds wait; exit code 1 when there is one
```

It needs bash 5, coreutils, awk (mawk or gawk) and util-linux (`setsid`, `flock`, `prlimit`), uses `/proc`, and needs no network.
A timer starts `run` in the evening. It gives itself the lowest priority (nice 19); a limit for all runs together
is set where it is started, for example `MemoryMax` of a service.

## Settings

Words on a line as in a shell; `#` begins a comment.

| Line | Meaning |
|---|---|
| `state DIR` | finds, running work and the list of nights |
| `fuzz DIR` | every program in the folder is a libFuzzer program (`c_fuzz` builds them as `NAME__bin`) |
| `work NAME COMMAND...` | another program; `{seed}`, `{seconds}` and `{out}` in its words are filled in |
| `seconds N` | time for one run (300) |
| `grace N` | a run that is so many seconds late is killed (60) |
| `workers N` | runs at the same time (4) |
| `memory GB` | a run begins only with so much available memory (16). Below three quarters of it one run a second is killed |
| `threads N` | a run begins only when so many threads are idle, our own runs not counted (8) |
| `most N` | so many finds may wait (20) |
| `stop FILE` | while the file is there nothing begins, and what runs is ended |

Every program runs once, in a random order, before one runs again.

## Finds

A run found something when its exit code is not 0, or when it prints lines `found RULE on THING ...`, as the explorer of JUI does; these lines count
also when the run was ended. A program that was killed from outside, or by the limit of 20 MB for a file, found nothing else.

What makes a find the same one: the program with

- the rule and the first word of the thing: two buttons that break one rule are one find;
- else the failed assertion with its file;
- else the summary of the sanitizer and the first three functions of the stack that are ours. Without a symbolizer (`ASAN_SYMBOLIZER_PATH`) it is the
  addresses in the program, so a new build brings the find again.

Numbers are taken out, but not from addresses. The same find is kept once, in `state/finds/KEY/`: `FIND` (what, seed, command), `log`, and `out`
with the files the run wrote, such as the input.

A person removes the folder of a find that is done. Its `KEY` as a line in `state/known` keeps it from coming back. `state/nights` has a line for
each `run`, also a stopped one: runs, new finds, waiting ones, programs that do not start.

When a run ends, the programs it left behind are ended with it. Two things only a service ends, so start it as one: a program that began a session of
its own, and all programs when `nightfind` itself is killed with SIGKILL.

Exit code of `run`: 0 also with finds; 2: wrong settings; 3: another one is at work.

For tests, `NIGHTFIND_MEMINFO`, `NIGHTFIND_LOADAVG`, `NIGHTFIND_STAT`, `NIGHTFIND_CPUS`, `NIGHTFIND_UPTIME`
and `NIGHTFIND_NOW` name the files or values in place of `/proc` and the clock.

Tests: `bash tools/nightfind/tests/test_nightfind.sh`.
