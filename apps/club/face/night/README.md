# night

Pure package that joins two or three row reads into the facts of one night, for the blocks `tonight` and `night_plan`:

- the night's calendar read (`calendar_view_night_table` from `systems/venue/calendar/calendar_view`)
- the viewer's own shifts (`view_shifts_mine_table` from `systems/venue/staff/view_shifts`)
- only for `tonight`: the coming events (`calendar_view_upcoming_table`), of which it takes the parties of an earlier night that still run

It holds no state, reads no clock (`now_utc` is given), performs no I/O, allocates no memory, and makes no access decisions. All cells are read
through `rows_data_text` over local small tables; the package never decodes the binary row format itself.

**It chooses, it does not speak.** Which event leads, what runs, what is over, my shift at which event, which shift overlaps: that is here.
Every sentence, label and card stands in `apps/club/face/blocks/tonight.json` and `apps/club/face/blocks/night_plan.json`.

## Table (`night_table`)

One outer row with `troubles`, `lead` (with `cancelled`) and `events` (with `tickets` and `mine`). Every column has its fact in one sentence in
`src/night_table.c`, and that is what a writer of a document reads. All columns are open: `shifts.mine` holds nobody but the asker. A column about
other people would be `staff`. A fact that is not known is not written; the reader sees `null`.

## What it chooses

- **`lead`, only when `one_night` is false.** `what` is `event` (the event that runs or comes first tonight; a party of an earlier night that still
  runs goes before it), `next` (nothing left tonight, the first event of a later night), `none`, or `unread` (the calendar failed).
  `begun` and the two waiting counts speak of the start, `wait_days_count` of the calendar day, `over_count` and `cancelled_title` of what stood tonight.
  The asker's own shift stands there with `my_state`: a shift that runs goes before one that is planned; `unknown` when the shifts were not read.
- **`events`**: running parties of earlier nights, then what is over, then what comes. With `one_night` true the order of the calendar.
  `first` marks the first row, `leads` the event that also stands in `lead`, so that a document does not name it twice.
- **`mine`** stands only in the event it belongs to. `leads` marks the shift that `lead` already tells.
- **`troubles`**, each `why` at most once, `elsewhere` once for each name:

| `why` | When |
|---|---|
| `calendar_unread` | The calendar failed, was not allowed, or gave no night. Nothing else is told then |
| `running_unread` | The coming events failed |
| `shifts_unread`, `shifts_unread_too` | The own shifts failed; `_too` directly below `running_unread` |
| `event_gone` | A shift of this night whose event is not in the calendar, while no event was left out |
| `event_gone_running` | The same of an earlier night, not with `one_night` |
| `event_gone_undated` | The same and nobody knows its day, not with `one_night`, because nobody knows that it is that night |
| `elsewhere` | A shift of this night whose event is not in the list, while events were left out; `title` is its name |

## Limits and bounded work

- `night_join` writes through `rows_collect` into the caller's buffer and never past `place + capacity`. On any failure (NULL argument or buffer too
  small) it returns `false` and sets `*bytes = 0`.
- Row caps bound every search regardless of the size of a source: `NIGHT_EVENT_ROWS_MAX` (40), `NIGHT_SHIFT_ROWS_MAX` (40), `NIGHT_TICKET_ROWS_MAX`
  (40). Events past 40 are only counted into the rest of `events`. What was found while indexing is kept in bit masks.
- The lead looks at 8 events at most (`NIGHT_LEAD_EVENTS_MAX`) and names 3 cancelled ones (`NIGHT_CANCELLED_MAX`).
- Rows with an empty or a second `id` are skipped, the first one wins. Numbers are parsed with sign and overflow checks; one that is wrong is not known.
