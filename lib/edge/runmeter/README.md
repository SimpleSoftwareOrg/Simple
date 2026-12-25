# lib/edge/runmeter

What a run costs while it works: one amount for each whole answer, read from the output of the agent program, and one for the whole run at its end.

| Call | What it does |
|---|---|
| `runmeter_begin(meter, run)` | starts a reading for a program, model, price rows and `past` |
| `runmeter_feed(meter, rest, amount)` | reads lines until one gives an amount or `rest` is used up |
| `runmeter_finish(meter, amount)` | ends the last line if unfinished (`RUNMETER_ANSWER`), then gives `RUNMETER_WHOLE` or `RUNMETER_NO_WHOLE`, then `RUNMETER_OVER` |
| `runmeter_past_of(meter)` | returns `{steps, told}` to pass as `past` when a session goes on |

Units: `amount` and `told` are millionths of a US dollar; prices are millionths per million tokens; `basis` is 1 worked out or 2 told; the whole run has `answer` `2^63 - 1` (`INT64_MAX`) and `basis` 2. Amounts are rounded up without floating point. The meter is about 1.6 KB: keep it in static memory, never on a stack, and do not move it while it reads.

| Program | Single answer | Whole run |
|---|---|---|
| `agy` | `step_update` with `state` `DONE` and usage: `input_tokens`, `cache_read_tokens`, `output_tokens` (thinking is inside it); model from `init.model`; `step_index` counted once | none |
| `opencode` | `step_finish` with `part.cost` (told when above 0), else worked out from `part.tokens`: `input`, `cache.read`, `cache.write`, `output` plus `reasoning` beside it | sum of answers when every answer was told, `unknown` and `broken` are 0, and the sum is below `INT64_MAX` |
| `claude` | none | last `result` with readable `total_cost_usd` above `past.told` and below `INT64_MAX`, minus `past.told` |

## Rules

- **An amount that is not known is not given**, and `unknown` counts it. A told 0 is not known, a price of 0 is. `answer` counts up from 1 over given answers only, so unknown answers leave no gap. What was reserved stays held until the end of the run. After that: when no amount of the run came at all, its whole reservation counts. **As soon as one amount came, only the known amounts count; an unknown answer beside them is then missing in the sum.**
- **Claude Code gives no single amounts:** its lines hold only a placeholder for the output. A limit can stop such a run only by its reservation. Read from its documents; no output was at hand.
- **What the caller does:** write one `work.purse_used` for each amount, with `answer`, `amount` and `basis` as they are; write no event for `RUNMETER_NO_WHOLE`, but one line in its log. When `unknown` or `broken` is above 0 there, that line names both numbers and says that the sum of this run is not complete, so nobody takes it for the whole cost. Write `seat_ended` only after `finish` has said `RUNMETER_WHOLE` or `RUNMETER_NO_WHOLE`, when the output is read by then. Output that comes later is written all the same, and the whole run behind it. When there is no whole run, a late answer counts beside the reservation of an earlier month.
- **A half line waits** for its rest. A line that cannot be read or repeats a watched field is counted in `broken` and passed over. The last line needs no line break.
- **After a restart** begin anew at the first byte with the same `run`. The same amounts come again; the reader of the purse drops what it has.
- **A run that goes on** needs `past`. When it is lost, do not read the output: the reservation counts. Claude Code keeps the total of a session only when it ends normally. After a crash the next total can begin lower than `past.told`, and then the amount is too low or missing: begin a new session with `past` all zero.
- **Not seen:** what sub-agents used that the output does not show; two conversations in one output; whether OpenCode shows old steps again when it goes on (not tried).

## Tests

`runmeter_answer_test`, `runmeter_whole_test`, `runmeter_money_test` and `runmeter_fuzz` use invented texts and prices only.
