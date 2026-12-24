# desk work page run module

Walks one plan of format 2 (`lib/fmt/deskplan`) on a page that the page reader (`lib/drv/pageread`) can see. It asks one
closed question at a time and goes on only after the wanted answer. No I/O, no clock of its own, no name, address or
text: a control is its place in the plan, and the app turns `work.page_asked` into the question for the reader.

Built: states 0 to 6, 9 to 12, 45 to 50 and 58 to 62. Two kinds of plan start: one whose job is `check_signed_in` and whose steps are all
`open`, which only looks, and one whose job is `prepare` and whose steps are `open` and `click`, which needs a person's yes. Every other plan
is refused at its start (`WORK_REJECT_BAD_STEP`). All other states are the agreed way for typing (b) and for the last button (c).

## The rule

- One question or one act is open at a time. The next begins only after the answer of the one before.
- **Every answer that the table does not name is a stop.** No key, click or turn of the wheel is ever repeated or corrected.
  Where the table repeats something, it repeats a look: 1 and 2, 16, 18 and 19, 26, 32, 44.
- A stop is final: the run never goes on, also not after a restart. A new run needs a new start, and every stop, a
  person's own too, has to be cleared by a person (`work.site_cleared`) before a run of either kind starts again.
- While nothing says `yes` for certain, nothing is pressed. After the last button nothing is pressed any more.
- Two marks stand in the state from the moment the order goes out, before anything confirms it: **closed**, the filter was
  ordered closed in this run, and **opened**, it was ordered open after that. They never go back within a run. What follows a
  stop is decided by these marks and never by the number of a state.

## Before a run

A start is refused when one of these is missing, and nothing has gone out then:

- The plan and the site's description belong together, and no run of either kind is active, ending or waiting for a person.
- **For a plan whose steps are all `open`:** a person has released the site for looking (`work.site_looking_set`), with exactly this
  description. Off when nothing was said. The release of the host counts only for a plan that the loader marked as our own test
  pages (`own_test`); a release of the club opens nothing yet, so no real site can be looked at. Refused: `WORK_REJECT_NOT_RELEASED`.
  Taken back by anybody, or given for another description, it stops the run (reason 13).
- **A person's yes** for this job, for every plan that has a step other than `open`. [`run_yes`](../run_yes/README.md) is the only one that
  says it: at the start from the state (refused: `WORK_REJECT_NO_YES`, `detail` says why), and again in 61 and 62 with an answer of its own.
  It names the plan, the site's description, the content and the site. When it is taken back, the run stops in any state (reason 13).
- To be built with the first mark **closed**: the copy of the profile from before the run is kept (`profile.sh keep`), for every plan that
  has a step other than `open`.
- No text of the plan has a line break or a character that needs a number.

The loader refuses a plan (not a run, halfway) in which after the first `type` comes an `open`, an `upload` or a `click`
that names another screen: they need the network, and the filter is closed by then. It also refuses an `upload` when the site's
description names no sign that an upload has **finished**. A preview that the page shows by itself is not that sign.

## States

`T` is the step's `wait_ms`, at most 30 s; for the first step it counts twice: from 45 to the click on the link, and again from
that click to the end of 4, so that a slow opening takes nothing from the time in which the page may load. Questions are those of the reader.

Bringing up the start address is no act on the site; every click on a page of the site is one. The start page is a file of the host
with one link, and the host app writes it: its only source is the address of the loaded plan whose two hashes the run carries.
A run always goes through the start page, also when the wanted page is already up, and never comes back to it.

| No. | State | What goes out on entry | Goes on when | To |
|---|---|---|---|---|
| 0 | idle | nothing | a start is allowed for this plan | 5 |
| 1 | loading | `SCREEN`, 8 controls in each question | every part `yes` | 3 |
| | | | `none`, `wrong address` or `unmarked`, and T is not over | 2 |
| 2 | load pause | nothing | the next tick | 1, from the first part |
| 3 | look pause | nothing | 2 ticks, so at least 1 s | 4 |
| 4 | second look | `SCREEN`, every part again | every part `yes` | next step, or done (57) |
| **b** | **open the page** | only at the beginning of a run | | |
| 5 | release first | up for every key and button, before the first act of a run | the guest has taken all of it, in 5 s | 45 |
| 45 | link | `work.page_link_wanted`: run, number, both hashes | `work.page_link_written` with the same number, in 5 s | 46 |
| 46 | start page | `Alt+Home`, once | the guest has taken it, in 5 s | 47 |
| 47 | start pause | nothing | 2 ticks | 48 |
| 48 | find the link | `LOCATE` for the one link of the start page, no point | `yes`, or `no` with a point; both are kept | 49 |
| | | | `none` or `wrong address`, and T is not over | 47 |
| 49 | link 1 | the same with the point | `yes`, same point; the box is kept | 58, or 61 when a step of the plan is not `open` |
| 61 | may it open | `work.yes_wanted` before `open`, with the hash of the content | `work.yes_answered`: yes, with the same number | 58 |
| 58 | link pause | nothing | 2 ticks | 59 |
| 59 | link 2 | the same with the point | `yes`, same point and box | 60 |
| 60 | click the link | move and one click, in one command | the guest has taken it, in 5 s | 1 |
| **b** | **find and click** | | | |
| 6 | find | `LOCATE` without a point | `yes`, or `no` with a point | 62 before the first act of the run, else 9 |
| | | | `above` or `below`, and a `scroll` of the plan has turns left | 7 |
| 62 | may it change | `work.yes_wanted` before `change` | `work.yes_answered`: yes, with the same number | 9 |
| 7 | scroll | wheel, one turn | the guest has taken it | 8 |
| 8 | scroll pause | nothing | 2 ticks | 6 |
| 9 | locate 1 | `LOCATE` with the point | `yes`; point and box are kept | 10 |
| 10 | locate pause | nothing | 2 ticks | 11 |
| 11 | locate 2 | `LOCATE` with the point | `yes`, same box | 12 |
| 12 | click | move and one click, in one command | the guest has taken it | 13, 25 or 28 by the step, or 1 with the screen the plan names |
| **b** | **type** | | | |
| 13 | filter closed | first field: the mark **closed**, then the order to close. Later fields: the question whether it is still closed | the filter says closed, in 5 s | 14 |
| 14 | ready | `READY` | `yes`: focus, empty, may be edited | 15 |
| 15 | word | the keys of one word, 20 ms apart, no Enter, no Tab | the guest has taken them | 16 |
| 16 | word shown | `EQUAL` with focus, text up to here | `yes` | 17, or 21 after the last word |
| | | | `no`, and 3 s are not over | 16, at the next tick |
| 17 | space down | space down | the guest has taken it | 18 |
| 18 | space shown | `EQUAL` with focus, text and space | `yes` | 20 |
| | | | `no`, and 3 s are not over | 19 |
| 19 | space pause | nothing | the next tick | 18 |
| 20 | space up | space up | the guest has taken it | 15, or 21 after the last word |
| 21 | release | up for every key and button | the guest has taken it, no lost event | 22 |
| 22 | equal 1 | `EQUAL` with focus, the whole text | `yes` | 23 |
| 23 | equal pause | nothing | 2 ticks | 24 |
| 24 | equal 2 | `EQUAL` with focus, the whole text | `yes` | next step |
| **b** | **choose, tick, upload** | | | |
| 25 | checked 1 | `CHECKED`, after the click of 12 | `yes` | 26 |
| | | | `no`, and 3 s are not over | 25, at the next tick |
| 26 | checked pause | nothing | 2 ticks | 27 |
| 27 | checked 2 | `CHECKED` | `yes` | next step |
| 28 | window | a fresh picture, after the click of 12 | the file window's title is dark, in 5 s | 29 |
| 29 | path | the keys of the short path | the guest has taken them | 30 |
| 30 | path shown | a fresh picture | the window's field shows the path | 31 |
| 31 | enter | Enter, the only one in this module | the guest has taken it | 32 |
| 32 | taken over | a fresh picture, then `SCREEN` with the sign that the upload has finished | the window is gone and `yes` | next step |
| | | | `none`, and T is not over | 32, at the next tick |
| **c** | **the last look**, each part an event of its own | | | |
| 33 | fields again | one question for one field, in the plan's order: `EQUAL` **without** focus, or `CHECKED` | `yes`; after the last field | 34 |
| 34 | job | the question to the job | it still holds, and the hash is the one of this run | 35 |
| 35 | nobody | nothing: read from the state | no person at the console since the start | 36 |
| 36 | no dialog | `SCREEN` of the plan's last screen | every part `yes`; a dialog or an alert is `unusable` | 37 |
| 37 | gate 1 | `LOCATE` with the point, for the gate | `yes`; point and box are kept | 38 |
| 38 | gate pause | nothing | 2 ticks | 39 |
| 39 | gate 2 | `LOCATE` with the point | `yes`, same box | 40 |
| 40 | the yes | nothing: read from the state | the person's yes to exactly this content stands in the log | 41 |
| **c** | **the last button** | | | |
| 41 | filter opens | the mark **opened**, then the order to open | the filter says open, in 5 s | 42 |
| 42 | gate 3 | `LOCATE` with the point (to be measured both ways before c) | `yes`, same box, in 2 s | 43 |
| 43 | press | the gate opens once: move and one click, in one command | the guest has taken it | 44 |
| 44 | result | the plan's read-back, looking only | the page shows the post | done (57) |
| | | | it does not yet, and T is not over | 44, at the next tick |

A yes of 61 or 62 is good for the click for 20 s from its question, by the ticks and by the clock, and never after its own end; a clock that
goes back makes it useless. After the first act on the site it holds to its end. Too old at the click: stop (reason 13), no second question.

Between 13 and 41 the filter is closed, over every field and every step between them. It may be closed for 10 minutes in a run;
over it: stop.

## Stops

They work in **every** state of a run, also in the pauses. The first one counts; nothing after it is looked at.

| Reason (`work.page_stopped.why`) | What happened | Stop reason of `work.run_ended` | Who is next |
|---|---|---|---|
| 1 `ANSWER` | an answer that the table does not name; `outcome` says which. `none`, `several`: | `CONTROL_MISSING` | a person |
| | `silent`, `unusable`, `bad request`: | `VERIFIER_UNAVAILABLE` | a person |
| | `sign-in`, `challenge`, `no`, `above`, `below`, `wrong address`, `unmarked`, `unfocused`: | `UNEXPECTED_SCREEN`, the site rests | a person |
| 2 `ANSWER_NUMBER` | an answer to another question of this run, or an answer while none is open | `VERIFIER_UNAVAILABLE` | a person |
| 3 `NO_ANSWER` | no answer 15 s after the question went out; the driver's own limit is 6 s. In 42 the limit is 2 s | `VERIFIER_UNAVAILABLE` | a person |
| 4 `NOT_THERE` | the page did not come within T | `CAP_REACHED` | a person |
| 5 `STOP_WANTED` | the job was withdrawn or changed, or its lease ended | `NONE` | nobody, but it has to be cleared |
| 6 `PERSON` | a person took the desk | `PERSON_AT_CONSOLE` | that person |
| 7 `RESTART` | the program started again in the middle of the run | `NONE` | a person |
| 8 `DESCRIPTION` | another plan or another description of the site was loaded | `NONE` | a person |
| 9 `MONITOR_DOWN` | the line to the guest is gone | `MONITOR_DOWN` | a person |
| 10 `GUEST_GONE` | the guest ended or stands still | `VM_GONE` | a person |
| 11 `NOT_TAKEN` | the guest refused an act (`outcome` says why) or did not take it in 5 s, or it took one that nobody waited for | `UNEXPECTED_SCREEN`, or `CAP_REACHED` for a limit, as in `work.run` | a person |
| b: 12 `FILTER` | the filter did not close or open, cannot tell its state, or was closed too long | `VERIFIER_UNAVAILABLE` | a person |
| 13 `JOB` | the release for looking was taken back or is for another description | `NONE` | a person |
| | the person's yes was taken back, is over, too old, or for something else; `outcome` is the why of `work.yes_answered` | `NONE` | a person |
| 14 `LINK` | the link was not written: another plan is loaded, the host is not on the guest's list, the file cannot be written, or no answer in 5 s | `VERIFIER_UNAVAILABLE` | a person |
| 15 `MOVED` | the link has another point or another box than before | `UNEXPECTED_SCREEN` | a person |

An answer that comes after the stop is not heard. The app ends the open question at the reader (`pageread.cancel`) when it
sees `work.page_stopped`. An answer to an earlier run, by its number, is not heard either.

## After a stop

`work.run_ended` goes out with the stop, so a person is called at once. The run is then **ending**, a state of its own, until the
last confirmation is in the log. The marks and the reason decide the way, the first row that fits:

| The stop | The guest gets | The way | Result |
|---|---|---|---|
| 43 was entered: its event is in the log, whatever the guest answered | releases, unless a person is at the console already; it is not ended | 50, then 56 | **unknown** |
| mark **closed**, and a person is at the console | nothing at all, and it is not ended by the desk (L87) | 51, then 53 to 55 | stopped, or **unknown** with the mark **opened** |
| mark **closed**, with or without **opened** | nothing at all: no release, no key, no click | 52 to 55 | stopped, or **unknown** with the mark **opened** |
| no mark: nothing was typed | releases only | 50, then 56 when a copy was kept, else 0 | stopped |

| No. | State | What goes out on entry | Confirmed by | To |
|---|---|---|---|---|
| 50 | releases | up for every key and button; only after that a person gets the screen | the guest has taken all of it | 56 when a copy was kept, else 0 |
| 51 | the person has it | the message below, and the order to close the filter, which is no input to the guest; it is never opened for this guest again | the guest's process is gone, ended by the person | 53 |
| | | | the person gives the desk back on purpose; a lost connection alone is not that | 52 |
| 52 | guest ends | a hard end of the process by the host, not a shutdown in which the guest takes part. A person who connects from now on reaches no key of this guest | the host says the process is gone | 53, or 56 with no mark |
| 53 | filter closed | the order to close | the filter says closed and that no connection is left | 54 |
| 54 | profile back | `profile.sh back`: the copy becomes the profile, the used one is deleted | `profile.sh` says `none` for the copy | 55 |
| 55 | settled | nothing | the three confirmations stand in the log | 0 |
| 56 | profile stays | nothing until the guest has ended: the person at the desk ends it, or gives it back and the host ends it as in 52. Then `profile.sh good`: the copy is deleted, the new profile stays | the process is gone, and `profile.sh` says `none` for the copy | 0 |
| 57 | done | the host ends the guest as in 52, then `profile.sh good`. No copy was kept: nothing | as 56 | 0 |

- **While the state is 50 to 57 nothing opens:** no start of `work.run` or `work.page_run`, no start of the guest, no opening of the
  filter, and `work.site_cleared` is refused.
- Each order and each confirmation is an event. After a restart the state is the same, and the order of the state it stands in goes
  out again. That is allowed here and only here: ending, closing and putting back do the same thing when they are done twice, and
  none of them touches the page.
- A confirmation that does not come in 10 s: the order goes out again, three times in all; then the person is told which of them is
  missing, and the state stays. It never counts as done because time has passed. The count stands in the state, so a restart does
  not begin it anew. A confirmation that comes late still counts, and a person has one call that sends the missing order once more.
- 52 does not need the monitor line. The host ends the process that it started itself, so it works when the line or the guest hangs.
  It finds the guest by the name of its unit, never by a process number it remembers.
- 50 without an answer in 5 s: with no mark the run goes to 52 and from there to 56; after 43 it goes to 56, and the person has the guest.
- `opened` always gives **unknown**, also when the stop came before the click: pages were seen that send late, once the way is open
  again. "Stopped" would say that a new run is safe. The person looks at the site first.

What the person is told, in the message and beside the screen:

| Case | Text |
|---|---|
| 51, mark **closed** only | the desk has stopped and does nothing more; the form is half filled, it was not sent and nothing can be sent from this window. Whatever you do in it is thrown away, a sign-in too. End the guest or give the desk back |
| 51 or 52, mark **opened** | the same about this window, and: it is not known whether the post went out; look at the site before anything else |
| 52, mark **closed** only | the desk was ended because the run stopped while its way out was closed; the form was not sent |
| any stop after an upload, with or without a mark | in addition: a picture may already be on the site |

State 50 is said with `work.page_release_wanted`, its confirmation is `work.page_released` with the same number, and the end of it is
`work.page_moved` with state 0. A guest that is gone gets no releases.

## One run at a time

`work.run` (pictures) and `work.page_run` read each other's state. A start of either is refused with `WORK_REJECT_BUSY`
while the other is active or ending, and from any stop until a person has cleared it. That holds for every site and stands in the
state, so it is the same after a restart. The kind of a run is told by the hash of its plan; the other module is silent.

## The two hashes

`work.page_run_started` holds the hash of the plan and the hash of the site's description it was checked against, and every
question holds both. A load of the same pair changes nothing. Any other load ends an active run (reason 8).
A handler sees the fixed part of an event only, and before the state does. So a bad head is refused with
`WORK_REJECT_BAD_PLAYBOOK`, and steps that the state does not keep (`run_page_plan_ok`) are refused by the loader, `apps/desk/pages`,
before there is an event. Whoever pushes this event from elsewhere has to ask the same function first: the state drops such a plan
without a word, and a start with its hash is refused as unknown.

## In the log

Numbers and hashes only. `work.page_asked` says which part of which screen was asked, `work.page_stopped` where the run stood,
why, the reader's outcome and, for `EQUAL`, the position of the first difference. Never a name, an address or a text.

## Not covered

- Taking `page_plan` out of the settings sends no event. The old plan's hash can still be started; the run then stops at its
  first question.
- The status line `job_phase` does not show a page run.
- A page run does not look whether the read-back of an earlier picture run is still open.
- In 51 a held space may still be down in the guest. It can only fill the field: the filter is closed and is not opened for this
  guest any more.
- States 7 and 8 are not built: a control above or below the screen is a stop.
- Of the ending only 50 is built. Its order goes out three times in all, 5 s apart and once more after each restart; then the state stays,
  every start is refused, and a confirmation that comes late still counts. When the guest ends in 50, the state is 0.
- `silent` can also hide an upload that went well; the outcome is kept in the stop so that the person can tell.
