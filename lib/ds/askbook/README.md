# lib/ds/askbook

Questions to a person, their answers, and what it means when nobody answers. The state is a fold over facts: the same
facts give the same bytes again. Pure, no clock. The caller owns the state (about 210 KB); all zero is an empty book.

`askbook_apply` enters one fact. A fact that does not fit the state changes no byte and gets a named refusal. The fields a
fact does not name are not read. `askbook_find` gives an ask, `askbook_due` one whose time is over.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| asked | question, time | the ask is open; the sixth choice may be settled at once, see below | unknown kind, something missing, no such choice, the kind cannot be undone, the ask is known, 512 open |
| answered | ask, person, owner, team, seen, answer, choice, time | yes, send back or a choice settles; a question back or "later" leaves it open and its time starts anew | settled already, may not, other paper, no such choice |
| overruled | as answered | a person replaces what silence, the limit or an agent settled; `overruled` keeps how it was settled before, `decision` the agent's paper | still open, settled by a person, withdrawn, and as answered; a question back or "later" is no such choice |
| taken back | ask, person, owner, `step_open`, time | the ask is open again and its time starts anew | still open, not answered by a person, somebody else, cannot be undone, the step after it has ended, 512 open |
| silent | ask, time | goes on with the recommended choice, or with no answer when the ask has no choices | settled already, waits for a person, not due |
| decided | ask, paper, seen, answer, choice, time | an agent settles; the paper with its reason, the other choices and the way back is kept as `decision` | settled already, waits for a person, no paper, other paper, no such choice |
| newer paper | ask, paper | from now on only an answer about this paper counts; the time does not change | settled by a person, withdrawn, no paper |
| withdrawn | ask, asker, time | its asker closes it | settled already, not the asker |
| item closed | item, time | its open asks are withdrawn | nothing open |
| version stopped | paper, time | open asks "live only for you", "approve" and "a version for all users" about exactly this paper are withdrawn | nothing open |

All facts about one ask are also refused when the book does not know it.

## What silence means

| Kind | Marked "can be undone" | Marked "lasts" |
|---|---|---|
| confirm examples, look at mockups, choose, start this, priority | goes on when the full minutes are over | waits for ever |
| live only for you, approve | waits for ever | waits for ever |
| money, a version for all users, deleting for good, a key or a right or a machine, a public text | refused | waits for ever |

`askbook_waits` answers this for one question. For what waits an agent cannot settle either. A field nobody filled in means
"lasts". An ask that can go on by itself needs at least one minute and, when it has choices, a recommended one.

## Who and what counts

- **Who.** The person the ask goes to, or an owner. *Live only for you*: any person of the project's team too, when
  the ask names a project. A version for all users: any person of the project's team and nobody else, also no owner
  outside it. The caller says who is an owner or in the team, and that a fact really comes from a person. An answer is
  taken back by the person who gave it, or by an owner.
- **Paper.** `seen` is the hash the person or the agent had before the eyes. For a change of an application it names the
  version. The three kinds that approve need a paper.
- **Choices.** "Choose" needs at least one. The faults alone (`ASKBOOK_FAULTS`, asker 9) may leave them out, when the answer
  lasts: a fault without its guard is answered with yes or send back.
- **Yes** belongs to asks without choices, and a choice to asks with choices; "send back" fits both. For "live only for
  you" yes means *to more people*.
- **Five choices.** An ask of the kind "choose" from an agent, with or without an item, is settled at once with its
  recommended choice when five such asks to the same person are open (`ASKBOOK_BY_LIMIT`). When it lasts, it waits.
- **Room.** 1,024 rows: 512 open asks, and the ones settled last. When no row is free, the ask whose settlement is oldest
  goes. The caller never uses a key twice: once its row has gone, the book no longer knows it and would open it again.
- **The step after.** The caller says with `step_open` that it has not ended. Left out, nothing is taken back.
- The book does not know items: a new ask about a closed item is the caller's mistake.

## Tests

| Test | Covers |
|---|---|
| `askbook_enter_test` | what an ask must say, the limits, which row goes |
| `askbook_silence_test` | each kind that waits, a year long; the exact minute |
| `askbook_answer_test` | who answers, about which paper, once |
| `askbook_again_test` | overruling and taking back |
| `askbook_agent_test` | decisions of agents, the sixth choice |
| `askbook_withdraw_test` | asker, closed item, stopped version |
| `askbook_fuzz` | any facts and times: no second settlement without its fact, nothing that waits is settled without a person, right counts, no byte changed by a refused fact, the same state from the same facts |
