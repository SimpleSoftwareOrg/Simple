# shop.system

The declaration of the sample system `shop`: one subsystem `till` with `till.orders`, `till.payments` and the queue `outcall.queue`. It is linked into no program that ships; only tests use it.

| Part | Value |
|---|---|
| inputs | `till.ask`, `clock.tick`, `outcall.answered`, `io.blob_stored` |
| outlets | `till.answer`, `outcall.request`, `clock.wake` |
| `step_bytes` | 524,288: a tick may emit five requests of the largest size |
| `inbox_bytes`, `inbox_inputs` | 131,072 and 16: more than one answer of the largest size |

The queue starts with the number of the system in `blobs.system`; without it the queue does not take records about stored blobs.

`tests/shop_kit.c` runs the whole subsystem in memory. `shop_rules_test` has one test for each rule and one for the 65th order, `shop_flow_test` the way of a payment and the limits, `shop_wiring_test` the declaration. `shop_fuzz` starts from extreme stored records or from an empty shop and plays asks, ticks, answers and restarts; every run checks for no abort or refusal, one answer per ask, and journal refolding, while the rules after each step are checked only when starting from an empty shop.
