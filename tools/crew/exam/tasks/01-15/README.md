# tools/crew/exam/tasks/01-15

Fifteen exam tasks about pure libraries and catalogs. They are made from merged code.

Every task stands on the same commit of main, so one `gate` fits all. The agent gets the words of the task and the code without the tests. In a repair task the words say what goes wrong, but neither the cause nor the line. In every other task they say what is wanted, or where the rules stand.

| Task | Level | Kind |
|---|---|---|
| `01-write-waiting-call` | easy | write from the README |
| `02-write-take-back` | easy | write from the README |
| `03-repair-one-cent` | easy | repair a fault |
| `04-extend-reasons` | easy | extend a list of numbers |
| `05-add-lead-rule` | easy | add a rule |
| `06-write-piece-judge` | middle | write from the README |
| `07-write-key-use` | middle | write from the README |
| `08-repair-lost-slots` | middle | repair a fault |
| `09-add-disk-brake` | middle | add a rule |
| `10-write-clock-catalog` | middle | write a catalog without changing its entries |
| `11-write-replay-folds` | hard | write the folds of a stored state |
| `12-write-check-choice` | hard | write from the README |
| `13-repair-clock-change` | hard | repair a fault |
| `14-write-alarm-ladder` | hard | write from the README |
| `15-add-account-checks` | hard | add a rule |

Each file says in `why` where its level comes from. An easy task has 10 minutes, a middle one 20, a hard one 30.

## Check

```
python3 -I -B tools/crew/exam/exam.py check REPOSITORY tools/crew/exam/tasks/01-15 CONFIG
```

CONFIG has a line `work FOLDER` and, for the tasks in C, a line `link gate PATH`: the folder `gate` as this repository pins it. The tests in C are compiled with `clang` alone, with its sanitizers for memory and undefined behaviour, and not with Buck2. Each task must say `real=1 empty=0`.

## Limits

- A test that the agent writes itself is not judged: its folder is hidden, and the hidden tests take its place.
- A task that changes gives another digest, and results with another digest are never compared. So a task here is not changed, only replaced by a new one with a new name.
- `04-extend-reasons` and `10-write-clock-catalog` also compare the lock that `tools/evlock.py` makes. An answer that this tool cannot read is wrong, also when it compiles.
- `11-write-replay-folds` runs the tests of the folds twice, each in new processes. After every fold a free row must be all zero, and both runs must give the same bytes. No whole log is played, and a value that a fold keeps outside of the state is not seen.
- `11-write-replay-folds` and `15-add-account-checks` add lines to a hidden test before it runs, because the test alone does not judge all that the words ask for.
- The commit is public. The box of the agent must keep it from reading the network and other copies of this repository.
- The hashes of the two entries of `10-write-clock-catalog` also stand in the locks of other catalogs. An agent can find them and compare its table with them.
