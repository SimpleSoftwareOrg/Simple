# boxrun: the keeper as a program that stays when its caller goes away

`lib/drv/boxrun` puts real ports under `lib/drv/boxkeep`: the folder of the key's files, a lock on a file, processes, the monotonic clock and the
boot number of the kernel. The program around it is `boxkeep`; a test calls `boxrun_main` in a child process instead.

    boxkeep start  FOLDER KEY     detaches, begins, answers
    boxkeep stay   FOLDER KEY     the same work in the foreground, for a service manager as parent; ends with the box
    boxkeep settle FOLDER KEY     detaches, ends a key whose keeper was killed, answers when the lock is taken

`FOLDER` is an absolute path and must be there; it holds the files of the key and its lock `KEY.hold`. `KEY` is the name of the key without an
ending, like `c1-e1-a7`.

| Exit code | Meaning |
|---|---|
| 0 | `start`: `.started` is on disk. `settle`: it is at work. `stay`: `.end` is on disk |
| 2 | wrong call; nothing was touched |
| 3 | no answer from the child |
| 4 | halted: something called `HALT` lies in the folder, whatever it is, or it cannot be told; `start` and `stay` start nothing, `settle` still works |
| 5, 6 | the folder is not there; the clock, the lock or the boot number does not work |
| 16 + n | the answer n of `boxkeep_begin`, `boxkeep_settle` or, for `stay`, of the last turn (`boxkeep_rc`) |

**Any code but 0 means "look at the files", never "it did not start".** The caller may die before it hears the answer; the keeper goes on.

## Detaching

One `fork`. The child has a process group of its own, sets `SIGCHLD` and the signal mask back to normal, has `/dev/null` in
place of the caller's three streams and `/` as its folder, and closes every other descriptor but the pipe for its answer. Only then it begins.
It keeps the end of that pipe that its caller reads from too: so an answer to a caller that is gone is no `SIGPIPE`. It writes to no other pipe.

It also blanks the environment it was started with: a caller that marks its children there, to find and end them, does not find the keeper.
`stay` does this too, and sets the signals back. The program gets only the lines of its order.

**What stays of the caller:** its session, umask, nice value and resource limits. A limit of the size of files leaves a keeper that cannot write its
output and waits; a limit of processor time ends the keeper. A caller with such limits must lift them first.

A service manager that ends a whole control group ends the keeper too, whatever its process group is. Such a caller needs `stay` in a unit of its own.

## Waiting

Between two turns it waits in `poll` for the time the turn allows, for the streams that are open and have room in their buffer, and for the end of
the program or of the command `clear`. A stream at its end and a program that has ended are left out, so the keeper does not spin.

Before it begins it waits up to 2 s for the lock of the key, and looks for `HALT` again before each try. Whoever halts writes `HALT` first and the
stops afterwards: a `start` that was past its last look by then has its `.started` within moments.

## What the caller must do

- **After a restart of the machine nobody settles by itself:** call `settle` for each `.started` without an `.end`.

## What the order must do itself

- **A box that lives on without its client needs a wall limit of its own**, a little longer than that of the `.spec`, in the command that runs
  inside it. When the keeper is killed the client dies with it, but the box does not, and nobody may come back to settle it.
- A `clear` that never works, or a folder of the order that went away, keeps the lock held for ever, and nobody is told. A caller sees it as a held
  lock without an `.end` long after the wall limit.

## Tests

With real processes; the program is `/bin/sh` with a script of the test, and each order has a wall limit of 4 s.

| Test | Covers |
|---|---|
| `boxrun_life_test` | the caller and its group killed after the answer, and at 20 moments before it; a child that dies before its answer; the lock after the keeper was killed; a box with a limit of its own; a settled key; a keeper without its folder |
| `boxrun_call_test` | wrong calls, codes of refusals, `HALT` also while the lock is held, records that cannot be read, limits and times, what the keeper keeps of its caller, the environment, the boot number, a missing folder, the number of turns with closed and held streams and a full disk |

Not here: the caller's side, a service unit, containers, a list of all boxes.
