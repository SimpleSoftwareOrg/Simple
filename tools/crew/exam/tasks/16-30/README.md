# tools/crew/exam/tasks/16-30

Fifteen exam tasks about drivers, pages and tools. They are made from merged code.

Every task stands on the same commit of main, so one `gate` fits all. The agent gets the words of the task and the code without the tests. In a repair task the words say what goes wrong, but neither the cause nor the line. In every other task they say what is wanted, or where the rules stand.

| Task | Level | Kind |
|---|---|---|
| `16-repair-sign-of-life` | easy | repair a driver over a simulated port |
| `17-write-node-watch` | middle | a state machine for a driver |
| `18-write-lock-steps` | middle | a driver over a simulated port |
| `19-write-memory-figures` | hard | a driver over a simulated port |
| `20-repair-end-of-limit` | easy | repair a table of a driver |
| `21-add-wait-again` | easy | add a rule behind a page |
| `22-write-fifty-rows` | hard | a page with a long list |
| `23-repair-refused-page` | middle | a page that passes the check |
| `24-write-end-of-permits` | hard | a state machine for a driver |
| `25-write-joined-rows` | hard | rows of a page |
| `26-repair-reply-column` | easy | reading a table in Python |
| `27-repair-missing-lines` | middle | reading a table in Python |
| `28-repair-double-alarm` | middle | repair a tool in Python |
| `29-repair-lost-state` | hard | a fault that only shows after a restart |
| `30-repair-start-of-machine` | easy | a fault that only shows after a restart |

Each file says in `why` where its level comes from. An easy task has 10 minutes, a middle one 20, a hard one 30.

## Check

```
python3 -I -B tools/crew/exam/exam.py check REPOSITORY tools/crew/exam/tasks/16-30 CONFIG
```

CONFIG has a line `work FOLDER` and, for the tasks in C, a line `link gate PATH`: the folder `gate` as this repository pins it. The tests in C are compiled with `clang` alone, with its sanitizers for memory and undefined behaviour, and not with Buck2. Each task must say `real=1 empty=0`.

## Limits

- A test that the agent writes itself is not judged: the hidden test file or folder takes its place.
- Task `27-repair-missing-lines` runs six of the seven tests in `test_case_trail.py`; `test_the_layouts_have_the_sizes_the_catalog_asserts` already fails on the pinned commit.
- A task that changes gives another digest, and results with another digest are never compared. So a task here is not changed, only replaced by a new one with a new name.
- `18-write-lock-steps`, `24-write-end-of-permits` and `28-repair-double-alarm` add lines to a hidden test before it runs, because the test alone does not judge all that the words ask for.
- The commit is public. The box of the agent must keep it from reading the network and other copies of this repository.
