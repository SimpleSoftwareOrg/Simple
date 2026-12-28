# landing library catalog

The `landing` library catalog (`EV_SCOPE_LIBRARY`): everything that happens between "here is a change" and "it stands in
*latest* and in *good*". It defines no kind numbers. Every entry is external and consumed. *latest* is the newest landed state,
*good* the newest one whose whole software is proven.

Out of these records alone all state can be built again: the line, the seats, the debts, the door, and the order for the
branch with the same bytes.

| Index | Entry | Bytes | Content |
|---|---|---|---|
| 0 | `landing.brought` | 136 + text, at most 4,096 | a change arrives at the socket, or the machine wants to take one back |
| 1 | `landing.offered` | 144 + text, at most 4,096 | it has a number and a version, and is on its way |
| 2 | `landing.agreed` | 104 + text, at most 4,096 | a yes to exactly this commit |
| 3 | `landing.not_agreed` | 96 | a no |
| 4 | `landing.wished` | 48 | a person wants one first, one out, a stop, or the door open |
| 5 | `landing.answered` | 32 | the one line that goes back to the socket |
| 6 | `landing.joined` | 32 | the change has a seat in the line |
| 7 | `landing.put_first` | 32 | a wish for the front has come into effect |
| 8 | `landing.held` | 32 | it waits, for whom or for which yes; or it waits no more |
| 9 | `landing.left` | 160 + text, at most 2,816 | it goes back, with all that its author hears |
| 10 | `landing.fit_wanted` | 88 + 40 a row, at most 16 | order: put these changes on *latest*, or undo a landing |
| 11 | `landing.run_over` | 96 | the program of an order has ended, or it hangs |
| 12 | `landing.fitted` | 120 + text, at most 4,096 | one step of such an order: its tree, or why it does not fit |
| 13 | `landing.check_named` | 24 + text, at most 768 | a check gets a small number |
| 14 | `landing.asked` | 184 + text, at most 1,024 | a question for the build service |
| 15 | `landing.answer_came` | 152 | a file with an answer is there |
| 16 | `landing.listed` | 248 | which checks a tree requires |
| 17 | `landing.told` | 120 + 16 a red, at most 16 | the end of a question: green, red, or nothing |
| 18 | `landing.dropped` | 16 | nobody waits for this question any more |
| 19 | `landing.cleared` | 32 | this red does not count, and why |
| 20 | `landing.withdrawn` | 48 | an answer that was used no longer counts |
| 21 | `landing.machine_doubted` | 32 | a machine alone says red too often |
| 22 | `landing.opened` | 224 + 64 a row, at most 64 | the order for the branch |
| 23 | `landing.said` | 136 | what the program answered that moves or copies |
| 24 | `landing.landed` | 96 | *latest* stands on a new landing |
| 25 | `landing.moved_outside` | 88 | somebody else moved a branch, or it was read for the first time |
| 26 | `landing.marked` | 24 | a check is red in a line, or green again |
| 27 | `landing.owed` | 48 + text, at most 256 | a debt from an agreed break |
| 28 | `landing.good` | 128 | *good* has moved, or is doubted |
| 29 | `landing.door` | 56 | a reason that holds up landings begins or ends |
| 30 | `landing.copy_wanted` | 88 + text, at most 320 | order: copy this to that place |
| 31 | `landing.copied` | 64 + text, at most 64 | what came of it |
| 32 | `landing.task_wanted` | 88 + text, at most 768 | somebody has to look at this |

`src/landing_change_rows.c` holds entries 0 to 12, `src/landing_proof_rows.c` 13 to 21 and `src/landing_line_rows.c` 22 to 32.
`tests/landing_layout.txt` lists each field with offset, type and range.

## One writer for each record

`intake`, `hands` and `order` exist; `head`, `blame`, `good` and `copy` do not yet. `head` is the server of the landing order, `hands` runs
the programs; `intake`, `order`, `blame`, `good` and `copy` decide. Where two write one kind, a field says which one.

| Record | Writer |
|---|---|
| `brought` | `source` 1 `head`, 2 `good` |
| `offered`, `answered` | `intake`; `order` answers a stop and an open |
| `agreed` | `head`; with `role` 3 `good` |
| `not_agreed`, `wished`, `answer_came` | `head` |
| `joined`, `held` | `intake`; `order` a second `joined` that only sets `alone` |
| `put_first`, `landed`, `owed`, `door` | `order` |
| `left` | by `why`: 5 and 13 to 16 `order`; 2 `order` for a change that was tried alone, else `blame`; 3 and 6 `blame`; all others `intake` |
| `fit_wanted` | `intake` for one change, `order` for a stack and for commits, `good` with `what` 3 |
| `run_over`, `fitted`, `said` | `hands` |
| `asked` | by `why`: 1, 2 and 5 `order`, 3 and 6 `blame`, 4 `good` |
| `listed`, `told`, `check_named` | the writer of the question, for a repeat that of the first one; `told` with `verdict` 5 always `order` |
| `dropped` | by `why`: 2 `blame`, when its search is over; 1 and 3 `order` |
| `cleared` | by `why`: 1 `blame`, 2 and 3 `order` |
| `withdrawn`, `good` | `good` |
| `machine_doubted`, `marked` | `blame` |
| `opened` | by `line`: 1 `order`, 2 `good` |
| `moved_outside` | `head` at the start; later by `line`: 1 `order`, 2 `good` |
| `copy_wanted`, `copied` | `copy` |
| `task_wanted` | by `why`: 1 `blame`, 6 and 8 `copy`, 7 `order`, all others `good` |

**Fifteen go into other programs:** `offered`, `joined`, `left`, `held`, `opened`, `told`, `landed`, `good`, `door`, `asked`, `dropped`,
`put_first`, `check_named`, `said`, `task_wanted`. Their codes go to 255, because the reader may be older than the writer. **A reader
shows a code that it does not know as "not known", never as good, and keeps the record.** Most other codes have room to 8, 16 or 64.

## Meaning of the fields

Time, number and cause stand in the head of the record and are not repeated. 0 means "none" or "not known", unless said otherwise.

- **Numbers.** `change`, `version`, `seat`, `build`, `landing` and `check` count from 1. A seat is never used twice. With several
  projects in one log, `change`, `seat`, `build`, `attempt` and `check` count over all of them and `landing` for each project alone. So a record
  without `project` belongs to that of its change or its build; `run_over`, `said` and `fitted` lead there over their order.
  `wished` for a stop or to open names none and holds for all projects; the `door` that follows says which. An order that takes a landing back is known
  by `on_commit`, a copy by its commit. `project` is the number
  of the repository from the settings. It stands in each record that goes into other programs, so a reader of two landing orders can
  tell them apart. `person` is a number from the list of people.
- **Numbers of this log** stand alone: `brought`, `about` of `answered`, `wish`, `wanted`, `order`, `opened`. **Numbers of other logs** have
  three parts, `seq`, `cluster` and `epoch`, all set or none: `item` (piece of work), `run` (agent), `settled` (the proof of a decision), `act`.
- **An id of git** (`commit`, `tree`, `ahead`, `on_commit`, `from_*`, `to_*`) stands on the left with `id_bytes` 20 or 32, the rest is 0. `tree_kind`
  1 is a tree of git. All other digests are SHA-256.
- **A list** of folders or paths is each name with one zero byte behind it, which counts. The root folder is the empty name.
- **What is only counted or measured** (`try`, `place`, `more_paths`, counts of runs, `_ms`) stops at the largest value: "so many or more".
- **`answer_to`** is the connection that waits.
- **The word of a push** is stored as kind and number, never as text: `item-N`, `pr-N`, `push-N` (`landing_word_read`). No other word has a
  place here, so no name of a person can get in. `folders` in `brought` and `agreed` are typed by somebody: whoever passes them on
  takes only folders that are in the commit or in *latest*.
- **`class`** 1 is a repair of *latest*, 2 one for production. In `brought` and `offered` it is what the push says; in `agreed` and `joined`
  it counts.
- **`agreed.kind`**: 1 read, 2 these folders may break, 3 a protected file may change, 4 taken back by rule, 5 read after the landing.
  `role`: 1 a reader, 2 an owner, 3 the rule. `person` is for reading; the proof for an owner is `settled`.
- **`answered.result`**: 1 taken, 2 is so already, 3 refused, 4 taken and waits until the open landing is over. `why` 7 means: push again then. 13 means: this form has
  no such thing yet, whatever else is true.
- **`held.why`**: 1 it does not fit on the one before it, 2 a red before it, 3 a second reader, 4 an owner, 5 three trials in a row brought no
  answer for the first of the line or for a change without a seat, while trials of others did: a seat is lost, the others go on, and it
  joins again behind them as soon as a trial answers. 0 it waits no more.
- **`left.why`**: 1 withdrawn, 2 red, 3 red together with another one, 4 does not fit, 5 too slow, 6 unsteady since this change, 7 a new version,
  8 a reader said no, 9 refused by the program that moves the branch, 10 the piece of work was stopped, 11 the rule for taking back does not hold
  any more, 12 its commit is not here. 13 to 16 are not red either: this line cannot land it, so it goes the hosted way and waits for a
  person. 13 it changes a protected file, or nobody knows whether it does; 14 it cannot be proven here: a test that cannot run, a check that
  is missing, nothing required; 15 no usable answer three times; 16 the move did not come about: refused, or tried five times. Only 2 to 6
  cost a try.
- **`run_over`** with `how` 6 is no end: the program runs far longer than it may, and a person has to look. It comes once for a try; the end follows.
- **`fitted`**: one record for each step. `result` 6 means that the commit of the change is not here, 7 that the newest landed commit is not; the
  second is never the fault of the change. `built_on`, `layout` and `protected` 0 are "not known": then no machine takes the landing back.
- **`asked`**: `form` 1 is it green, 2 which checks are required, 3 is the hosted run of this commit green. `use` 1 for *latest*,
  2 for *good*, 3 one check. `ahead` is the tree it shall follow, by whose rules it is judged. `about` is the build whose red or silence is searched, `place` which tree of that build: 1 the tree
  ahead, n + 1 the stack up to step n. `landing` 0 stands only for the tree ahead of *good* when *good* has no landing yet. In
  `not_machines` bit N stands for machine N, 1 to 31. `question` is the digest of the text behind the record
  (`lib/fmt/landquestion`); for `form` 3 it is the id of the commit that would land, and there is no text.
- **`answer_came`**: `answer` is what the program printed: an answer of `lib/fmt/buildask`, for `form` 2 the two lists of `tree` and of `ahead`,
  one on each line. `what` 3 means that nothing readable came; without an output `answer` is empty then.
- **A repeat after a silence** (`why` 5) is a fresh question: `fresh` 1, the silent machine in `not_machines`, and so another `key`. With the
  same key it would join the build that is silent. `about` leads to the question before it. So the key alone does not show a repeat, `why`
  5 and `about` do. `fresh` 0 is allowed, too.
- **An `asked` has one end:** `told` with `late` 0, `listed`, or `dropped`. An answer after that is told with `late` 1 and ends nothing.
- **`told.verdict`**: 1 green, 2 red, 3 not proven, 4 machine fault, 5 no answer in time, 6 answer to another question, 7 made at a lower
  level than asked. `reds` counts all, `named` the rows. More `reds` than `named` clears nobody. `key` in a row is the number of the content on
  which this check depends.
- **`cleared.why`**: 1 unsteady, with the build that was green alone on the same tree; 2 owed by a landing; 3 this landing may break it.
- **`opened.attempt`** counts the orders over both lines, and `landed` names it again. **The number of a landing can come twice in `opened`**,
  when the first order was refused. The rows say what lands, also what each change takes back; for *good* there are none, its changes are
  those of the landings after `before`.
- **`said.result`**: 1 done, 2 was done, 3 refused, 4 not done, 5 somebody else moved it, 6 stop the line, 7 not reached, 8 not known. Only 1
  and 2 are a success; 8 leaves the landing open.
- **`good.state`** 2 is a doubt: wait, the place does not change. It stands in `good`, because other programs get no `withdrawn`.
- **`door.way`** is the door after this record: 1 open, 2 only repairs, 3 shut. `reason`: 1 another writer, 2 an old number, 3 no second copy, 4 a
  landed tree was not the proven one, 5 an answer was withdrawn, 6 stopped by a person, 7 *good* is too far behind, 8 just started, 9 the settings
  of this project have a gap, 10 the newest landed commit is not in our copy, 11 the trials of this project bring no answer. 10 and 11 also end without a person.
- **`copy_wanted.place`** is a word from the settings, never an address.
- **`task_wanted.reasons`** are bits, why a machine may not take a landing back: 1 too few reds with it, 2 too few greens without it, 4 the check was
  unsteady before, 8 it does not fit, 16 later work is built on it, 32 a permanent layout changes, 64 it is itself a taking back, 128 two were taken
  back today, 256 it was offered and went back, 512 a protected file changes.

`landing_codes.h` has a name for each number.

## What the catalog cannot check

`evcat` looks at each range alone. What two fields must say together stands in `landing_checks.h`, target `:checks`: `landing_sound` is true for a
record that a writer of today may write. A driver asks it before it pushes. A reader does not, because a code of tomorrow is not
sound for it. It also looks at what has no range: required digests, the length of ids, keys with three parts, and that each list ends
in its text.

What stands in another record it cannot see: whether `version` is the next one, whether `about` leads to a question for *good*, whether the
folders agreed to were named. That is for the folds.

## What is written on what

`evplan` refuses an application in which a kind can lead back to itself through handlers. This table holds for the modules that are here
and is a promise of those that come; `order` gets more rows with stacks, clearings and repairs. The number is the most in one call.
*Latest* and *good* are moved only at a tick, which keeps the largest step below 12 MB.

| On | Handler | Writes |
|---|---|---|
| `clock.tick` | `intake` | `joined` 4, `left` 4, `held` 4, `fit_wanted` 4, `clock.wake` 1 |
| `clock.tick` | `order` | the acts of two projects, one each: `opened`, `told`, `asked`, `fit_wanted`, `dropped`, `left`, `door`; `clock.wake` 1 |
| `clock.tick` | `blame` | `asked` 4, `clock.wake` 1 |
| `clock.tick` | `good` | `opened` 1, `asked` 1, `fit_wanted` 1, `clock.wake` 1 |
| `clock.tick` | `copy` | `copy_wanted` 4, `clock.wake` 1 |
| `rt.started` | `order` | `clock.wake` 1 |
| `rt.started` | `copy` | `copy_wanted` 4 |
| `io.blob_stored` | `hands` | `proc.start_wanted` 1 |
| `proc.exited`, `proc.killed`, `proc.timed_out`, `proc.unknown`, `proc.start_refused` | `hands` | `run_over` 1 |
| `brought` | `intake` | `left` 1, `offered` 1, `answered` 1 |
| `offered` | `intake` | `fit_wanted` 1, `clock.wake` 1 |
| `offered` | `good` | `agreed` 1 |
| `answered`, `left` | `good` | `task_wanted` 1 |
| `agreed` | `intake` | `answered` 1, `joined` 1, `held` 1 |
| `not_agreed` | `intake` | `answered` 1, `left` 1, `clock.wake` 1 |
| `wished` | `intake` | `answered` 1, `left` 1, `clock.wake` 1 |
| `wished` | `order` | `answered` 1, `door` 32, `clock.wake` 1 |
| `run_over` | `hands` | `fitted` 16, `said` 1 |
| `fitted` | `intake` | `joined` 1, `held` 1, `left` 1 |
| `fitted` | `good` | `brought` 1, `task_wanted` 1 |
| `said` | `intake` | `left` 16, `joined` 4, `held` 4 |
| `said` | `order` | `landed` 1, `door` 1, `clock.wake` 1 |
| `said` | `good` | `good` 1, `withdrawn` 1, `moved_outside` 1, `task_wanted` 1 |
| `said` | `copy` | `copied` 1 |
| `said` | `hands` | `proc.start_wanted` 1 |
| `offered`, `joined`, `held`, `left`, `fit_wanted`, `landed`, `moved_outside` | `order` | `clock.wake` 1 |
| `fitted` | `order` | `clock.wake` 1 |
| `left`, `door` | `intake` | `clock.wake` 1 |
| `landed` | `intake` | `joined` 4, `left` 4, `held` 4, `fit_wanted` 4 |
| `landed` | `good` | `asked` 1, `task_wanted` 2, `withdrawn` 1 |
| `landed`, `moved_outside`, `good` | `copy` | `copy_wanted` 4 |
| `moved_outside` | `good` | `asked` 1, `good` 1 |
| `answer_came` | `order` | `check_named` 16, `told` 1, `listed` 1, `asked` 1, `left` 1, `clock.wake` 1 |
| `answer_came` | another one whose question it is | `check_named` 16, `told` 1, `listed` 1 |
| `answer_came` | `good` | `withdrawn` 1 |
| `listed` | the one whose question it is | `asked` 1 |
| `told` | `blame` | `asked` 16, `dropped` 16, `cleared` 16, `left` 1, `marked` 16, `task_wanted` 16, `machine_doubted` 1 |
| `told` | `good` | `good` 1, `withdrawn` 1, `asked` 1, `clock.wake` 1 |
| `marked` | `good` | `fit_wanted` 1, `asked` 1, `clock.wake` 1, `task_wanted` 1 |
| `cleared` | `good` | `clock.wake` 1 |
| `owed` | `good` | `task_wanted` 1 |
| `withdrawn` | `order` | `door` 1 |
| `withdrawn` | `good` | `good` 1, `asked` 1 |
| `good` | `order` | `door` 2 |
| `copied` | `order` | `door` 2 |
| `copied` | `copy` | `task_wanted` 1 |
| `fit_wanted`, `copy_wanted` | `hands` | `io.blob_part` 1, `io.blob_close` 1 |
| `opened` | `hands` | `io.blob_part` 5, `io.blob_close` 1 |

While a landing is open there is no `joined`, `left`, `held` and `put_first`.

## The records of `landsim`

| `landsim` | Here |
|---|---|
| joined, left, held | `joined`, `left`, `held` |
| landing, landed | `opened`, `landed` |
| main moved | `moved_outside` |
| main red, main green | `marked` with `line` 1 |
| build started | `asked` with `form` 1 and `use` 1. The machine is known only at the end: `told.machine`, and one in each row |
| build ended, with `red_trees` | `told`, rows with `key` |
| red cleared | `cleared` |
| run asked, also on repairs | `asked` with `use` 3; `why` 6 on repairs |
| run answered, void | `told`; `verdict` 5 |
| landing refused, put first (facts of `landline`; `landsim` does not write them) | `said` with `result` 3 to 6, `put_first` |

Left out: the digest of 64 bits of the line, because `landline_digest` makes it again from the seats. **The number of the writer has no
record here**, it comes with `rt.writer`. Left out as well: texts of people, a sum of the counts of a search (they are folded from
`asked` and `told`), the text of the order for a build (it follows from the question), and releases, which have a catalog of their own.

## Size

One landing of one change, from the offer until *good* has moved, is 46 records and 9,184 bytes, heads included (48 bytes each).
An eighth of it is the text of two questions.

## Tests

| File | What it holds |
|---|---|
| `tests/landing_lock_test.c` | the lock file is the catalog |
| `tests/landing_rows_test.c` | each field stands where `tests/landing_layout.txt` says |
| `tests/landing_payload_test.c` | smallest and largest record; each range at its edges |
| `tests/landing_codes_test.c` | the numbers of the codes, and that they are those of the packages that judge |
| `tests/landing_checks_test.c` | `tests/landing_sound_lines.txt`: the rules of `:checks`: sound records, and beside each one changes that are not |
| `tests/landing_word_test.c` | the forms of a word |
| `tests/landing_checks_fuzz.c` | made-up bytes for the checks and for the words |
| `tests/landing_border_test.c` | a code of tomorrow is read; each entry that goes out has its `project`; the list of all texts; the size of one landing |
| `tests/landing_stories_test.c` | 22 stories, 1,348 records: each is sound, each entry is there |
| `tests/landing_fold_test.c` | a fold with `landline` and `landowed` holds what the stories say |
| `tests/landing_lost_test.c` | in five of the stories (481 records, 14 of the 38 orders) all state is thrown away after each record and folded again; the order has the same bytes |
| `tests/landing_reader_test.c` | what other programs know: the changes of a landing and of *good*, a doubt, the line |

The form of the order for the branch in `tests/landing_orders.txt` is one of the tests only; the real one has its own package. The expected
orders were made by another program from the same stories.
