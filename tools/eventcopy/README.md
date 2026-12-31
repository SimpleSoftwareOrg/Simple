# tools/eventcopy

Keeps a proven copy of an event file and its blobs on another machine. It reads the files of the running program and asks it nothing: no
lock, no stop, no change. So a restart or a new version of that program does not matter to it.

```
eventcopy join SETTINGS                                      one run: both sides, joined
eventcopy give FOLDER [--scan COMMAND]... [--room DIR] [--prove PROGRAM]    the side with the files
eventcopy take HOME [--prove PROGRAM]                        the side with the copy
eventcopy age HOME [--most SECONDS]                          0: the last good copy is younger (1,800 s), 1: it is not
eventcopy check HOME [--prove PROGRAM]                       reads every blob again and opens the copy
```

It is a single C17 binary (`//tools/eventcopy:eventcopy`) with no runtime dependencies beyond standard system libraries. `join` starts the two commands of its settings and gives each the output of the other as its input. A
command may begin with `ssh`, so the files, the copy and the run may lie on three machines, and no machine needs a way to the next one:

```
give ssh source-machine eventcopy give /srv/app/state --prove "'setarch -R statesum'"
take eventcopy take /srv/copies/app --prove "setarch -R statesum"
seconds 540
```

Lines that begin with `#` are left out. `seconds` ends a run that hangs. A service starts `join` every ten minutes.

## What a run does

1. `take` says how many bytes it has, their SHA-256, and which blobs.
2. `give` compares this beginning with its own file. It puts the new bytes aside once, so the bytes that are looked at, counted into the
   digest and sent are the same. Then come the missing blobs. It looks for them after the length of the event file is fixed: a program that stores a
   blob before its event has them all by then.
3. `take` adds the bytes and compares the digest of the whole file. A blob is stored only when its SHA-256 is its name.
4. Both open these bytes with the program of `--prove` (`statesum`) and compare what comes out. The source does it with a short-lived second file in
   `--room`, because its own file may grow meanwhile.

The file `whole` holds the length without an unfinished end. The next run begins there, because a program that starts again may cut such an end.
Without `--prove` nobody knows where that is: then a cut end looks like another history.

`--prove` is a command; the folder comes behind it. Its last word is the program. Write `"setarch -R statesum"` when states hold addresses of the
program: these differ from start to start, and with `setarch -R` they do not. Behind `ssh` such words need a second pair of quotes, as above, because
the shell of the other machine takes one pair away.

**Another history.** When the beginning differs, or the source is shorter, the old copy stays as `events.raw.aside-TIME` and a new one begins. The
status says `aside=1`. After five such copies the next one is refused until a person has looked.

**Secrets.** Each `--scan` command gets a file name as its last word and answers 0 for clean. A blob with any other answer stays at the source and
is counted in `held`; new events with one stop the run. Large contents are cut into pieces that overlap by 4,096 bytes.
The files for the scan and the proof lie in `--room` for that moment; one that a killed run left there is
removed by a run an hour later. Without `--room` they lie in the common folder for temporary files, and nothing is cleaned.

## The line in `STATUS`

```
ok good=TIME events=BYTES new=BYTES blobs=N new_blobs=N held=N odd=N aside=0|1 proof=WORD records=N skipped=N digest=FIRST-16
FAIL at=TIME good=TIME REASON
```

`good` is the time of the last good copy, also after a failure. `odd` counts blobs that cannot be read, are larger than 512 MiB or do not fit their
name at the source; the rest is copied, but the run is no good copy. `skipped` counts records that a newer build wrote: above 0 the program of `--prove` is too old. The file `log` keeps the lines of all runs.

| `proof` | Meaning | Good |
|---|---|---|
| `same` | both sides give the same digest | yes |
| `alone` | only the copy was opened, or the two sides have different programs | yes |
| `none` | no program was given | yes |
| `differs`, `fails` | the digests differ; the copy does not open | no |

Exit code of `join` and `take`: 0 good copy, 1 none, 2 wrong call or settings, 3 another run works on this copy.

Not here: encryption, a copy outside the house, deleting blobs, sending an alarm. `age` is for whoever sends one.

Tests: `//tools/eventcopy:eventcopy_test`.
