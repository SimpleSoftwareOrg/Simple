# lib/mod/switches: `switches.keep`

Feature switches: a new feature is shipped closed, is switched on while the app runs, first for one person, and off again at the next
event. The events, the state and all readings are in [catalog](catalog/README.md); here is the module that declares the table and keeps the book.

| Part | Content |
|---|---|
| module name | `switches.keep`; descriptor `switches_module` |
| handles | `rt.started`: sends one `switches.declared` with the whole table. A table that is not good is not sent; test yours with `switches_table_good` |
| folds | `switches.declared`, `switches.set` into `switches.book` |
| selectors | `switches.table` (constant, from the instance's `initial`), `switches.book` |
| scratch | none |

## Use

1. The app has one table `switches_code` (name, sentence, on or off at the start) and gives it in the `initial` of the instance.
2. A module declares the read `switches.book`, and asks `switches_on` with the name, the customer number and his properties.
3. **A switch that is missing in the table of one start keeps its setting**, also when an app forgets `initial` and declares an empty table.
   It answers no while it is absent, and stands as before when a later table names it. So a feature that was switched off in an emergency,
   also while it is absent, stays off when the app steps back to an older program and forward again. The rules and their limits:
   [catalog](catalog/README.md).
4. **It must write the answer into its own event when a request begins, and later steps read it from there.** So a request that began keeps its answer
   when the switch changes, and a replay gives the same. `tests/switches_shop.c` shows it: `paid` charges what `priced` noted.
5. Whoever sends `switches.set` puts the `order` of the entry he saw into `after_order`. When somebody changed the switch in between, everything
   but off is refused. A program that grows a share does the same, and stops at a refusal. He also asks first whether the person may do it. This module knows no rights.

A module for a whole system (`shared`) may have no handlers and no slots (`lib/rt/evwire`, finding 9). Such an app writes a small module of its
own with the two folds of the catalog. A second system gets the same book from the two events by routes, with `switches_routed_head`; no fold reads `rt.started`,
so its book is never empty between a start and the first routed event.

## Closed means closed (target `:closed`, for tests only)

`switches_closed` is the check for the author of a feature. He gives examples with the answers from before the feature, and a function that
runs one example with a given book. The check switches the feature off, runs all of them and compares every byte. It names the first example
and byte that differ. Nothing is proven for an unknown or absent switch, one that is declared on, or without an example. It sees only what
the examples reach: an example should pass the place that asks the switch.

## Tests

| File | Proves |
|---|---|
| `tests/switches_reach_test.c` | who has a feature at each reach, and nobody else |
| `tests/switches_start_test.c` | what is declared, restarts, what is refused |
| `tests/switches_absent_test.c` | a step back and forward, an empty table, a full book, the 400 days, a restart at every event |
| `tests/switches_order_test.c` | an order that comes too late, two people at once, off always, a copy in another system |
| `tests/switches_room_test.c` | who goes when the book is full, finished features, the names of what was lost |
| `tests/switches_list_test.c` | "new for you", and the 90 days |
| `tests/switches_replay_test.c` | a request keeps its answer, a replay gives the same |
| `tests/switches_closed_test.c` | the check above, with a planted leak |
| `tests/switches_fuzz.c` | the folds and readings against a second plain computation (also who is in a share), full books, and any bytes as events |
