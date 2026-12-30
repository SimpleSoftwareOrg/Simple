# `apps/factory/panels/news`

What happened, in one list for all widths. Pure: no clock, no state, no allocation. The time is `head.now_s`.

## What it shows

- `head`: count, project and figure age from `parts_head`.
- Up to 12 rows from `parts_list`: title, state and a second line with project (or "no project"), kind in words, age ago (`since_s` 0 leaves it out), "changed N times" when `times` > 1, and the note when the second line fits in 255 bytes. Project and age are never cut away.
- `PANEL_IS_NEEDS_YOU` is drawn as `PANEL_IS_UNKNOWN` (*Not known*, quiet): yellow stays out of `news`.
- Between title and second line stands `says`, one sentence of up to 200 bytes, when at least one row has one. `head.plain` is the form without states and count.
- Rows that do not fit are counted by `parts_list` ("N more") from `head.total` when `count` is above 0.
- Unsound heads, `count` above 12, or `count` above `head.total` draw nothing and return 0. The page builder then empties the whole page, so the source checks its facts before it hands them over.
- The source gives no rows while its figures are not known; when they are old, the head says so and the ages go on growing.
- `NEWS_PARTS` is the most parts `news_draw` returns (90). Set `panels_row.parts_max` to `NEWS_PARTS + 1` when `scrolls` is false.

## Order from the source

This panel never sorts. The source must give broken entries first, then the newest.

## Presses

- `news.open`: carries only `row`, the decimal `entry.key`.

## Not here yet

- Wide table, filters, search and grouping controls.
- Golden pictures and curves.
