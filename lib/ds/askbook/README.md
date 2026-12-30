# lib/ds/askbook

Questions to a person, their answers, and what it means when nobody answers. The state is a fold over facts: the same
facts give the same bytes again. Pure, no clock. The caller owns the state (292,368 bytes); all zero is an empty book.

`askbook_apply` enters one fact. A fact that does not fit the state changes no byte and gets a named refusal. The fields a
fact does not name are not read. `askbook_find` gives an ask, `askbook_due` one whose time is over.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| asked | question, time | the ask is open; a standing yes or the sixth choice may settle it at once, see below | unknown kind, something missing, no such choice, the kind cannot be undone, the ask is known, same question, 512 open |
| answered | ask, person, owner, team, seen, answer, choice, time | yes, send back, own words or a choice settles; a question back or "later" leaves it open and its time starts anew | settled already, may not, other paper, no such choice, no own words |
| overruled | as answered | a person replaces what silence, the limit, an agent or a standing yes settled; `overruled` keeps how it was settled before, `decision` the agent's paper, `grant` the standing yes | still open, settled by a person, withdrawn, cannot be undone, and as answered; a question back or "later" is no such choice |
| replied | ask, time | answers one question back and starts the time anew | settled already, no question back |
| taken back | ask, person, owner, `step_open`, time | the ask is open again and its time starts anew | still open, not answered by a person, somebody else, cannot be undone, the step after it has ended, 512 open, same question |
| silent | ask, time | goes on with the recommended choice, or with no answer when the ask has no choices | settled already, waits for a person, not due |
| decided | ask, paper, seen, answer, choice, time | an agent settles; the paper with its reason, the other choices and the way back is kept as `decision` | settled already, waits for a person, no paper, other paper, no own words, no such choice |
| newer paper | ask, paper | from now on only an answer about this paper counts; the time does not change | settled with no way back, no paper |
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

## A standing yes

- An owner gives it with `askbook_give`: kind, one project or all, last second, how often, words, and the number of the agreed act. At most 90 days, at most 64 at a time.
- It never covers "approve", "live only for you" and money. Its words are kept and never read.
- What can be undone it always covers. For all else the caller hands in `standing` with the question, from the one list of the house; not said is no.
- A question that opens is settled at once by the narrowest one: one project before all, then the earliest end, then the smallest number. The settlement names it and who gave it. It covers questions to any person.
- It ends after its last second, after its last use, or by the word of its giver or an owner. What it settled stays.
- `askbook_alone` walks through all that was settled without a person since a time (that second included): silence, the limit, an agent, a standing yes. `askbook_has_way_back` says whether a person can still overrule it.

## The name of a question

Asker, project, item, what it is about (`about_kind`, `about`, `about_part`) and `own`. Two open questions never share one; `askbook_named` gives the open one. `own` 0 is no name, and nothing is compared.

## Who and what counts

- **Who.** The person the ask goes to, or an owner. *Live only for you*: any person of the project's team too, when
  the ask names a project. A version for all users: any person of the project's team and nobody else, also no owner
  outside it. The caller says who is an owner or in the team, and that a fact really comes from a person. An answer is
  taken back by the person who gave it, or by an owner.
- **Paper.** `seen` is the hash the person or the agent had before the eyes. For a change of an application it names the
  version. The three kinds that approve need a paper.
- **Choices.** "Choose" needs at least one. The faults alone (`ASKBOOK_FAULTS`, asker 9) may leave them out, when the answer
  lasts: a fault without its guard is answered with yes or send back. Own words settle only "choose" with choices, and the
  caller checks that there are words.
- **Overruling and replies.** What lasts is never overruled. A reply starts the time anew, once for each question back.
- **Yes** belongs to asks without choices, and a choice to asks with choices; "send back" fits both. For "live only for
  you" yes means *to more people*.
- **Five choices.** An ask of the kind "choose" from an agent, with or without an item, is settled at once with its
  recommended choice when five such asks to the same person are open (`ASKBOOK_BY_LIMIT`). When it lasts, it waits.
- **Room.** 1,024 rows: 512 open asks, and the ones settled last. When no row is free, the ask whose settlement is oldest
  goes. A full book still settles by a standing yes or the sixth choice. The caller never uses a key twice: once its row
  has gone, the book no longer knows it and would open it again.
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
| `askbook_grant_test` | giving and taking back a standing yes, the limits |
| `askbook_standing_test` | what a standing yes covers, the narrowest one, when it ends |
| `askbook_alone_test` | listing what was settled without a person, what has a way back |
| `askbook_name_test` | own words, question names, overruling what lasts, replies |
| `askbook_fuzz` | any facts and times: no second settlement without its fact, nothing that waits is settled without a person, right counts, no byte changed by a refused fact, the same state from the same facts |
| `askbook_grant_fuzz` | against a plain model: which standing yes settles, its uses and its end, the list of what was settled without a person, open questions back, when a reply is accepted, and from when the time counts; an accepted question never has the name of an open one, and one refused for its name does; no byte changed by a refused fact, the same state from the same facts |
