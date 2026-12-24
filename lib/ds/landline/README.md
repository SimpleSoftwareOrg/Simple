# lib/ds/landline

The line of changes that wait to land on main: their seats and order, the open landing, the checks that are red on main,
the builds of the stacks, and changes held behind another one. The state is a fold over facts: the same facts give the
same bytes again. Pure, no clock. The caller owns the state; all zero is an empty line.

`landline_apply` enters one fact. A fact that does not fit the state changes no byte and gets a named refusal.

A fact is one flat row of fixed size; the fields a kind does not name are not read.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| joined | seat, change, repair, alone | the change gets a place behind all others of its kind | a repair number above 2, landing open, seat used, the same change waits already, 64 changes |
| left | seat, why, check, other seat | the change goes; why, check and other seat are for the reader of the facts | landing open, no such seat |
| landing | digest | opens a landing of the stack with this digest | landing open, no such stack, main alone |
| landed | digest | the digest becomes the one of main, its changes and all marks go | no landing open, other digest |
| landing refused | digest | the open landing is closed and nothing else changes: the same or another stack may land next | no landing open, other digest |
| main moved | main number | main gets a new digest, an open landing is closed, all marks go, every change stays | a number not above the last one |
| main red | check, time | marks a check on main | marked already, 16 marks |
| main green | check | takes one mark away | not marked |
| build started | build, digest, depth, machine, time | remembers the build | a number not above the last one, no stack with this digest at this depth, 17 current builds |
| build ended | build, how, required, seen, reds, named reds | adds how it ended, the checks and the reds, the first 16 by name | no such build, over already |
| red cleared | build, check | sets the bit of this red in `cleared` | no such build, not among the named reds, cleared already |
| held | seat, other seat (the blocker) | takes the change out of the order | landing open, no such seat, held already, the blocker is not ahead of it in the order |
| put first | seat | the change goes to the front of those that wait, see below | landing open, no such seat, held, it is being tried, it stands there already |

- **Seat.** Seats only rise: a new one is above `newest_seat`, so none is used twice. A new version of a change joins
  with a new seat after the old one left.
- **Order.** `repair` is 2 for a repair for production, 1 for a repair of latest (the newest main) and 0 for all others.
  First 2, then 1, then 0, each by place. The caller says which it is.
- **Put first.** The change goes before all others with the same `repair`, but behind every change that is being tried. So
  a usual change stays behind all repairs, also behind those that join later: while main is red only repairs can land,
  and a usual change in front would stop them. The one put first last stands first. Seats, builds and the order of the
  others stay. A put first change that is held later comes back like every held one, behind its kind.
- **Being tried.** The changes up to the deepest current stack with a build that runs or is done. A stack whose answer is
  there counts too: with a change put in front of it, the answer would no longer be current. A build of which the
  machine failed or that is void tries nothing.
- **Alone.** A mark for a change of the rules, the tools or the judge. The line only remembers it, also while the change is
  held; `lib/ds/landrule` keeps such a change out of every stack with another one.
- **Digest.** `landline_digest(line, depth)` stands for main (depth 0) or main plus the first `depth` changes. It is
  mixed from the digest one step before and the seat, so it changes with every change ahead, with the order and with
  main, and a landing keeps the digests of the longer stacks. It is 0 when the line is shorter, and as long as no
  `main moved` has said what main is.
- **Current builds.** `landline_depth_of(line, digest, depth)` says whether a digest is one of the present ones and at
  which depth. A build is current while its digest is. The depth it started with is checked once and not kept.
- **17 builds.** One for main and one for each stack of 1 to 16 repairs (`LANDLINE_REPAIR_STACK`), so while main is red every
  repair in line can be built. The state is 3,216 bytes. A deeper stack may be started too, as long as there is a place.
  A repeat takes the row of the build with the same digest. Otherwise a free row is used, then the one of
  the oldest build that is not current. A free row has number 0.
- **Held.** A held change is in no stack but counts among the 64. When its blocker has left the line, landed or not, it
  gets a new place by itself, behind all others with the same `repair`. In `changes` the first `landline_waiting(line)`
  are the order, the held ones follow. `blocker` stays set afterwards: it says that the change was held before, and behind
  whom.

What to build, when to land and whose fault a red is: not here.

`tests/landline_test.c` covers what facts do, `tests/landline_refusal_test.c` their refusals,
`tests/landline_order_test.c` the kinds of repairs and the mark `alone`, `tests/landline_build_test.c` the builds,
`tests/landline_held_test.c` held changes, `tests/landline_refused_landing_test.c` a refused landing and
`tests/landline_first_test.c` changes put first. `tests/landline_model.c` is a slow second line: it keeps whole lists of
seats instead of digests and places. `tests/landline_model_test.c` compares it with the line after each of ten thousand
drawn steps, for eight seeds; cleared reds are not in it. `tests/landline_fuzz.c` does the same with random facts, and
checks: no seat twice, the order, the limits, no byte changed by a refused fact, and the same state from the same facts.
