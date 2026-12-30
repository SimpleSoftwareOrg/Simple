# apps/factory/starter: starts the right version, and goes back by itself

A small program of its own that starts the current version of an app, watches it and starts it again. When a new version is no good, it
goes back to the one before without a person, without the factory and without another machine. The service manager of the system starts it.

```
starter FOLDER run [--ready-ms 60000] [--trial-ms 600000] [--end-ms 10000] [--pause-ms 1000] [--pause-most-ms 60000]
                   [--system NAME]... [-- WORD...]
starter FOLDER status | back | freeze | thaw | lift | take DIGEST
```

`FOLDER` is an absolute path of at most 95 bytes. The words after `--` go to the app, as does the environment, without names that begin with `STARTER_`.

| In the folder | Holds |
|---|---|
| `app/` | `lib/drv/verstore` with the versions of the app; its table is a `lib/ds/verbook` |
| `system-NAME/` | the same for each attached system, at most 4 |
| `run` | the last start: number, process, version, what was attached, how often it went back, why and since when it is to end |
| `pipe`, `socket`, `lock` | the pipe of the app, the socket for orders, the lock that lets only one starter run |

A new file is put as `app/DIGEST` with mode 0700 (written under another name, then renamed); `take DIGEST` reads it, makes it current and starts it.

## What the app does

Descriptor 3 (`STARTER_PIPE`) is a pipe. The app writes one word a line, each line in one write:

| Line | Meaning |
|---|---|
| `ready` | it works |
| `attached NAME DIGEST` | said **before** the first call into that version of the system |
| `detached NAME` | the app uses its own version again |
| `ending` | a person asked it to end; needed only when a new starter found the app, because then its exit code is not known |

`STARTER_SYSTEM_NAME` is the path of the current version of a system. When it is not there, the app uses its own. What is given at the start counts
as attached from the start. Standard output and error are those of the starter, which goes on when nobody reads them any more. The app must
leave its environment readable (`/proc/PID/environ`) and stay in its process group: a new starter knows it by that.

## Rules

- **Trial.** A version is new until one run of it said `ready` and lived for `trial-ms`. A new version that ends, or is not ready in `ready-ms`, is
  left: one line in the journal, and the one before starts at once. That one is on trial too.
- **At most three** goings back in a row, then it stops and says so. It starts nothing more until `back`, `take` or a new start of the starter,
  which tries the current version once. Going back never leads to a newer version.
- **After the trial** a crash starts the same version again, after a pause that doubles from `pause-ms` to `pause-most-ms`.
- **An attached system is blamed first (R9).** After a crash the next start has the old version of every attached system, at once, also when the
  attached one ran for long. Without an older one the app uses its own. After three such crashes in a row the systems are left out and the rules of the app hold.
- **A clean end** ends the starter too, with code 0: the app ended with 0 after `ready`, by `TERM` or `INT`, or said `ending`. An end with 0 before `ready` is a crash.
- `TERM` or `INT` to the starter ends the app: `TERM` to its group, `KILL` after `end-ms`.
- **An order ends the judgement.** A run is judged only while its version is the current one and no order asked for its end. After `back` or `take`
  its end, also a crash or an end that was too late, blames nobody, and the version of the order starts.
- **A starter that dies leaves the app alone.** The next one finds it by process number, number of the start and a mark in its environment; a
  process or thread that only has the same number is never touched. The trial goes on, and so does an end that had begun: `TERM` comes once more, `KILL` when
  `end-ms` have passed since the first starter began the end, and then the same happens as with the first one. When nobody asked for an end, the
  end of a found app is a crash, because its exit code is not known. When the file `pipe` is gone, the new starter hears the app through the
  pipe that the app still holds.
- **What is left of the app ends with it**, as far as it is in its process group: `KILL` to the group when its first process has ended. The group of a
  found app is ended only when a living process in it carries the mark of this start.
- **The process number is on disk before the program begins.** The new process waits until then and ends when the starter dies first. So there is
  no second one, except when the starter dies while the system loads the program and this step alone takes longer than the next starter looks for it
  (half a second or more). Until that step the process has a name made of the folder and the number of the start; a new starter that finds this name
  ends the process and starts the version again. A word of the app is written to `run` before it is taken out of the pipe. When `run` cannot be written, the error output says
  so and the word still counts, but only for this starter: when it dies before `run` can be written again, the next one does not know the word.
- **An end nobody saw** (the machine went off, the starter died in the middle of a start) starts the same version again; the third in a row counts as a crash.
- **A damaged store**, or one that is empty although something ran before: the version that ran last is started, nothing in the store is changed, and
  `status` and the error output say so. Its file is then not checked. When only the journal is lost, the current version starts and no going back is possible.
- **A file `run` that is damaged or gone**: when a program of this folder still runs, nothing is started and nothing ended; it looks again after each
  pause, and starts the current version when that program has ended.
- **A file `run` from another folder** (the folder was moved or copied, or `FOLDER` is spelled in another way) is treated in the same way, and the end
  of that program blames nobody. So a copy never ends the program of its original, it waits for its end. To use both, delete `run` in the copy.
- When the disk is full, nothing can be started or gone back to; it tries again after each pause.

## Orders

One line on the socket, which has mode 0600. Without a running starter the same command works on the files, so `back` needs only this program; an app
that still runs is then ended by the next starter. `back`, `take`:
the app is ended and the right version started. `freeze` lets no new version in until `thaw`. After a going back the versions that were left are held; `lift` ends that.

The service manager must end only the starter's own process, not its whole group of processes (systemd: `KillMode=process`), else the app dies with
the starter. It should start the starter again only after a failure (`Restart=on-failure`).

`lib/drv/proc` is not used: its children die with the driver, by design. The program is started through `lib/io/posix_proc` with three of its calls replaced.

## Not here

Old files are not deleted. A version that waits in a table written by somebody else is not started. The rows of `status` are for people.

## Tests

Real shell scripts as versions, times of milliseconds. `starter_trial_test` (trial, bad versions in a row), `starter_system_test` (attached systems),
`starter_death_test` (the starter killed at every file step of a start and of a going back, somebody else's process number, what is left of an app, a moved folder),
`starter_begin_test` (a starter that died while its program had not begun yet),
`starter_end_test` (orders and dead starters while an app ends), `starter_order_test` (socket, orders without a starter), `starter_store_test` (damage, a lost `run`), `starter_judge_test` (rules and texts), `starter_fuzz` (any `run` file, any line, any row of ends).
