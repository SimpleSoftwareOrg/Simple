# `apps/factory/panels/agents`

Who works on what, in one list for all widths. Pure: no clock, no state, no allocation. The time is `head.now_s`.

## What it shows

- `head`: count, project and figure age from `parts_head`.
- When `still` > 0, one line under the head: "N of them stand still" (singular for 1), counting also those not shown.
- Up to 12 rows from `parts_list`: work title (`agent.title`, never an agent name), state, and a second line with project (or "no project"), `doing` when the second line fits in 255 bytes, "step X of Y" when both are above 0, and either "nothing moves for AGE" when `still_since_s` is non-zero (without `since_s`) or "for AGE" when `since_s` is non-zero.
- `head.plain` is the form without states and count.
- Rows that do not fit are counted by `parts_list` ("N more") from `head.total` when `count` is above 0.
- Unsound heads, `count` above 12, or `count` or `still` above `head.total` draw nothing and return 0. The page builder then empties the whole page, so the source checks its facts before it hands them over.
- The source gives no rows while its figures are not known; when they are old, the head says so and the ages go on growing.
- `AGENTS_PARTS` is the most parts `agents_draw` returns (91). Set `panels_row.parts_max` to `AGENTS_PARTS + 1` when `scrolls` is false.

## Order from the source

This panel never sorts. The source must give still agents first, then the longest-running.

## Presses

- `agents.open`: carries only `row`, the decimal `agent.key`.

## Not here yet

- Wide table, filters, search and agent controls.
- Golden pictures and curves.
