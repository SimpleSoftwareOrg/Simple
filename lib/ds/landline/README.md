# lib/ds/landline

The line of changes that wait to land on main: their seats and order, the open landing, and the checks that are red on
main. The state is a fold over facts: the same facts give the same bytes again. Pure, no clock. The caller owns the
state; all zero is an empty line.

`landline_apply` enters one fact. A fact that does not fit the state changes no byte and gets a named refusal.

A fact is one flat row of fixed size; the fields a kind does not name are not read.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| joined | seat, change, repair | the change gets a place behind all others | landing open, seat used, the same change waits already, 64 changes |
| left | seat, why, check, other seat | the change goes; why, check and other seat are for the reader of the facts | landing open, no such seat |
| landing | digest | opens a landing of the stack with this digest | landing open, no such stack, main alone |
| landed | digest | the digest becomes the one of main, its changes and all marks go | no landing open, other digest |
| main moved | main number | main gets a new digest, an open landing is closed, all marks go, every change stays | a number not above the last one |
| main red | check, time | marks a check on main | marked already, 16 marks |
| main green | check | takes one mark away | not marked |

- **Seat.** Seats only rise: a new one is above `newest_seat`, so none is used twice. A new version of a change joins
  with a new seat after the old one left.
- **Order.** Repairs of main first, then by place.
- **Digest.** `landline_digest(line, depth)` stands for main (depth 0) or main plus the first `depth` changes. It is
  mixed from the digest one step before and the seat, so it changes with every change ahead, with the order and with
  main, and a landing keeps the digests of the longer stacks. It is 0 when the line is shorter, and as long as no
  `main moved` has said what main is.

What to build, when to land and whose fault a red is: not here.

`tests/landline_test.c` covers what facts do, `tests/landline_refusal_test.c` each refusal, `tests/landline_fuzz.c` random
facts: no seat twice, the order, the limits, no byte changed by a refused fact, and the same state from the same facts.
