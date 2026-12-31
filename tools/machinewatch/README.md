# tools/machinewatch

Says what is wrong on a machine now, and gathers this from several machines into one file with one line for each new alarm.

```
machinewatch look SETTINGS      one look at this machine; the list goes into the file `now` of the state folder
machinewatch tell SETTINGS      prints that list, and notes that somebody asked
machinewatch gather SETTINGS    asks every machine for its list, and adds what is new to one log
```

It is a single C17 binary (`//tools/machinewatch:machinewatch`) with no runtime dependencies beyond standard system libraries. A timer starts `look` on each machine and `gather` on one of them, for example every two minutes.

## Rules of `look`

One rule on a line; words as in a shell, `#` begins a comment.

| Rule | Alarm |
|---|---|
| `state DIR` | none: the folder for the list; must be there in the settings |
| `machine NAME`, `also FILE` | none: a label; more rules from a file beside the settings that may be missing |
| `floor FOLDER GB` | `disk-low`: less free space than that. `disk-unknown`: it cannot be read |
| `held GB` | `deleted-file`: a process holds a deleted file of this size or more. Folder listings do not show such a file |
| `late NAME SECONDS` | `command-long`: a process of this name is older. The name is that of the kernel, the program, or the script behind an interpreter |
| `spent SECONDS`, `fine NAME` | `command-busy`: a process used more processor time, whatever its name; not for the names in `fine` |
| `ask NAME COMMAND...` | `check-says-no`: the command did not end with 0; its first line is told |
| `look COMMAND...` | the alarms of another watcher in the form of `lib/fmt/alarmline`; `watcher-fails` when it gives no whole list |
| `asked SECONDS` | `nobody-asks`: no `tell` for so long, so the machine that gathers may be gone |

A command of `ask` or `look` has 25 seconds, or those of a line `answer SECONDS`; then it is ended with its children. Files of processes of other
users cannot be seen without root. An alarm names a process by its name in the kernel or by the name in the rule, never by its other words, because
these can hold secrets. The first line of a check that says no is told as it is.

The list has the form of `lib/fmt/alarmline`: always everything that is open, so what is missing is over. That form holds 256 alarms; when there are
more, the last one is `too-many`, and `gather` then calls nothing over. Settings with a wrong line stop `look`; `gather` tells it as a silent machine.

## Rules of `gather`

| Rule | Meaning |
|---|---|
| `state DIR`, `log FILE` | its memory; the file that gets the lines |
| `from NAME COMMAND...` | a machine and the command that prints its list, for example `ssh NAME machinewatch tell SETTINGS` |
| `answer SECONDS` | how long such a command may take (25) |
| `silent SECONDS` | `machine-silent` when no new list came for so long (600); the clock of that machine does not matter |
| `quiet SECONDS` | an alarm that ended and comes back is told again only after this time (1,800) |

A line: `TIME MACHINE open|over KIND SUBJECT WORDS` with tabs. While a machine is silent, its other alarms are not called over.
The memory is written before the lines and put in place after them. With a full disk `gather` ends with 2 and writes nothing; the alarms that are still open
when there is room again get their line then. After a crash between the two a line can come twice.

Exit code 0: done; 2: wrong call or settings, or a file cannot be used; 3: another `gather` works. An alarm does not change it.

Not here: a message to a person, ending a process, forecasts (`tools/hwwarn` gives them through `look`).

Tests: `//tools/machinewatch:machinewatch_test`.
