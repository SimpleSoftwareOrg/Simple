# evening

Pure module defining the row table and event-card emitter for the single-night page (`night_plan_table`).

- `evening_plan_table` keeps `NIGHT` (level 1), `events` / `before` / `calm` / `troubles` / `ways` (level 2), and 0-or-1-row card lists under each
  event (level 3): `head_first`, `head_more`, `state_rows`, `work`, `line_up`, `door`, `about`.
- Because `ROWS_LEVELS_MAX` is 3, lists inside cards cannot be nested at level 4: `work` flattens matching own shifts (`text`, stripped of
  `"You work: "`), their notes (`notes`), and the card `heading` (`"You work"`, so the words are never sent when `work` is empty) with newline separators;
  `door` flattens tickets (`text`, `"<name>  <price_words>"` per line) alongside `dress` (`"Dress: ..."`).
- `sides` and `miss` do not exist in `evening_plan_table`.
- Events are emitted in `calendar.night` list order (public before non-public). The first event (position 0) emits `head_first` with the long day
  (and year when different from `today`) plus its times; every subsequent event emits `head_more` with its `title` and times without the day.
- Over events that took place (`open`, `sold_out`, `completed`) get `", over"`.
- Unknown line-up, dress, and about texts produce no row (and therefore no card).

## Bounded work

- Event loop capped at `EVENING_EVENT_ROWS_MAX` (40); remaining rows counted into `rest`.
- Shift loop capped at `EVENING_SHIFT_ROWS_MAX` (40), matched against `shift_here_bits`.
- Ticket and shift-note loops capped at `EVENING_OTHER_ROWS_MAX` (40); ticket deduplication scans only earlier indices (< 40).
- Joined text buffers are fixed at `EVENING_JOINED_BYTES` (256 bytes) and cut cleanly on UTF-8 boundaries.
