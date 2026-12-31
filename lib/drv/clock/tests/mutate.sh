#!/bin/bash
# usage, from the repository root: lib/drv/clock/tests/mutate.sh
# one line per mutant (directed tests failed or not, fuzz killed or not); the last line is SURVIVORS n,
# a survivor being a mutant that no directed test or no fuzz run kills
export BUCK2_BIN=${BUCK2_BIN:-/home/mihail/orca-docker/dev-image/buck2}
exec bash tools/mutate.sh lib/drv/clock/src/ "//lib/drv/clock:drvclock_init_test //lib/drv/clock:drvclock_wake_test //lib/drv/clock:drvclock_turn_test //lib/drv/clock:drvclock_hold_test //lib/drv/clock:drvclock_refusal_test //lib/drv/clock:drvclock_rules_test" //lib/drv/clock:drvclock_fuzz <<'LIST'
again ignored no more@drvclock_take.c@    if (delivery->again) return true;\n@
from above the second taken@drvclock_take.c@wake.from_s != 0 && wake.from_s <= second@wake.from_s != 0
after of 0 not raised to 1@drvclock_take.c@wake.after_s > 1 ? wake.after_s : 1@wake.after_s
due kept at the latest@drvclock_take.c@due < state->due_s@due > state->due_s
second past last not required@drvclock_turn.c@state->due_s <= second && second > state->last_s@state->due_s <= second
due one second early@drvclock_turn.c@state->due_s <= second && second@state->due_s <= second + 1u && second
no due taken as due@drvclock_turn.c@return state->due_s != 0 && state->due_s@return state->due_s
asked moved while held@drvclock_turn.c@if (!state->holding) state->asked_s = clock_driver->now_s;@state->asked_s = clock_driver->now_s;
no settle on a take@drvclock_take.c@    drvclock_settle(clock_driver);\n@
refusal without a cause counted@drvclock_take.c@    if (delivery->head.cause == 0) return true;\n@
refusal ticks every system@drvclock_take.c@if (clock_driver->bindings[index].system == delivery->system) lower_due@lower_due
refusal two seconds on@drvclock_take.c@drvclock_sum(delivery_second(clock_driver), 1)@drvclock_sum(delivery_second(clock_driver), 2)
backward reading not held@drvclock.c@return reading > clock_driver->reading_ms ? reading : clock_driver->reading_ms;@return reading;
first tick misses second 0@drvclock_turn.c@uint32_t counted = state->ticked ? 1u : 0u;@uint32_t counted = 1u;
full inbox beside stops the run@drvclock_turn.c@    if (result == EVHOST_FULL) return DRV_HELD;\n@
LIST
