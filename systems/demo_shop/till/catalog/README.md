# shop.till catalog

The subsystem catalog of `till`, the only subsystem of the sample system `shop` (scope 1, kinds from 4096). Entries 0 to 9 are its own, 10 to 18 come from the libraries `clock`, `io` and `outcall`. `clock.wake` stands last.

| Kind | Entry | Bytes | Who writes it | Meaning |
|---|---|---|---|---|
| 4096 | `till.ask` | 24 | outside | one act of a person: open, add, remove, pay, back, close |
| 4097 | `till.answer` | 32 | `till.orders` | exactly one for each ask: outcome, price and held money after it |
| 4098 | `till.order_opened` | 8 | `till.orders` | a new order; `forgets` is the closed order whose place it takes, or 0 |
| 4099, 4100 | `till.line_added`, `till.line_removed` | 16, 8 | `till.orders` | one piece of one good came or went |
| 4101 | `till.payment_opened` | 16 | `till.orders` | a payment waits for the service |
| 4102 | `till.payment_unclear` | 8 | `till.payments` | nobody knows yet how a call ended; the service will be asked |
| 4103 | `till.payment_ended` | 16 | `till.payments` | paid, refused or unknown, and why |
| 4104 | `till.money_back` | 16 | `till.orders` | a paid payment was given back |
| 4105 | `till.order_closed` | 8 | `till.orders` | the order takes no more changes |

An ask has no ranges: `till.orders` judges it and answers `BAD_ASK`, so that a wrong number gets an answer. In the other own records, only fixed-limit fields have ranges: `till.answer` bounds only `outcome` (1..15), `forgets` in `till.order_opened` may be 0, and reserved fields have no range and must be zero. The constants (acts, outcomes, states, reasons) are in `till_catalog.h`.

`till.lock` is made by `python3 -I -B tools/evlock.py write systems/demo_shop/till/catalog`. `tests/till_lock_test.c` checks the lock against the catalog, `tests/till_catalog_test.c` numbers, names, sizes and the edges of the ranges.
