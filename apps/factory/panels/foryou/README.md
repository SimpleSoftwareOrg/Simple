# `apps/factory/panels/foryou`

What waits for you, in one list for all widths. Pure: no clock, no state, no allocation. The time is `head.now_s`.

## What it shows

- `head`: count, project and figure age from `parts_head`.
- Up to 12 rows from `parts_list`: title, state (including *Needs you*) and a second line with project (or "no project"), kind in words, wait age (`since_s` 0 leaves it out), "changed N times" when `times` > 1, "N pieces of work wait for it" when `waits` > 0 (singular for 1), and the note when the second line fits in 255 bytes. Project and age are never cut away.
- Between title and second line stands `says`, one sentence of up to 200 bytes about the work, when at least one row has one.
- With `head.plain` the panel gives only its rows, without states, or one sentence when there are none: the page around it has the heading.
- Rows that do not fit are counted by `parts_list` ("N more") from `head.total` when `count` is above 0.
- Unsound heads, `count` above 12, or `count` above `head.total` draw nothing and return 0. The page builder then empties the whole page, so the source checks its facts before it hands them over.
- The source gives no rows while its figures are not known; when they are old, the head says so and the ages go on growing.
- `FORYOU_PARTS` is the most parts `foryou_draw` returns (90). Set `panels_row.parts_max` to `FORYOU_PARTS + 1` when `scrolls` is false.

## Order from the source

This panel never sorts. The source must give what other work waits for first, then the oldest.

## Presses

- `foryou.open`: carries only `row`, the decimal `entry.key`.

## Not here yet

- Later and Answered lists.
- Wide table, filters, search and next/previous presses.
- Golden pictures and curves.
