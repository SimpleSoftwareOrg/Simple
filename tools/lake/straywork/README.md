# tools/lake/straywork

Finds compilers, linkers and test runners that run outside booked work, by looking at `/proc` once a second. It stops nothing.

    straywork NAMES GROUPS
    straywork NAMES GROUPS FOLDER
    straywork days FOLDER

- `NAMES`: 1 to 64 program names with commas between them, such as `cc1,ld.lld,pytest`. Each has 1 to 31 letters, digits and `._+-`. The
  kernel keeps 15 bytes of a name, so the first 15 are compared, whole: `cc1` is not `cc1plus`.
- `GROUPS`: 1 to 16 beginnings of cgroup paths that belong to booked work, each with `/` at its start. They are beginnings of texts:
  `/work/box` holds `/work/box2` too; `/work/box/` leaves that out, but also `/work/box` itself. cgroup v2 is needed, root is not.
- `FOLDER` must exist. Without it the lines go to stdout: strays after each look, the day at its end.
- `straywork days FOLDER` prints how many whole days in a row, back from yesterday, were `clean`, at most 90. A missing file ends the row.
  Today does not count, neither way. A program with the name `days` is watched only with FOLDER.

Exit code 0: stopped by SIGTERM or SIGINT, or `days` is printed; 1: a clock, `/proc`, a broken file of the day, stdout or the last saving
failed; 2: refused, with one line on stderr. When stdout fails, also at the change of the day, `straywork` ends at once and
writes nothing more to it.

## The lines

    stray,FIRST_MS,LAST_MS,NAME,GROUP,CPU_MS,PEAK_KIB
    day,DATE,UNTIL_MS,WATCHED_MS,STRAYS,STRAY_CPU_MS,ALL_CPU_MS,SHARE_MILLE,STATE

- A stray gets its line when it has ended, or when `straywork` stops, but not after stdout failed. `CPU_MS` is all its processor time as seen
  last. `PEAK_KIB` is empty when it is unknown. In a group each comma, quote, space and byte that is not plain ASCII becomes `_`, and it is cut
  at 200 bytes.
- The figures of a day hold only processor time that was used while `straywork` looked: the growth from one good look to the next, in the
  day of the later one. The growth over a gap (below) is left out, for the strays and for all. `CPU_MS` of a stray is its whole time, gaps too.
  The share is of the processor time that was used, not of what the machine has.
- `STATE` is `not watched` below 23 hours, whatever was found; else `clean` or `strays`.

## Reading the numbers

- **It sees only what lives at the moment of a look.** A program that lives less than a second is often missed, and the time after its last look
  is lost. So `clean` means "none was seen", and processor times are at least that much.
- **Not every program is read in every look.** New ones are read in their first three looks, because a program is born with the name of its
  parent. Strays are read in every look, all others once in 16 looks. So an old program that turns into a compiler, such as a script that
  waits some seconds and then calls `exec`, is found up to 16 looks late, and its time before that is not counted. **When it ends before its
  turn, it is missed**, and the day can still say `clean`. This keeps `straywork`
  small: with 1,872 processes at the end and 712 strays in 10 minutes it used 2.7 s of processor time, 0.4% of one processor.
- Run it in the process space of the machine itself, not in a container, and not where `/proc` hides the programs of others: when process 1
  cannot be read at the start, it ends with code 1.
- At most 512 strays at once; further ones are not counted. That day is not clean anyway.

## Days

- Days are UTC. A look belongs to the day in which it is taken, and the time between two good looks counts as watched. More than 10 seconds
  between them are a gap: nothing is added, neither watched time nor processor time. A clock that was set back counts no watched time
  twice; the look after the step back comes behind a gap.
- A stray that runs over midnight counts in both days; its one line stands in the file of the day in which it ended. After a restart of
  `straywork` a running stray counts again.

## The files

| Name | Contents | Written |
|---|---|---|
| `strayday-<yyyymmdd>.csv` | the line of the day | replaced once a minute, at the stop, at once for the first stray of a day, and when many lines wait |
| `stray-<yyyymmdd>.csv` | the strays | lines are added after the other file is saved |

- A start and a new day go on with the file of that day. A broken one ends the program with code 1; it is never overwritten.
  When it is the file of a new day, the strays that still run get their lines in the file of the old day.
- Files of a day more than 90 days ago are removed at the start and at each new day, only with exactly these names.
- The day changes only when the old one is saved. While the folder refuses, no look is taken then; it is tried again each second, and that
  time is a gap when it is longer than 10 seconds. Lines of strays wait in memory, at most 512 KiB.
- **A killed program** can lose up to a minute of figures and lines, the line of a stray too. But the file of the day keeps that there was
  one, from the look in which the first was seen. One hole stays: the folder refuses, then the first stray of a day comes, and the program ends
  before the folder takes anything. When it ended with `could not be written`, or was killed meanwhile, do not trust the file of that
  day: it can still say `clean`.

## What it reads

`stat`, `cgroup` and `status` of a process, and `/proc/stat`. Never `cmdline` or `environ`, because they can hold secrets; a test plants a word there.
Names are written as they stand in `NAMES`. Only the group is a foreign text: do not put secrets into names of groups.

## Parts and tests

| Header | Job | Test |
|---|---|---|
| `straylist.h` | NAMES and GROUPS | `straylist_test`: limits, 15 bytes, beginnings |
| `straystat.h` | the texts of the kernel | `straystat_test`: brackets in names, cut lines, tabs, idle time |
| `straylook.h` | one look: who is new, goes on, has ended | `straylook_test`: over an invented `/proc` |
| `strayday.h` | the figures and the line of a day | `strayday_test`: 23 hours, gaps, clocks, changed lines |
| `straykeep.h` | the files | `straykeep_test`: names, age, restart, full disk, days in a row |
| `straywork.h` | arguments and the loop | `straywork_test`: whole days with an invented clock |
| `straysys.h` | the numbers in the real `/proc` | `straysys_test` |

`stray_fuzz` reads any text, and walks through invented worlds: every row is a stray of that world, after 16 quiet looks none is missing, and
each one that began has ended or still runs. `tests/straykit.h` is the invented `/proc` and folder.
