# Stories for a message that is online (`systems/posting/system/pub_follow_stories`)

Rules for `editorial.pub_follow` with `editorial.drafting`, written before any story, any test code and any repair of these modules was
read. Read were only their READMEs, their headers and `docs/posting`. The READMEs name behaviour that earlier repairs brought, so the
rules know what the documents know.

A rule speaks about three things only: what stands on the channel, what a person decided, and what a person was told. It never speaks
about the state of a module.

## Rules

| Name | What must hold after any order of events, answers, losses, restarts and decisions | From |
|---|---|---|
| `online_twice` | A post has at most one message on a channel, unless a person was told that the other one is left, or the answer to it was lost and a person decided. | "One message has one live publication" |
| `untold_after_withdrawal` | When everything is quiet, no message of a withdrawn, cancelled or removed post is online, unless a person was told of it after the last decision. | `editorial.post_withdrawn`, "Cancelled or removed event" |
| `untold_after_hiding` | A message that is online while its event is hidden was told to a person since the last hiding. No first post of a hidden event leaves. | "A hidden event" |
| `untold_after_change` | A message that is online and shows other facts than the event has now was told to a person since that change, unless a newer text already waits for the person. | "Changed published events" |
| `sent_unapproved` | Every send and every edit that leaves carries the text of the newest revision, a person approved exactly that text, and the post is not withdrawn. | "asked for once more when it would leave", approval binding |
| `approved_but_old` | When everything is quiet, the newest approved text is online, or a person was told why not, or the answer to the call was lost. | `editorial.post_approved` for revision > 1 |
| `touched_foreign` | An edit or a deletion names only a message that Simple itself sent to this place and that the service numbered. Never a number that a person typed, never after the route names another place, never on a channel that cannot do it or is worked by hand. | "one rule for every deletion", `sent_place_holds` |
| `asked_twice` | One message gets one deletion for each withdrawal by a person. A deletion or an edit whose answer was lost is never repeated by itself. | "A deletion is asked once", "are never retried" |
| `untrue_word` | "Withdrawn" is noted only for a message that is gone, "refused" only when the channel refused, "replaced" only when the newer text stands on the message. | `pub_follow_closed`, alert reasons |
| `person_overwritten` | A text that a person wrote is never replaced by a text of the machine. | "A text that a person edited is never replaced" |
| `never_quiet` | When no fault comes any more and every call is answered, all operations end and the modules ask for no further tick within the hour. | "until nothing is left" |
| `book_differs` | The journal folds to the same state, nothing was dropped or refused, and a restart changes nothing. | "The first tick after a start does the same" |

## Moves

The event is set, changed, cancelled, hidden, shown again or removed. A person approves, edits, rejects, withdraws, answers "online" or
"not online", types a number, switches a channel off, on or to work by hand, and gives a route another place. The other side takes,
refuses, loses or delays each send, edit and deletion, and loses a message by itself. The program restarts.

## Rules added after the past repairs were read

| Name | What must hold | From |
|---|---|---|
| `asked_for_nothing` | No row of `alerts` or `waiting` asks for a message that is gone and whose every lost answer a person settled. | "until nothing is left" |
| `not_taken_down` | A withdrawal asks for the deletion of every message of this place that Simple numbered, may delete and never asked for before. A cancelled or removed event does it for a message that nobody wished gone before. | "Cancelled or removed event" |

What these two find is counted apart from the first count, because they were written with the repairs in view.

The first twelve rules changed in four points since. `online_twice` counts every message that is online, also one that was wished gone.
An approval ends when the channel is worked by hand, except when it goes back within the same second: then Simple never saw it. A story is
judged at every pause of a minute, not only at its end. Every story of the test starts with a post that is online.

## How wide, and what it finds

The test plays 100 stories of at most 8 moves after the post is online. A drawn card that would change nothing (an answer when no call
is out, a second hiding) gives its turn to the next useful one. The rights of the channel and the clock that ticks first are drawn too.

A larger part of the past repairs needs more stories than a test of every run can pay. `STORY_TELL=1` prints each story as it goes.

Two settings make a wider or another run of the same test binary. Both are read from the environment, and without them the test plays the
stories above.

- `STORY_SEED`: a number. It turns every drawn number that is not 0 into another one, so each seed plays other stories. 0 is the default.
- `STORY_MOVES`: the most moves of a story after the post is online. The default is 8.

A replay token holds the draws, not the settings: replay it with the same `STORY_SEED` and `STORY_MOVES`.

## Faults that these stories showed

Repaired on 30 December 2026, each with a test of fixed steps:

- the alert of a withdrawn message closed itself when the right to delete was lost first (`pub_follow`);
- a change of the event was not told while a send of a stale or a rejected post was out (`drafting`);
- a withdrawal was refused while the first send was still out for a rejected or stale text, and then the message went online untold
  (pull request 2230).

Open, met about once in thousands of stories and not excused in the rules (issue 2227): the channel can edit and not delete, the event of
a message that is online is hidden, a person withdraws, then writes a text and approves it (which takes the withdrawal back), then writes
another one and rejects it. The message of the hidden event is online, and neither `alerts` nor `waiting` names it.
