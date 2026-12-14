# trade.system

The system declaration of `trade`, system 5 of the club application (feature plan R-5 to R-8, F512). It is not a module.

| Part | Content |
|---|---|
| subsystems | `mix` (slot 1, `trade.mix`), no instances yet (F513 adds `mix` and its selectors) |
| foreign catalog | none yet (F513 routes the receipt lines and menu facts in; F514 adds `call.request_5`) |
| inputs, outlets | none; so `inbox_bytes` and `inbox_inputs` are 0, as the plan's inbox rule wants |
| budgets | `step_bytes` 4,194,304 (Money's) |

Trade is appended after Front, so an older build (from F500, forward reading) opens a file this build wrote and carries the
system forward as a future system.

`tests/trade_system_test.c`: the declaration and budgets by value, the wiring check and the plan alone in bench and strict mode.
