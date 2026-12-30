# `apps/factory/first`

The first page of the factory's window: what waits for a person's answer, what is at work now, and what was published or reached
main. It stands before the page of the runs (`systems/factory_work/run/run_screen`) as the first of two tabs, on the same surface `run`.
Pure: no event, no state in the log. Everything is made from the ledger of the runs, the open issues and the book of the projects.

## Functions

- `first_facts_fill(facts, from)` fills the three lists. `from.stored` gives a stored text by its hash; without it no report is quoted.
  `from.memory` keeps the last 32 sentences by hash, because the page is made anew at every change and a report is up to 60 KB on a disk.
- `first_render(draw)` draws the page of the runs with the tabs in front and then the panels `foryou`, `agents` and `news` in their plain form.
  `draw->state` is a `first_sight`. While a patch, a log, a report or the disk page is open, that page has the place of both tabs.

## What stands where

| List | Rows | Order |
|---|---|---|
| Waiting for your answer | finished runs with a good patch, neither published nor discarded, and no later run goes on from them | oldest first |
| At work now | runs that get ready, work, are collected or are being published | longest at work first |
| Published and on main | the latest run of every pull request that is open or merged | the run that ended last is first |

A list shows 12 rows and counts the rest; the number in the heading counts all. The page cannot know whether somebody reads a patch already, so it
says only how long it has waited.

An entry has the title of the issue, the first sentence of the agent's own report, or two when the first is short (`run_screen_say_first`:
keys and paths hidden; without a report it says so) and its project. The report is a text of the agent: it is shown, never obeyed or judged.

A time stands only where the ledger holds the time of that very thing: how long a patch has waited (since the agent's end), how long the code is being got
ready, how long the agent works. When something was published or merged is not in the ledger, so no time stands there. A run whose agent ran out of
time, crashed or was stopped is an "unfinished run", with the reason. A run whose container cannot be removed says that nothing is collected. A pull request says
how many of its checks passed or failed.

A pull request is asked about for 24 hours after it was published, and only 8 of them at a time (`run.pull`). One that is merged later still stands here
as published, with the checks that were seen last.

The ledger holds 64 runs. When it has dropped one, also one whose patch still waited, a line under the waiting patches says that older ones are not listed.

## Presses

`foryou.open` and `news.open` open the patch of the run in `row`, `agents.open` its log. The answers (publish, send back with a note, discard) are
those of the patch page.

## Tests

`first_facts_test` (who is listed, order, sentences), `first_look_test` (the tabs, the largest page fits one unit). `factory_screen_test` holds the
whole stream of an empty factory byte for byte, `factory_project_two_test` sends a patch back from this page.
