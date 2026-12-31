# checks.book: the events of the book of checks

The catalog of the subsystem `book` of the system `checks` (`systems/factory_checks`), scope 1: which checks there are, what they cost and catch, and
when one changed its state. No module is here yet, and no application links it. A field never changes, a range only grows, a new
entry comes at the end.

| Index | Entry | Bytes | Content | Written by | Read by |
|---|---|---|---|---|---|
| 0 | `book.known` | 80 + a name of 1 to 160 | this check exists on the main line | `book_ask` | `book_keep`, `book_ask` (a line that says nothing new becomes nothing); `book_view`, `checkbook`, `workctl checks` |
| 1 | `book.counted` | 32 + 88 a row, 1 to 700 | figures of checks, totals since the version began | `book_ask` | `book_keep`; `checkbook` (the expected time), `book_view`, the lake |
| 2 | `book.missed` | 72 | a check was left out and would have seen the fault | `book_ask` | `book_keep`; `book_view`, whoever works on the fault |
| 3 | `book.moved` | 144 | a check changes its state | `book_keep`; `book_ask` for a wish (`why` 7) | `book_keep`; `checkbook`, `book_view` |
| 4 | `book.noisy` | 48 | this check cries wolf | `book_keep` | `book_keep` (said once); the daily program, which makes a work item of it |
| 5 | `book.stage_set` | 24 | the stage of a project | `book_ask` | `book_keep`; `checkbook` (below `switch` nothing is drawn), `workctl checks` |
| 6 | `book.corner` | 16 + a path of 1 to 200 | the path of a corner | `book_ask` | `book_keep`; `book_view`, `workctl checks` |
| 7 | `book.gone` | 24 + 24 a row, 1 to 2,048 | checks that no longer stand in the list | `book_ask` | `book_keep`; `checkbook`, `book_view` |
| 8 | `book.handed` | 120 | a list lies in the store | `checkbook`, after it stored the list | `book_ask`; `workctl checks` (how old is what the book knows) |
| 9 | `book.part_taken` | 56 | these lines of it are next | `book_ask` | `book_ask`, which opens the list |
| 10 | `book.list_answered` | 64 | what became of the list | `book_ask` | `book_ask`, `book_keep`; `checkbook` |
| 11 | `book.looked` | 32 + 16 a row, 0 to 256 | the rule has looked at the figures | `book_keep` | `book_keep`; `workctl checks` (which checks wait) |
| 12 | `clock.tick` | 16 | of the library `clock` | the driver of the clock | `book_ask`, `book_keep` |
| 13 | `clock.wake` | 8 | of the library `clock` | `book_ask`, `book_keep` | the driver of the clock |

The writers and readers come later. `book_ask` takes the lists in, `book_keep` keeps the figures and states and asks the rule, `book_view` shows rows.
`checkbook` is the driver that hands lists in and writes the table for the builds. `workctl checks` is for people. The "lake" are the
stored lines of all runs.

## Rules for all entries

- Every entry of the book is external and consumed. Time, number and cause stand in the head of a record and are not repeated.
- **The number of a check** is `nameno_check` (`lib/fmt/nameno`) of `project:name`: the first 8 bytes of the SHA-256, smallest byte first. It is the number that a red in
  `buildwork.answered` has. `shop:check:structure` is `c0c3ef5d07bdccf6` as hex digits. 0 is refused, but no range can say that: `book_read.h` does. It does not fit
  into a number of JSON.
- **The version of a check** is made in the same way from the digest of what the check consists of. The version that counts is the one on the main line, and only `known` says which that is.
- **A corner** is a part of the tree, by the number in `corners.tsv` of its project. **Corner 1 is the whole tree in every project,** with the path `.`. A test has the corner of
  its package. Any other check has it when it looked at packages of exactly one corner; else it has corner 1. One run counts once and never in two corners.
- **`project`** is the number in the settings of the factory, given once and never again. 0 is refused.
- **`yes`** is the first 8 bytes of the id of a commit. It proves the owner's word only together with the agreement (`kind` 3) that the landing itself wrote for the same commit.
- **`run`, `person` and `fault`** are numbers of another log: for reading, never compared. A "who" that is not known counts as the least right.
- **Days** are days since 1970 in local time. No day is 0, so 0 is free for "there was none".
- **The clock can be wrong and be set back.** A stored time or day that is still to come holds nothing back, and no list is refused because of a day in its rows.
- **A list is a blob**, stored before the event that names it. Only a handler can open it, and only when the 32 bytes stand in the record it handles.
- **A free field** (`later*`, `instead`, `went_to`, `piece`, `pieces`, `why` of a row of `gone`) is a plain field with the range 0 to 0, never a reserved one: a range may grow, a role may not change.
- `lib/rt/evcat` checks each range alone. Rules over several fields are checked by `book_read.h`, see "The reader".

## States and moves

### States

| Number | State | On an edit |
|---|---|---|
| 1 | trial | it runs always and blocks nothing |
| 2 | always | it runs always |
| 3 | removed | it does not run; in stage 1 it runs always |
| 4 | drawn | it runs on `share` thousandths of the edits; below stage 4 it runs always |

A state that a reader does not know is `always`. A list can say 1 to 3 only: a check becomes `drawn` by the rule alone, so the range of `known.state` ends at 3.
`lib/ds/checkrule` has other numbers for two of them (3 drawn, 4 removed), and its reasons are not the numbers of `why`. Whoever joins the two turns them round, and never copies them.

### Moves

No other move exists: each `from` of a line with its `to_state`. `by_whom`: 1 the rule, 2 the list of the repository, 3 by hand. The words in brackets are the reasons
of `lib/ds/checkrule`, and R2 to R12 are its rules.

| `why` | `from` | `to_state` | `by_whom` | When |
|---|---|---|---|---|
| 1 it rarely says something (`QUIET`) | 2 | 4 | 1 | R4, one corner at a time. A wait of 1 s or more is `wait_ms` divided by `wait_timed`; with `wait_timed` 0 it does not hold |
| 2 it was missed (`MISSED`) | 4 | 2 | 1 | R6: `missed` with `how` 1 to 3 |
| 3 red before good (`RED_BEFORE_GOOD`) | 4 | 2 | 1 | R6: an engine of the class judge names it, or `missed` with `how` 4 |
| 4 red in a drawn run (`RED_DRAWN`) | 4 | 2 | 1 | R6: an answer of any other class names it |
| 5 the trial is good (`TRIAL_PASSED`) | 1 | 2 | 1 | R12; an unsteady red counts as a false alarm. The 30 days count from `began`: a trial that never ran is not good |
| 6 the list says so (`YES_AND_PROOF` with `to_state` 3) | 1, 2, 4 | 3 | 2 | R7: a protected file changed |
| 6 the list says so | 2, 3, 4 | 1 | 2 | the same |
| 6 the list says so | 1, 3 | 2 | 2 | the same. Never from 4, see `known` |
| 7 set back by hand | 4 | 2 | 3 | the wish `back` |
| 8 another version | 4 | 2 | 1 | the figures begin again, so nothing speaks for "seldom" any more. `checkrule` cannot see a version, so `book_keep` does it |
| 9 it is protected now (`PROTECTED`) | 4 | 2 | 1 | R2: the list gave it a group |
| 10 another share | 4 | 4 | 1 | the limits changed |
| 11 the share is refused (`SHARE_REFUSED`) | 4 | 2 | 1 | the limits name a share of 0 or over 1,000 |

Both tables stand in `states.tsv` too, for programs: `state`, number, name; and `move`, `why`, `from`, `to_state`, `by_whom`. `book_states_test` compares the file with this
README, with the ranges and with `book_move_allowed`.

## The fields

"max" is 2^63 - 1 for u64, else the largest value of the type; "any" is a field without a range. "refused" in the last column: by the range, or, where the range allows it, by `book_read.h`.
What the text says about `book_ask`, `book_keep` and the lists is the task of these modules. This catalog does not check it.

### 0 `book.known`: 80 + a name of 1 to 160 bytes

This check exists on the main line, and this is what the list says about it.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | its number | refused |
| 8 | `version` u64 | any | its version on the main line | not known: no figures are taken, so it runs always |
| 16 | `yes` u64 | any | first 8 bytes of what `yes_form` names | nobody was asked |
| 24 | `instead` u64 | 0 to 0 | later: which other check catches the same | not named |
| 32 | `proof` u8[32] | any | SHA-256 of the table of the proof | none |
| 64 | `project` u32 | 1 to max | the application's number of the project | refused |
| 68 | `name_bytes` u16 | 1 to 160, length of the text | the name behind it: `lib/ds/box:box_test`, or `check:structure` | refused |
| 70 | `group` u8 | 0 to 9 | 1 none, 2 security, 3 memory, 4 lost data, 5 secrets, 6 sandbox, 7 old logs, 8 way back, 9 incident | **not known, and that is protected** |
| 71 | `kind` u8 | 0 to 8 | 1 test, 2 stored cases of a random-input test, 3 random-input run, 4 lock test, 5 border test, 6 end-to-end test, 7 house rule, 8 check of the gate | not said |
| 72 | `state` u8 | 1 to 3 | what the list says: 1 trial, 2 always, 3 removed | refused |
| 73 | `yes_form` u8 | 0 to 1 | 1 `yes` is the id of the commit that brought the line. Later 2: the number of an answer of a person | no yes |
| 74 | `later_2` u16 | 0 to 0 | | |
| 76 | `later_4` u32 | 0 to 0 | | |

- `yes` is 0 exactly when `yes_form` is 0. `proof` stands only with `state` 3, and there both must stand. **The ranges cannot see this.** A reader that finds `state` 3 without them treats the check as `always`.
- **Only `group` 1 may ever run seldom.** Any other number, also one a reader does not know yet, is protected.
- `proof` has 32 bytes and not 8: two tables with the same first 8 bytes can be made on purpose, and only with 32 bytes can a handler open the table, once somebody has put it into the store. The daily program does that before it hands in the list.
- **A line is new when version, group, kind, state or name differ from what the book holds, and with `state` 3 also when `proof` differs.** Another `yes` alone is nothing new. Else a comma in the one line for all tests would write 4,326 records again.
- **Another proof for a check that is already removed writes a `known` with the new `yes`, and no `moved`:** the state stays. "Who allowed that, and with which proof" is answered by the newest `known`; the `moved` says what the decision was made from on its day. `book_view` shows the `known`.
- **The day of a `known`** (the time in its head) is kept with the check when the version is another one or the list now says another state. The 60 days of a trial count from it.
- **What it does to the state.** The first `known` sets it. A later one changes it only when the list says something else than the *list* said before **and the check is not in that state already**: then `book_keep` writes a `moved` with `why` 6. So a trial that the rule made `always` stays so, whether the list repeats "trial" or now says "always". And **a `drawn` check for which the list now says "always" stays `drawn`** until the figures say otherwise: the word in the list only catches up. Whoever wants it back at once hands in the wish `back` or gives it a group.
- When one `known` brings several reasons to move, the first of 6, 9, 8 is written, and only that one.
- **In stage 1 a removed check runs always** (R3: `checkrule` removes nothing while we only record). The records are written; from stage 2 on they hold.

### 1 `book.counted`: 32 + 88 a row, 1 to 700 bytes

Figures of checks. Each row holds **totals since this version of the check began**, so the same row twice changes nothing.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `handed` u64 | 1 to max | the list they come from; its digest stands there | refused |
| 8 | `project` u32 | 1 to max | | refused |
| 12 | `series` u32 | 1 to max | which count: it goes up when the lines were lost or the way of counting was repaired | refused |
| 16 | `first_day` u32 | 1 to max | first day with lines that are new in it | refused |
| 20 | `last_day` u32 | 1 to max | last day of them | refused |
| 24 | `rows` u16 | 1 to 700, number of rows | rows behind it | refused: an idle day has its `handed` and no `counted` |
| 26 | `part` u16 | 1 to max | which part of the list | refused |
| 28 | `parts` u16 | 1 to max | how many there are | refused |
| 30 | `later_2` u16 | 0 to 0 | | |

A row, 88 bytes:

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `version` u64 | any | | not known: the row is left out |
| 16 | `cpu_ms` u64 | 0 to max | processor time of the runs in `cpu_timed` | not measured: a measured run counts at least 1 |
| 24 | `wait_ms` u64 | 0 to max | time somebody waited for the runs in `wait_timed` | not measured, as above |
| 32 | `runs` u32 | 0 to max | runs that ended red or green | none, and then nothing can be said |
| 36 | `reds` u32 | 0 to max | causes, not runs: the same finding five times in one run is one | never red |
| 40 | `catches` u32 | 0 to max | of these: the product was repaired | none |
| 44 | `false_alarms` u32 | 0 to max | the test, the check or an exception was changed | none |
| 48 | `unsteady` u32 | 0 to max | green later, and nothing was changed | none |
| 52 | `given_up` u32 | 0 to max | nobody went on | none |
| 56 | `left_out` u32 | 0 to max | times it was not picked | always picked |
| 60 | `not_run` u32 | 0 to max | the machine failed or it did not build. No run | none |
| 64 | `wait_timed` u32 | 0 to max | runs whose **waiting** time is known | none is known |
| 68 | `cpu_timed` u32 | 0 to max | runs whose **processor** time is known | none is known |
| 72 | `began` u32 | 0 to max | day of the first run of this version, the smallest one | it never ran |
| 76 | `last` u32 | 0 to max | day of its last run, the largest one | it never ran |
| 80 | `corner` u16 | 1 to max | 1 the whole tree | refused; a run whose corner is not known counts in 1 |
| 82 | `later_2` u16 | 0 to 0 | | |
| 84 | `later_4` u32 | 0 to 0 | | |

- **Which runs count: those on an edit and those after the landing,** in every field of the row. Runs before good have no figures here; whoever wants them later has `later_4`. **A trial of old code never counts, in no field** (`checkproof` removed on 31 December 2026, last in 63113b7d2): else 300 good old versions in one evening would make a new check rare that hardly ever saw an edit. The place of a run stands in the lines of the runs.
- **One question runs a check once,** also when a test ran in the release and in the sanitizer build: the times are added, and one red mode makes it red.
- `catches` + `false_alarms` + `unsteady` + `given_up` is at most `reds`; the rest is still open. "Reds with a known end" (R12, `noisy`) are the first three together.
- **Neither count is `runs`, and they are not the same.** Each time may be missing in the line of a run: the waiting time of a test comes from who started it, its processor time is often not known. With one count for both, either the average is too small, or no test ever waits "1 second or more" and none becomes rare. Each count is 0 exactly when its time is 0, is at most `runs`, and a time is at least its count.
- **A check that never ran** (`runs` 0) has a row all the same: `not_run` or `left_out` say why. `began` and `last` are 0 exactly when `runs` is 0. Then R4 and R12 do not hold, however many days are over.
- **Only rows of the version on the main line count.** Rows of another version, or of a check the book does not know, change nothing and are counted in `list_answered.left_out`. When the change lands, the next totals hold the edits from before the landing too. So the daily program hands in figures only after the list of checks was answered, and `counts` prints only rows whose version stands in that list; else `--taken` would keep a row that the book left out.
- **After another version, and after a higher `series`, "300 new runs" count from the first totals that the book sees.** The book forgets at how many runs an old version was last set back; when a change of a test is taken back, its old totals would else make it rare at once, right after a slip. The first version the book ever sees of a check counts from 0. A higher `series` may bring smaller totals, a lower one is refused.
- **Only five fields cannot get smaller in the same series: `runs`, `wait_ms`, `cpu_ms`, `wait_timed`, `cpu_timed`.** They show that lines were lost. The reds and their four ends may move: the file of a day that comes late can turn a false alarm into a catch, an open red into one with an end, or two reds into one, because the check was red in between. `began` may move back in the same way. One such row would otherwise refuse the figures of all checks, each day again.
- The rows stand in the order of the list (see `handed`).
- 744 rows of 88 bytes are the most that fit into one event of 65,536 bytes. 700 leave a little air.

### 2 `book.missed`: 72 bytes

A check was left out, and it would have seen the fault.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `version` u64 | any | the version that was red | not known |
| 16 | `fault` u64 | 0 to max | number of `fault.opened` **in the log of the factory**, not in this one | none is named |
| 24 | `tree` u8[32] | any | the tree on which it was **red**, not the one where it was left out; left in the field, the rest 0 | refused by `book_ask` |
| 56 | `project` u32 | 1 to max | | refused |
| 60 | `day` u32 | 0 to max | the day it was red. The head has only the day we heard of it | not known |
| 64 | `corner` u16 | 0 to max | 1 the whole tree | not known; it comes back everywhere anyway |
| 66 | `how` u8 | 1 to 4 | 1 red later although left out, 2 found by a run on an old tree, 3 a person says so, 4 red before good and not among the names of the answer | refused |
| 67 | `tree_form` u8 | 1 to 3 | what `tree` is, numbers as in `stepbox.wanted`: 1 a tree of git with 20 bytes, 2 one with 32, 3 the digest of `treerows` | refused |
| 68 | `later_4` u32 | 0 to 0 | | |

- **`how` 4 is no slip.** When a build has more reds than the answer can name (64 today), nobody knows here whether the check was left out. It brings a drawn check back, and is never counted as missed.
- **A slip once for each check and tree.** The same slip comes from `checklines` at once and from a lake check later (`tools/lake/checks` removed on 31 December 2026, last in 63113b7d2). Both must name the red tree, else it counts twice.
- **`how` 1 to 3 after a `how` 4 for the same pair is new,** gets its record and counts as missed: only now is it known that the check had been left out. The other way round, 4 after 1 to 3, says less than the book knows, and is left out. So is a repeat of the same sort.
- So the book remembers two lists: the last 1,024 pairs that were slips, and the last 1,024 with `how` 4. Two and not one with a mark: a broken header brings hundreds of the second sort at once and must not push a slip out, which would then count twice.
- One list names a pair once. A program that knows both reasons prints 1.
- A slip of an older version, or one that is weeks old, brings the check back too: more, never less.
- A check that nobody knows gets no record; the line counts as left out. An unknown check runs always.

### 3 `book.moved`: 144 bytes

A check changes its state, with everything the decision was made from.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `version` u64 | any | the version on the main line then | not known |
| 16 | `proof` u8[32] | any | with `to_state` 3: as in `known` | none |
| 48 | `yes` u64 | any | with `why` 6: as in `known` | no yes of a person |
| 56 | `run` u64 | 0 to max | with `by_whom` 3: the agent's run, a number of the crew's log | no agent, or not known |
| 64 | `cpu_ms` u64 | 0 to max | the figures as they stood; for corner 0 the sum of all corners | not measured |
| 72 | `wait_ms` u64 | 0 to max | **R4 decides by this one** | not measured |
| 80 | `wait_timed` u32 | 0 to max | runs behind `wait_ms`: R4 asks for the average | none is known |
| 84 | `cpu_timed` u32 | 0 to max | runs behind `cpu_ms` | none is known |
| 88 | `runs` u32 | 0 to max | | none |
| 92 | `reds` u32 | 0 to max | | none |
| 96 | `catches` u32 | 0 to max | | none |
| 100 | `false_alarms` u32 | 0 to max | R12 decides by it | none |
| 104 | `unsteady` u32 | 0 to max | | none |
| 108 | `misses` u32 | 0 to max | slips of this check up to now, all versions | none |
| 112 | `began` u32 | 0 to max | day of the first run of the version, the smallest one that is not 0 | it never ran, or no figures yet |
| 116 | `most` u32 | 0 to 1,000,000 | upper limit of the chance of a catch in the next run, in millionths (`checkfigures_most`) | **not known**, exactly with 0 runs; never "no chance" |
| 120 | `project` u32 | 1 to max | | refused |
| 124 | `person` u32 | 0 to max | with `by_whom` 3: who; for an agent, for whom it works | no person, or not known |
| 128 | `corner` u16 | 0 to max | where | **every corner** |
| 130 | `share` u16 | 0 to 1,000 | thousandths of the edits on which it runs from now on | with `to_state` 3 only |
| 132 | `rule` u16 | 0 to max | number of the rule and its limits (`checkrule`) | not decided by the rule |
| 134 | `from` u8 | 1 to 4 | 1 trial, 2 always, 3 removed, 4 drawn; for corner 0: 4 when it was drawn anywhere | refused |
| 135 | `to_state` u8 | 1 to 4 | the same numbers | refused |
| 136 | `why` u8 | 1 to 11 | table below | refused |
| 137 | `by_whom` u8 | 1 to 3 | 1 the rule, 2 the list of the repository, 3 by hand | refused |
| 138 | `yes_form` u8 | 0 to 1 | as in `known` | no yes |
| 139 | `later_1` u8 | 0 to 0 | | |
| 140 | `later_4` u32 | 0 to 0 | | |

Which `from`, `to_state` and `by_whom` go with a `why` stands under "Moves".

- **A red brings only a `drawn` check back; for one that is `always` it moves nothing.** It was made rare because it never says anything; when it does, it is worth its time again. An answer counts only with `made` 1, and not with `why` 6. With any other `made` its runs have records of their own or were none, also with one that this program does not know; and with `why` 6 the line was made red on purpose. `status` 4 (does not build) is no red. Every other status and class counts, also one that this program does not know. A check with two rows in one answer moves once. At most 64 rows are read; the reds behind them come as `missed`.
- `share` is 1,000 with `to_state` 1 and 2, 0 with 3, and 1 to 1,000 with 4. A share of 0 for `drawn` would be "removed" without a yes.
- `to_state` 3 needs `yes` and `proof`, both equal to those of the `known` that the book holds at that moment. A record that lacks them changes nothing and is counted.
- **Coming back is one record with corner 0,** not one for each corner. Going to `drawn` names its corner.
- The same move twice changes nothing: two slips of one check in one step write two, because the second handler still sees `drawn`.
- **After a return from `drawn` or `removed` the check needs 300 new runs,** and its looks count from there. After a good trial it does not.
- With `why` 2 the slip itself is in `misses`. With `why` 8 the figures are those of the new version, so 0.
- **`stage` is the main switch.** As long as the stage of the project is not 4, a drawn check runs always, without a record. When it is 4 again the old states hold.
- **`why` 10 and 11 are written in the walk of `looked`,** when it comes to a drawn check whose `share` is not the one of the limits: 10 with the corner of that place, 11 once for the check with corner 0. Both count in `looked.moved`. So new limits work with the next figures and not at the start of the new program.
- `rule` goes up with every change of the rule or of a limit. Without it nobody can say in a year under which numbers a check became rare. An old state never changes because the rule changed.

### 4 `book.noisy`: 48 bytes

This check cries wolf. Somebody should repair it.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `version` u64 | any | with `check` the cause key of the work item | not known |
| 16 | `project` u32 | 1 to max | | refused |
| 20 | `runs` u32 | 0 to max | over all corners | none |
| 24 | `reds` u32 | 0 to max | | none |
| 28 | `ended` u32 | 0 to max | reds with a known end | none |
| 32 | `false_alarms` u32 | 0 to max | | none |
| 36 | `unsteady` u32 | 0 to max | | none |
| 40 | `corner` u16 | 0 to max | where most of them were, 1 the whole tree | no corner stands out |
| 42 | `why` u8 | 1 to 3 | 1 mostly false alarms, 2 mostly unsteady, 3 a trial that is not good after 60 days | refused |
| 43 | `later_1` u8 | 0 to 0 | | |
| 44 | `later_4` u32 | 0 to 0 | | |

- 1 and 2: at least 30 in `ended`, and `false_alarms` + `unsteady` over one in ten of `ended`. The repair differs: a false alarm is a wrong rule, an unsteady one a test that depends on time or order.
- 3 is the answer "stay, look at it" of `checkrule`, which reached nobody until now. The 60 days count from the day of the `known` that brought this version or made it a trial, **whether it ran or not**; `checkrule` counts from the first run, so `book_keep` looks at this itself. With `runs` 0 it never ran: it did not build, or the budget never had room for it (`counted.not_run`, `left_out`).
- **Once for each check and version,** from stage 2 on; 1 and 2 go before 3. After a repair the version is another one, and it may be said again.

### 5 `book.stage_set`: 24 bytes

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `yes` u64 | any | as in `known` | refused by `book_ask` |
| 8 | `project` u32 | 1 to max | each project has its own stage | refused |
| 12 | `day` u32 | 1 to max | the day it began, from `stage.tsv`; never a day to come | refused |
| 16 | `stage` u8 | 1 to 4 | 1 record, 2 repair, 3 add, 4 switch | refused |
| 17 | `yes_form` u8 | 1 to 1 | as in `known` | refused |
| 18 | `later_2` u16 | 0 to 0 | | |
| 20 | `later_4` u32 | 0 to 0 | | |

- A project without this record is in stage 1. A new product never starts with rare checks.
- **It comes in a list of its own (`handed.what` 5),** one line. So the main switch works while the list of checks is refused, open for nine ticks or longer than a blob; and a stage that is not allowed does not hold back the checks.
- Up: one step at a time, and out of 1 only after 30 days (R3, `checkrule_stage_may_follow`). A step that the book never saw cannot be left out: `stage.tsv` must name it once more. Down: any step, at once; that is not asked of `checkrule`. **The first record of a project takes any stage:** a new log can begin in the middle, and the yes stands in the file.

### 6 `book.corner`: 16 + a path of 1 to 200 bytes

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `project` u32 | 1 to max | | refused |
| 4 | `corner` u16 | 1 to max | its number in `corners.tsv` of this project | refused; 0 is "every corner" elsewhere |
| 6 | `path_bytes` u16 | 1 to 200, length of the text | the path behind it | refused |
| 8 | `later_8` u64 | 0 to 0 | | |

- **Number 1 is `.`, the whole tree,** in every project, and no other number has this path. Else reason 10.
- A number has one path for ever, so each comes once. Another path for an old number refuses the whole list (reason 10). A corner whose folder is gone stays in the file: old figures name it.
- **A list without a line for a corner is not refused, also without corner 1,** and neither is a row or a slip in a corner that the book does not know: `book_view` then shows the number alone. Figures must not wait for a name.

### 7 `book.gone`: 24 + 24 a row, 1 to 2,048 bytes

These checks no longer stand in the list of the main line.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `handed` u64 | 1 to max | the list in which they are missing | refused |
| 8 | `yes` u64 | any | the commit that brought the line "so many may go" | it needed none |
| 16 | `project` u32 | 1 to max | | refused |
| 20 | `rows` u16 | 1 to 2,048, number of rows | | refused |
| 22 | `yes_form` u8 | 0 to 1 | as in `known` | it needed none |
| 23 | `later_1` u8 | 0 to 0 | | |

A row, 24 bytes:

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `went_to` u64 | 0 to 0 | later: the check that takes its place | not said |
| 16 | `why` u8 | 0 to 0 | later: moved, replaced, feature gone (`lib/ds/testsgone`) | not said |
| 17 | `later` u8[7] | 0 to 0 | | |

- **Gone is not removed.** Removed: the owner said so, with a proof, and the line stands in the list. Gone: the test was renamed or deleted; that every vanished test is explained is asked before the landing (R16), not here.
- Name, state and figures leave the tables. When the rule was in the middle of a walk, it begins it again, because the rows may stand at other places now. When the check comes back, a new `known` begins again; the next totals bring its figures.
- Only a whole list can say it: its digest and its number of lines must fit.
- **When too many would go, the list is refused (reason 5):** then more likely the program that writes the list is broken. Too many is more than 20 **and** more than one in ten of the checks that the book holds for the project. A renamed check in a project with five is no reason to stop.
- **A person can allow more.** One line in the protected file `gone.tsv` says how many may go and on which day it was written; `known.sh list` prints it with the id of its commit. It counts for 14 days from that day, so a forgotten line does not open the door for ever. `gone` then carries that commit as `yes`; it stands there only when the number was needed. A line that is not used changes nothing.
- **Every `gone` of one list carries the same `yes`.** Whether the number is needed is decided once, for the whole list: a later part counts the checks that this list has already taken out as well.
- **Two cases no line allows,** both reason 5: a list without a single check while the book holds some, and more than 2,048 gone between the first and the last line of one part, which would not fit one record. The numbers are digests, so the gone ones lie evenly between the lines: with 64 lines in a part it needs a project that loses about 97 of 100 checks at once.

### 8 `book.handed`: 120 bytes

A list lies in the store. The only way into the book, and the only entry that comes from outside this system besides `buildwork.answered` and the clock.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `list` u8[32] | any | digest of the text, a blob | refused; an empty text has a digest |
| 32 | `commit` u8[32] | any | with `what` 1 and 5: the version of the main line it was read from, left in the field | another list |
| 64 | `bytes` u64 | 0 to max | length of the text | empty |
| 72 | `made_us` u64 | 1 to max | when the program began to read, in the unit of the head | refused |
| 80 | `run` u64 | 0 to max | with `what` 4: the agent's run, a number of the crew's log | no agent, or not known |
| 88 | `lines` u32 | 0 to 65,535 | lines of the text | nothing new, "I looked"; for a list of checks: refused, reason 5 |
| 92 | `project` u32 | 1 to max | | refused |
| 96 | `person` u32 | 0 to max | with `what` 4: who; for an agent, for whom it works | a program |
| 100 | `series` u32 | 0 to max | with `what` 2, as in `counted` | another list |
| 104 | `first_day` u32 | 0 to max | with `what` 2, as in `counted` | another list |
| 108 | `last_day` u32 | 0 to max | with `what` 2 | another list |
| 112 | `what` u8 | 1 to 5 | 1 checks and corners; 2 figures; 3 slips; 4 back to `always`; 5 the stage | refused |
| 113 | `commit_form` u8 | 0 to 2 | 1 git with 20 bytes, 2 git with 32 | no commit |
| 114 | `piece` u16 | 0 to 0 | later: which text of a list of checks that needs several | the list is one text |
| 116 | `pieces` u16 | 0 to 0 | later: how many | as above |
| 118 | `later_2` u16 | 0 to 0 | | |

- **A text has at most 1 MiB**, the largest blob of the store. Lines of about 140 bytes give room for some 7,400 checks; in December 2026 there are 4,326. Figures that need more go in as several lists one after another, because each row stands alone. A list of checks cannot be cut like that: only the whole one says what is gone. For that day `piece` and `pieces` are there. Until then the driver refuses a longer text and says so; it never cuts it.
- The five sorts are the four requests, `checks.known`, `checks.counts`, `checks.missed`, `checks.move`, and the line of `stage.tsv`. **No sort can make a check rarer, remove it or change the stage** other than by the list of the main line.
- **One bad line takes nothing:** the handler of `handed` reads the whole text before it writes the first `part_taken`.
- **The order of the lines,** else reason 4. **By the number of the check, compared as a number and not by its hex digits:** the smallest byte comes first, so the two orders differ (`shop:lib/fmt/line:line_fuzz` is `f03389ac3b2b365a` as hex digits, `shop:lib/ds/box:box_test` is `33d164c362dd4a75`, and with the one above they stand as line, box, structure). Then by corner. So one walk finds what is gone, and a slip cannot stand twice in one step, where the handler would not see the first one.

| List | Lines, each one once |
|---|---|
| checks | the corners by number; then the line "so many may go", if there is one; then the checks |
| figures | check, corner, version |
| slips | check, then the 32 bytes of the tree from the first one on |
| `back` | check |

- **For each project and sort one list is open at a time;** a second one hears reason 7. Records made from a list name `project`, and that is enough to find it.
- **An empty list of figures or slips, or an empty wish,** is answered at once with `result` 1 and `taken` 0; an empty list of figures right after another empty one with 2. It asks for no `looked`: nothing is new.
- **"The same as the last one" is only for checks, figures and the stage.** Slips and wishes are read each time: whoever wants the same check back a second time, months later, sends the same text again.
- A list of checks, figures or the stage hears reason 6 when its `made_us` is older than that of the last list of its sort that was **taken or the same** (`result` 1 or 2). "The same" renews the time: it says that at this later moment the book was right. Else a slow program would bring back the state of yesterday.
- **After a list of checks that ended with reason 8 behind its first part, nothing is "the same":** half of it is in the book, so the list before it must be read again when it comes back. New checks of that half are then gone like any others, and many of them need the line "so many may go".
- **A `made_us` later than the time in the head of the `handed` is refused, reason 13.** This is the one place where a time to come refuses something: a list can be handed in again, and one from the future would block all after it. When the clock of the whole machine was ahead, both were wrong together; so once it is right again, a last list whose time is still to come is no bar for reason 6. When the head has no time, reason 13 is not looked at and reason 6 compares only the two `made_us`.

### 9 `book.part_taken`: 56 bytes

These lines are next. It exists because only the handler of a record that names the digest can open the text, and because 64 records of a kind are the most for one event.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `list` u8[32] | any | the text to open | refused |
| 32 | `handed` u64 | 1 to max | | refused |
| 40 | `first` u32 | 1 to max | first line, from 1 | refused |
| 44 | `lines` u32 | 1 to 700 | 700 for figures, else 64; the last part has the rest | refused |
| 48 | `part` u16 | 1 to max | from 1, without a gap | refused |
| 50 | `parts` u16 | 1 to max | | refused |
| 52 | `what` u8 | 1 to 5 | as in `handed` | refused |
| 53 | `later` u8[3] | 0 to 0 | | |

### 10 `book.list_answered`: 64 bytes

What became of the list. Each `handed` gets one that counts, the first; only with reason 8 a second one can follow in the same step, and it changes nothing.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `list` u8[32] | any | by this the driver finds its list again: it hears no number when it hands one in | refused |
| 32 | `handed` u64 | 1 to max | | refused |
| 40 | `lines` u32 | 0 to 65,535 | as in `handed` | it was empty |
| 44 | `taken` u32 | 0 to max | lines that became a record or a row that counts | nothing was new |
| 48 | `left_out` u32 | 0 to max | figures: another version, or not known. Slips: known already, or an unknown check. `back`: it was not drawn. Checks and stage: always 0 | none |
| 52 | `bad_line` u32 | 0 to 65,535 | the line that is wrong, from 1 | no single line is |
| 56 | `gone` u32 | 0 to max | checks that are gone | none |
| 60 | `what` u8 | 1 to 5 | as in `handed` | refused |
| 61 | `result` u8 | 1 to 3 | 1 taken, 2 the same as the last one, 3 refused | refused |
| 62 | `reason` u8 | 0 to 13 | below | not refused |
| 63 | `later_1` u8 | 0 to 0 | | |

`reason`: 1 a line cannot be read, 2 removed without yes or proof, 3 smaller runs or times in the same series (five fields, see `counted`), 4 not sorted or twice, 5 too many would be gone, 6 older than the last one, 7 another one is open, 8 the text is missing or has another length or number of lines, 9 a project that this program does not have, 10 a corner with another path, 11 the stage is not allowed (see `stage_set`), 12 a lower series, 13 `made_us` is still to come. 1 to 4 and 10 name their line. `workctl checks` shows a refusal with its reason and since when.

- For slips and `back`, `taken` and `left_out` together are `lines`. For figures too, counted in rows. For checks and the stage, lines that say nothing new are in neither, and so is the line "so many may go".
- **A refusal has 0 in `taken`, `left_out` and `gone`, except reason 8 behind the first part:** there `taken` and `gone` say what the steps before brought. `left_out` stays 0: the handler cannot tell a line that was left out from one that another part of this step has just read.
- **It is written at the next tick after the last part.** The handler of the last part cannot see what the parts before it wrote in the same step. Only a refusal, "the same", an empty list and a text that is gone are answered at once.
- `counts --taken` keeps the totals only after `result` 1 or 2.

### 11 `book.looked`: 32 + 16 a row, 0 to 256 bytes

The rule has looked at the figures of the day.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `list` u64 | 1 to max | the newest list of figures with `result` 1 and at least one line that was closed before this step, by its `handed` | refused: without one there is nothing to look at |
| 8 | `day` u32 | 1 to max | | refused |
| 12 | `next` u32 | 0 to max | the place in the walk where the next tick goes on | finished |
| 16 | `looked` u32 | 0 to max | places looked at in this step | the book is empty |
| 20 | `moved` u16 | 0 to max | moves in this step | none |
| 22 | `noisy` u16 | 0 to max | `noisy` in this step | none |
| 24 | `held` u16 | 0 to 256, number of rows | rows behind it | none is held |
| 26 | `rule` u16 | 1 to max | as in `moved` | refused |
| 28 | `later_4` u32 | 0 to 0 | | |

A row, 16 bytes: this check could be drawn in this corner, but two were already drawn this week.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `check` u64 | any | | refused |
| 8 | `corner` u16 | 1 to max | | refused |
| 10 | `later_2` u16 | 0 to 0 | | |
| 12 | `later_4` u32 | 0 to 0 | | |

- **Without it the book would look at 32,768 rows on each tick.** "Stay" leaves no other record, and what leaves none is forgotten at the next start.
- **The rows say whose look is still open.** R4 asks only when the runs pass 300, 600, 1,200. The fold of `looked` notes for each place of this step the runs at which it was asked, and **leaves the old number for a held row**. So a held check is asked again with the next figures, and one to which the rule said "stay" only at the next of these numbers. A count alone could not tell the two apart, and running the rule again inside the fold would change old states with every new rule. `checkrule` gets this number as `asked_runs` and needs no change.
- **A `looked` and the answer to newer figures can stand in one step:** F1 waits for its look, and the same tick closes F2. The fold compares `looked.list` with the newest closed list. Only when they are the same does `next` move or end the walk; else the walk begins at the next tick, for F2. And it finds the places of this step from `next` and `looked` of the record (the first one is `next` less `looked`, or the end less `looked` when `next` is 0), not from its own mark, which the `list_answered` before it has already set back.
- **Below stage 4 the walk notes the runs all the same.** A check that has 1,300 runs on the day of the switch is asked again at 2,400. So the switch makes nothing rare in a rush.
- **The walk:** the rows of figures in the order in which they came, those of the present version; then every trial that has no row, else nobody would hear of it after 60 days. Whoever comes first gets the free place of the week; a drawn check leaves the queue, so each one has its turn.
- A step ends before the 65th `moved` or `noisy` and before the 257th held row; `next` is then the place that was not looked at. A newer list that is closed meanwhile begins the walk again; a place that was asked has no open look any more, so nothing is said twice. 500 held rows are 8 KB a day.

## People

Names of checks and paths of folders are read out of the repository; nobody's words are in them, so nothing is sealed. A name of a test must not hold a
person's name. Who asked for a wish stands as `person` and `run` in `handed` and `moved`: only numbers, the name lies elsewhere under its own key. `project` stands in every entry except
`part_taken` and `list_answered`, which name a list by `handed`, and `looked`, which is about all projects.

## Silence and repeats

| Silence | Means |
|---|---|
| No `known` for a check | It runs always, is protected and has no figures |
| No `handed` with `what` 1 for a day | The program did not run. The book holds what it had; `workctl checks` says how old it is |
| `handed` with 0 lines or the same digest | It ran, and nothing is new. Only a list of checks with 0 lines is refused |
| No figures for days | Nothing becomes rarer. Slips and reds before good still bring checks back |
| No `stage_set` | Stage 1 |
| No `looked` after new figures | The next tick does it, also after a restart |
| No `list_answered` | The list is open and goes on at the next tick. The driver must not hand in another one of the same sort |

| Repeat or restart | What holds |
|---|---|
| The same list again | `result` 2, no part, no record; slips and wishes are read again, and what is known is left out |
| The same totals again | They change nothing |
| The same slip again | Left out: same check and tree. After a `how` 4 it is new, once |
| A list that is refused each day | The figures and states stay as they are, slips and the stage still come in. `workctl checks` must show the reason and since when |
| The same `moved` or `noisy` | The second one changes nothing |
| A stop in the middle of a list | The parts are in the log; the next tick writes the next ones |
| A stop between storing the text and `handed` | The driver hands it in again; the text is in the store already |
| A text that is no longer in the store | Reason 8. What the first parts brought stays, the list of the next day brings the rest |
| A stop after `moved`, before the table of states is written | `checkbook` writes the table from the state at every start |

## What is written on what

`lib/rt/evplan` refuses an application in which a kind can lead back to itself, and counts the largest step. So this table is a promise of the modules, and
the plan of the application is the test for it; no test here holds it. What may lead back is written only at `clock.tick`. The number is the most for one event.

| On | Handler | Writes |
|---|---|---|
| `handed` | `book_ask` | `part_taken` 8, `list_answered` 1, `clock.wake` 1 |
| `part_taken` | `book_ask` | `known` 64, `corner` 64, `stage_set` 1, `gone` 1, `counted` 1, `missed` 64, `moved` 64, `list_answered` 1 |
| `clock.tick` | `book_ask` | `part_taken` 8, `list_answered` 8, `clock.wake` 1 |
| `known` | `book_keep` | `moved` 1 |
| `missed` | `book_keep` | `moved` 1 |
| `buildwork.answered` | `book_keep` | `moved` 64 |
| `list_answered` | `book_keep` | `clock.wake` 1 |
| `clock.tick` | `book_keep` | `moved` 64, `noisy` 64, `looked` 1, `clock.wake` 1 |
| `rt.started` | `book_ask` | `clock.wake` 1 |

The rule decides on the tick and not on `counted`: a handler sees the state as of the event before its own, so not the rows it is handling.

## Fields that can grow later

| Field | For what |
|---|---|
| `known.instead` | The check that catches the same. When that one is removed or gone, the removed one must come back; today nobody would notice. It needs a column in `known.tsv` |
| `known.yes_form`, `stage_set.yes_form`, `moved.yes_form`, `gone.yes_form` | 2: a settled question of the factory, when a commit is no longer the yes |
| `known.state`, `moved.from`, `moved.to_state` | More states. **Readers first:** an unknown state is `always` |
| `known.group`, `known.kind`, `moved.why`, `missed.how`, `noisy.why`, `list_answered.reason`, `handed.what` | More numbers at the end |
| `gone.went_to`, `gone.why` | A renamed test keeps its slips. The explanations of `testsgone` do not reach this program yet |
| `handed.piece`, `handed.pieces` | More than about 7,400 checks in one project |
| `counted` row `later_4` | Runs before good; `later_2` is free too |
| `later*` | One for each hole that the alignment left. They count as 0 until somebody gives them a name in the README; the name in the catalog stays |

**What can never grow:** the number of rows and the longest text, because they stand in the hash of the entry.

## The reader (`book_read.h`, target `:read`)

The ranges check one field alone. **A record with `state` 3 or `to_state` 3 and without a yes or a proof passes them, so every reader looks at `yes` and `proof`.** Each entry has a
function `book_*_sound`: a writer asks it before it writes, a reader before it believes. `book_state_listed` gives the state of a `known`, and `always` for one that is removed without
a yes or a proof. `book_group_protected` is false for group 1 alone. `book_part_lines` is 700 for figures, else 64.

| Entry | Refused by the reader |
|---|---|
| all with a check | the number 0, also in a row |
| `known`, `moved`, `gone`, `stage_set` | a yes without its form, or a form without a yes |
| `known` | removed without a yes or a proof; a proof with another state |
| `counted` | more ends than reds; a time without its count; a count above `runs` or above its time; a first or last day without runs, or runs without them; `began` after `last`; `first_day` after `last_day`; `part` above `parts`; rows that do not stand by number, corner and version, or stand twice |
| `missed` | no tree; an id of git with 20 bytes that has more |
| `moved` | a move that the table does not name; a share that does not fit `to_state`; a corner with any other `to_state` than 4, and 4 without one; a rule without `by_whom` 1; a person or run without `by_whom` 3; a yes with another `why` than 6; a proof with another `to_state` than 3; figures as in `counted`; `most` 0 with runs; runs with `why` 8; no slip with `why` 2 |
| `noisy` | more ends than reds; more noise than ends; a `why` that is not what was most (as many of both is 1) |
| `stage_set` | no yes |
| `corner` | another path than `.` for 1, or `.` for another number |
| `handed` | no digest; a commit with `what` 2, 3, 4 or none with 1 and 5; series and days with another `what` than 2, or none with 2; a person or run with another `what` than 4; lines without bytes, or fewer bytes than lines |
| `part_taken` | a first line that does not follow from `part`; a part that is not full and not the last one |
| `list_answered` | more lines counted than there are; a reason without a refusal; a reason that this sort of list cannot have; 1 to 4 and 10 without a line, or another one with it; anything counted with a refusal but `taken` and `gone` with reason 8; "the same" for slips and wishes; `gone` for another list than that of checks |
| `looked` | more moves and held rows, or more `noisy`, than places looked at; a `next` before them |

- More reds than runs are taken: one run can have two causes.
- A row whose `last` is after `last_day` is taken: the file of an old day can come late and alone, and a clock can have been ahead. The totals keep such a day,
  so a refusal would come back each day.
- A row of version 0 is taken, and the book counts it as left out.
- `gone` may name a check twice: the second one changes nothing.
- The functions do not look at ranges. Ask `lib/rt/evcat` first.
- No function can see whether `yes` and `proof` are true, or whether a number is that of its name.

## Files

`book.lock` is made by `python3 -I -B tools/evlock.py --root . write systems/factory_checks/book/catalog`.

| Test | Holds |
|---|---|
| `book_lock_test` | the lock against the catalog, and the place of each kind |
| `book_rows_test` | every row, size and range; a free field is plain |
| `book_payload_test` | the smallest and largest record of each entry, each range at its edges and one beyond |
| `book_codes_test` | groups and stages against `lib/ds/checkrule`, the number of a check against `buildwork` |
| `book_states_test` | README, `states.tsv`, ranges and reader have the same states and moves, for all numbers of `why`, `from`, `to_state`, `by_whom` and one beyond |
| `book_read_checks_test`, `_moves_test`, `_lists_test` | both sides of each rule of the reader |
| `book_stories_test` | 2,156 records of 16 invented stories in `tests/book_stories.txt`: ranges, rules, and the number of each name |
| `book_read_fuzz` | changed and free records: no reader leaves its bytes, no move outside of the table, nothing removed without a yes and a proof |
