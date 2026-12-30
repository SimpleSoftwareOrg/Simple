# rootplan: who serves next

A program that exchanges its application keeps two small files in its data directory, `application` (`lib/drv/rootanswer`) and `application.try`. This library decides from them, and
from the order that waits, which application a start takes and what an exchange, a stop or a bad end leaves behind. It opens no order, loads no file, reads no clock and starts no
process: the two files come through `ports_kfs_t`, the time and the order as arguments. `lib/drv/rootload` does what it says.

| Call | When |
|---|---|
| `rootplan_load` | the program begins; `ROOTPLAN_UNREAD` may pass, `ROOTPLAN_DAMAGED` needs a hand |
| `rootplan_first`, `rootplan_fails`, `rootplan_takes` | which one to load; the next rung when a file is gone or does not fit; the one that was loaded |
| `rootplan_instead`, `rootplan_takes_instead` | the kept one cannot start or cannot read on |
| `rootplan_counts` | before the application does anything: this life may end badly, so its end is written down first |
| `rootplan_serves`, `rootplan_sees` | once a second while it serves, and when an order lies there |
| `rootplan_begins`, `rootplan_settles`, `rootplan_ends` | the exchange: the place, the result |
| `rootplan_wants_back` | during an exchange: is the way back ordered? |
| `rootplan_stops` | a good end, or one for a reason outside: the count is taken back |
| `rootplan_gives_up` | the start failed by the application's own fault; true when another start is of use |

The rules stand in `lib/drv/rootload/README.md`, "The answer".

## The test

`rootplan_walk_test` walks through every sequence of up to DEPTH steps out of 25 (orders, looks, kills at every write of the two files, stops, a full disk, a taken port, files that are
gone, applications that cannot start or that crash, a small file that cannot be written) over a made-up folder (`lib/sim/simfs`) and a made-up clock. States that were seen before are
not followed twice. After every sequence the outside trouble ends, and then:

- somebody serves within 8 starts, if one of the applications can;
- it is the last one that was settled, or the one before after two bad ends or when its file is gone or cannot start;
- no order is refused as "ended twice" without two bad ends of its own;
- a program that stays down could not have been started with success once more;
- `application` names the one that serves whenever the program serves.

Findings that were the model's own mistake (rules in `tests/walk_judge.c`):

- "an order is refused without two tries" (1, 6, 18, 22, 8): a program killed while it writes its own end was counted as a good end; it is a bad one, and a try.
- the same words (1, 6, 20, 22, 7): the second try had ended in a refusal that was killed before it was written; that is a try too.
- "another one starts than the one that served last" (2, 8, 1, 21, 22, 3, 2 and 2, 8, 1, 17, 3, 21, 14, 2; found at lengths 7 and 8): a start in which nobody could start was not counted as an end of the last one. The
  program counts it, because the count is written before anything starts; the last one comes up in the same start all the same.

When a rule does not hold the test prints the shortest sequence. The step names stand in `tests/walk_steps.c`. What the walk cannot see: whether the program calls these functions in the
right order and in the right places. That is what the kill tests of `apps/demo/host` look at.
