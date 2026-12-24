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
3. **It writes the answer into its own event when a request begins, and later steps read it from there.** So a request that began keeps its answer
   when the switch changes, and a replay gives the same. `tests/switches_shop.c` shows it: `paid` charges what `priced` noted.
4. Whoever sends `switches.set` asks first whether the person may do it. This module knows no rights.

A module for a whole system (`shared`) may have no handlers and no slots (`lib/rt/evwire`, finding 9). Such an app writes a small module of its
own with the two folds of the catalog. A second system gets the same book from the two events by routes; no fold reads `rt.started`,
so its book is never empty between a start and the first routed event.

## Closed means closed (target `:closed`, for tests only)

`switches_closed` is the check for the author of a feature. He gives examples with the answers from before the feature, and a function that
runs one example with a given book. The check switches the feature off, runs all of them and compares every byte. It names the first example
and byte that differ. Nothing is proven for an unknown switch, one that is declared on, or without an example. It sees only what
the examples reach: an example should pass the place that asks the switch.

## Tests

| File | Proves |
|---|---|
| `tests/switches_reach_test.c` | who has a feature at each reach, and nobody else |
| `tests/switches_start_test.c` | what is declared, restarts, switches that leave the code, what is refused |
| `tests/switches_list_test.c` | "new for you", and the 90 days |
| `tests/switches_replay_test.c` | a request keeps its answer, a replay gives the same |
| `tests/switches_closed_test.c` | the check above, with a planted leak |
| `tests/switches_fuzz.c` | the folds and readings against a second plain computation, and any bytes as events |
