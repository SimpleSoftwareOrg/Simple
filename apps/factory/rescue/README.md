# apps/factory/rescue

For the day when the factory is dead and the releaser too: with only a login to the machine, a person starts a version that is kept there. It needs
bash, the program `starter` and the files on the disk. It asks neither the factory nor the releaser nor another machine.

```
factory-rescue FOLDER                 what runs, and which versions are kept, whole, pinned
factory-rescue FOLDER start WHICH     runs that version; no release comes in any more
factory-rescue FOLDER open            releases may come in again
factory-rescue FOLDER pin WHICH       from now on `pinned` means this version
```

`WHICH` is `pinned`, `before`, or the first 8 or more signs of a version. In a hurry: `factory-rescue FOLDER start pinned`.

| In `FOLDER` | Holds |
|---|---|
| `starter` | the program of `apps/factory/starter`; `app/` and `run` are its files |
| `begin` | one program that starts the starter with all its words; the service calls it too |
| `unit` | the name of the user's service (systemd); may be missing |
| `pinned` | the pinned version; whoever deletes old versions must leave it |

- `start` first looks whether the version can start: its file against its name, then the version itself (`look`, at most 60 s) for its parts. If
  not, nothing changes and the reason is printed.
- It then gives the order to the starter. A version that is held after a going back is let in again. When the starter goes back once more, the
  version is tried a second time, not a third.
- When no starter runs, the service is started; when that brings no starter up in 10 s, `begin` is started without it, and `rescue.log` gets its
  words. A starter that has given up, that hangs, or that runs the wanted version already (it may hang), is ended and started anew; but only when
  `begin` is there and `starter` works, so that nothing is ended that could not be started again.
- It ends with 0 only when this start of the version has said `ready` and its process lives, else with 2. It waits at most 420 s for `ready`; the
  look before and the end of an old starter can add 4 minutes.
- When the starter does not take the version (a damaged table), what ran before goes on, or the starter is started and brings up what it can. The
  exit is 2.
- The way for releases is closed (`freeze` of the starter) as soon as the starter has the order, and stays closed after a failed start too, so that
  nothing brings the bad version back. When that is not possible, it warns.

`tests/rescue_trial.sh STARTER` needs the built starter; `apps/factory/releaser/tests/rescue_test.c` runs it in parts.

Not here: a damaged `starter` (copy the program again), versions of another machine, the events (a version that cannot read them does not get ready).
