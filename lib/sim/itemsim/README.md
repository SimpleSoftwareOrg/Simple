# lib/sim/itemsim

Simulates whole lives of a piece of work from the first words to the day all users have it, joining `itembook`, `stagetable`, `askbook`, `itemorder`, `itemup`, `folderhold` and `readers`. State changes only in `itemsim_fold`, calling the folds of those packages alongside compact tracking rows (`meta`, `steps`). The simulation keeps the script cursor, the simulated clock and the counters.

All memory belongs to the caller. An `itemsim_state` holds `itembook_state`, up to `ITEMSIM_ROWS` (64) item rows, one `askbook`, one `folderhold`, and compact tracking slots; keep it in static storage rather than on the stack.

## What it does

- Plays 41 scripted cases with invented people, agents and machines and a simulated clock in minutes. `itemsim_case_count` and `itemsim_case_of` give the cases, `itemsim_run_case` runs one, `itemsim_run_all` runs all.
- A script row is a fact. A row with `refused` set is a fact that must be refused with exactly this error and must change no byte; else the run fails with `ITEMSIM_E_NOT_REFUSED`. So a case turns red when the gate it stands for is gone.
- Before a case the run checks the fact table (R4: each fact has a sender and a reader) and the seven stage tables (each answer has an end).
- After every accepted fact the run checks that the tracking row of each closed item is unchanged, checks the invariants, and folds the whole log again from an empty state: the bytes must be the same.
- The invariants: at most one running step per `(item, role, place)`; the stage of an open item is a row of its table; nothing is shown for approval or sent to others without a result for each example; others have a change only after it ran for one person or on a copy and a person said yes; no protected or lasting ask is settled by anything but a person.
- The fact table has room for nine fields that are easily forgotten: the kind of a report, a held test and its end, the paper of an agent's decision, an answer taken back, what was seen outside at the close, whether a change can be on for one person, something undone, the item a new one points back to, and the size and theme of a picture mark.
- `itemsim_rule_coverage` counts the cases for each of the 23 rules and names a rule without a case `not checked`.

## Planting a fault

The runner is zeroed by the caller; its first four fields then mean "the built-in ones". A test can put its own there:

- `tables`: a stage table per kind. It is only checked before the run; the fold reads the tables of `stagetable`.
- `specs`, `spec_count`: the fact table that is checked before the run.
- `fold`: a function in place of `itemsim_fold`, to plant a broken state, a second running step, a change of a closed item or a fold that is not repeatable.

## How asks and yeses work

- For each item one ask of a kind counts: the last examples, the last mockups, the last approval (`APPROVE` or `LIVE_ONLY_FOR_YOU`), the last start. An answer to an older ask is written into `askbook` and changes nothing else.
- A new release, a stopped release, an undone item and a new examples ask end the approval that stood before. After a stopped release or an undone item the change is with nobody; after a new release only the one person or the copy has it.
- An examples ask stands for at least one example, whether a person answers it or silence settles it: without a result the item is not shown for approval, not sent to others and not finished.
- A new examples ask also ends the results made before it: the changed examples need new ones. At the approval, on the way to more people and while others have the change it is refused; undoing the item comes first.
- An approval ask says whether the change runs on a copy, and that must be so. `LIVE_ONLY_FOR_YOU` needs a change that runs. `APPROVE` can be asked while nothing runs: its yes can finish the item, but sends nothing to others, and a release ends it.
- A standing yes is given by `ITEMSIM_PERSON_OWNER` only and ended by the same; a fact that names no person means the owner.
- A yes can be taken back until others have the change. After that taking back is refused, and so is a new approval ask; stopping the release or undoing the item is the way back.
- `LATER`, a question back, a reply and an answer taken back start the day for the mockups anew.
- A foreign item, one that points back to it, and their parts need a `START_THIS` answered yes by the owner before a step, a move, a release or a finished close.
- An answer that names a paper must name the paper of the ask.

## Limits

| Constant | Value | Meaning |
|---|---:|---|
| `ITEMSIM_ROWS` | 64 | item rows in `itemsim_state` |
| `ITEMSIM_ACTIVE_MOST` | 32 | concurrent tracked running steps |
| `ITEMSIM_LOG_MOST` | 256 | recorded facts per simulation run |
| `ITEMSIM_FOLDER_SLOTS` | 4 | built-in folder paths (slots 0 to 3; out-of-range refused) |
| `ITEMSIM_CASES` | 41 | built-in scripted cases |
| `ITEMSIM_RULES` | 23 | rules tracked (R1 to R23) |
| `ITEMSIM_DAY_MINUTES` | 1440 | silence window for examples and mockups |
| `ITEMSIM_MONTH_MINUTES` | 43200 | silence duration for case 35 |
| `ITEMSIM_WEEK_MINUTES` | 10080 | guard delay for case 41 |

## What it refuses

| Error | When |
|---|---|
| `NO_SENDER`, `NO_READER` | a row of the fact table names no sender or no reader |
| `TABLE_UNSOUND` | `stagetable_sound` finds a fault in a stage table |
| `BAD_FACT` | an unknown table, screen size, theme or report kind; a find of the factory without a paper as its proof; an approval ask that names a copy when the change is not on one, or none when it is; a `LIVE_ONLY_FOR_YOU` while nothing runs; a release for one person of a change that cannot do that; an answer that names another item than its ask; a change `readers` cannot judge |
| `BAD_STAGE` | a stage the table does not lead to; a step, or a finished close, on a paused item |
| `WAITS_FOR_NOTHING` | an open item whose stage is not in its table |
| `DOUBLE_STEP` | a second running step for the same `(item, role, place)` |
| `NOT_READY` | a step while a part is open, a needed item is open or the folders are held |
| `DESIGN_UNREAD` | building before critics ended well, except one early part per tree |
| `NOT_NEXT` | a step of a ranked item while another ranked item that could start stands before it |
| `EARLY_SCREEN` | building or repairing a screen before a look at the mockups or a full day |
| `UNAPPROVED` | such an ask settled by a standing yes (invariants); others get a change without a run for one and a yes; foreign work without the owner's yes; closed as approved without a yes; an incident closed without its guard |
| `EARLY_RELEASE` | a release ordered for others at once |
| `SILENT_PUBLIC` | silence is given as the answer to an ask about approval, money, all users, deleting, keys or a public text; the invariants also find such an ask, or a lasting one, settled by silence, an agent or the limit |
| `ASK_REFUSED` | `askbook` refuses: the wrong person, a settled ask, silence too early, a standing yes for a kind it never covers, a standing yes given or ended by somebody who is no owner; or a new approval ask, or a yes taken back, after others have the change |
| `CLOSED_CHANGED` | a fact for a closed or unknown item; the tracking row of a closed item changed |
| `NO_REPORT` | a program ended without a report, or checked nothing |
| `APPROVAL_MISSING_EX` | shown, sent to others or finished while an example has no result or is unanswered; a new examples ask while the item is shown |
| `RULE_UNCHECKED` | a rule has neither a check nor a written reason |
| `BOOK_REFUSED`, `FOLDER_REFUSED` | `itembook` or `folderhold` refuses |
| `NOT_REFUSED`, `END_MISMATCH`, `COUNT_MISMATCH`, `REPLAY_MISMATCH` | the case did not go as its script says |
| `LOG_FULL`, `BAD_CASE` | no room, or no case |

Each name stands after `ITEMSIM_E_`.

## What it does NOT do

- These facts are only taken and counted; that their item is open is all that is checked: `item.asked`, `item.refused`, `item.found`, `item.step_still`, `paper.added`, `paper.seen` and the three `landing` facts.
- A held test is only recorded (`item.held`, `item.hold_ended`): a hold can end that never began, and a held item goes on and closes.
- The start of a share (`share_started`) is only recorded with the release.
- That a level must design again after a problem came up (`needs_redesign`) is only recorded: the design counts as read as before, and another part can be built on it.
- Marks, report kinds, the class and number of readers, what was seen outside, how often an item was seen, undone or stopped, and that an answer was taken back are only recorded: no fact is refused because of them.
- Results are not tied to a version: after a repair or a new release the last results still count, until a new check or a new examples ask.
- The stage of a step is not compared with the stage of its item. A step without a stage works at the stage of its item.
- That every item has a limit, and that an item at its limit asks a question, is not checked; only that no step starts there.
- That a problem goes up with a proof is not checked. The proof of a find is a number, its content is unknown here.
- The order (`NOT_NEXT`) is only checked among items that were ranked.
- Closed items are compared by their tracking row, not by their rows in `itembook` and `askbook`.
- Random orders of facts (an issue of its own), real catalogs, agents, machines, network and time, and `itemup_redesigned`.
- Its speed is not measured.

## Rules carried by cases

A rule stands at a case only when breaking its gate in the code makes this case fail. R4 is checked before every run.
In the case tables each rule is a bit with a name, `RULE_...` in `src/itemsim_script.h`, in the order of this table.

| Rule | Description | Cases |
|---|---|---|
| R1 | Work starts from a person's words or a find with proof; outside words wait for an owner | 27, 28 |
| R2 | Confirmed examples are the test at approval | 35 |
| R3 | Only a person approves; silence and a standing yes never do | 2, 26, 35, 38 |
| R4 | An event without a sender or a receiver stops the run | 1 to 41 |
| R5 | No building before critics read the design, except one riskiest part | 7, 18 |
| R6 | The last level is built first | 7 |
| R7 | A problem goes up with proof, one level, and stops only its branch | 19, 20 |
| R8 | A change of something confirmed comes back to the person | 21, 25 |
| R9 | No screen is built before a person has looked or a day has passed | 22, 23, 24, 25 |
| R10 | Silence is never a yes for real users, money, deleting, keys or anything public | 15, 35 |
| R11 | Silence is a yes for what can be undone | 14, 24 |
| R12 | Agents set the order, a person's word stands above it | 29 |
| R13 | A new order never stops a running step | 29 |
| R14 | Every item has a limit of tokens and time, and asks one question there | 11 |
| R15 | Three tries for faults of the work, five for faults from outside | 3, 12 |
| R16 | What waits holds nothing else | 29, 30 |
| R17 | One cause is one item | 5, 27 |
| R18 | What is written takes the worst origin of what was read | 28 |
| R19 | Nothing changes from a talk before the person's press | 28 |
| R20 | At most four goals are open | 31 |
| R21 | Last yes is on the running change live only for the asker; else on a copy | 17, 34, 35, 36 |
| R22 | An agreed rule has a check carrying its number or a written reason before readers | 40 |
| R23 | An incident is closed only when its guard is proven | 41 |

## Tests

- `itemsim_facts_test`: fact table sender/receiver checks (R4), the nine easily-forgotten fields, and unknown fact rejection.
- `itemsim_checks_test`: planted table without end, R2 approval example gate, program without report (including `STAGETABLE_NO_CHANGE`), duplicate running step refusal, closed-item immutability, early release refusal, refused facts changing no byte, unapproved rollout and stage-jump refusal, `ask.wanted` handling, closing asks on item close, and `readers`/`itemup`/`itemorder` output application.
- `itemsim_rules_test`: R9 screen gate (including `STAGETABLE_REPAIR` and no prior mockup ask), silent person examples staying not confirmed until approval, R1 to R23 coverage reporting (printing `not checked` when uncovered), and R22 gap refusal through `itemsim_fold`.
- `itemsim_last_test`: R21 month of silence sending nothing to others, plus focused checks for cases 34 to 41.
- `itemsim_cases_test`: runs all 41 cases, prints the table and checks that each one passes.
- `itemsim_run_test`: a planted table, fact table, broken state, pair of steps, changed closed item, fold that is not repeatable and a refusal that does not come each make the run fail; the log takes 256 facts and not one more.
- `itemsim_release_test`: a yes to an older ask, a stopped copy, stop, undo and taking back after others have it, the place and the paper of an ask, a change that must run before it is asked about, changed examples, examples that nobody answered, the start of a share.
- `itemsim_start_test`: opening, growing, steps without a stage, the day of the mockups, foreign items, building before critics, what an item waits for, who gives and ends a standing yes, unanswered and changed examples, a held test, stopped steps, the last folder, unknown words.
- `itemsim_fuzz`: folds made-up facts of all kinds, checks the invariants after each and folds the taken ones again.
