# evening

Pure module defining the row table and event-card emitter for the single-night page (`night_plan_table`).

- `evening_plan_table` keeps `NIGHT` (level 1), `events` / `before` / `calm` / `troubles` / `ways` (level 2), the cards of an event (level 3) and
  their lines (level 4).
- A card is a list of no row or one row, so a card with nothing to say does not exist: `work` (heading and its lines `mine`: each own shift and
  its notes), `words` (the line-up, then the text about the event), `door` (`tickets` with name and price, then `dress`). A cell that can be
  missing would leave an empty line on the screen, so whatever can be missing is a list. `"You work"` is sent only with the card.
- `sides` and `miss` do not exist in `evening_plan_table`.
- Events are emitted in `calendar.night` list order (public before non-public). The first event (position 0) emits `head_first` with the long day
  (and year when different from `today`) plus its times; every subsequent event emits `head_more` with its `title` and times without the day.
- Over events that took place (`open`, `sold_out`, `completed`) get `", over"`.
- Unknown line-up, dress, and about texts produce no row (and therefore no card).

## Bounded work

- Event loop capped at `EVENING_EVENT_ROWS_MAX` (40); remaining rows counted into `rest`.
- Shift loop capped at `EVENING_SHIFT_ROWS_MAX` (40), matched against `shift_here_bits`.
- Ticket and shift-note loops capped at `EVENING_OTHER_ROWS_MAX` (40); ticket deduplication scans only earlier indices (< 40).
- The day with its times and the dress code are put together in 256 bytes (`EVENING_JOINED_BYTES`) and cut on a whole character.
