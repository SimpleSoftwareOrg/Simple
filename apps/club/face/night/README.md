# night

Pure package that joins two row reads for a single night page:

- the night's calendar read (`calendar_view_night_table` from `systems/venue/calendar/calendar_view`)
- the viewer's own shifts read (`view_shifts_mine_table` from `systems/venue/staff/view_shifts`)

It holds no state, reads no clock, performs no I/O, allocates no memory, and makes no access decisions. All cells are read exclusively through `rows_data_text` over local small tables; the package never decodes the binary row format itself.

## Table (`night_table`)

Outer shape: `NIGHT` (always exactly one row, `id = "night"`).

| Shape, list | Columns | Class |
|---|---|---|
| `NIGHT`, outer | `id`, `night` (day), `day_words`, `count` (number), `earlier` (link), `later` (link), `earlier_words`, `later_words` | open |
| `CALM`, `calm` | `text` | open |
| `TROUBLE`, `troubles` | `id` (`trouble-1`, ...), `text` | open |
| `BEFORE`, `before` | `id`, `to` (link): what began before the rest and is still running or over | open |
| `BEFORE_HEAD`, `head` in `BEFORE` | `title`, `time_words` (0 or 1 row; omitted for the leading event) | open |
| `BEFORE_LINE_UP`, `djs` in `BEFORE` | `text` (`Line-up: <line_up>`, 0 or 1 row; omitted when unknown) | open |
| `BEFORE_MINE`, `before_mine` in `BEFORE` | `id` (shift id), `text` (`work_words`) | open |
| `EVENT`, `events` | `id`, `to` (link) | open |
| `EVENT_HEAD`, `head` in `EVENT` | `title`, `time_words` (0 or 1 row; omitted for the leading event) | open |
| `FACT`, `facts` in `EVENT` | `label`, `text` (on `tonight`: only known `Line-up`, tickets, `Dress`, `Notes`; on `one_night`: `text` only, unchanged) | open |
| `LINE_UP_MISS`, `miss` in `EVENT` | `text` (`Line-up missing`, 0 or 1 row when `has_now`, not over, not before today, and starting within 7 days) | open |
| `BEGINNING`, `about` in `EVENT` | `text` (known `beginning`, 0 or 1 row on `one_night`) | open |
| `TICKET`, `tickets` in `EVENT` | `id`, `name`, `price_words` | open |
| `NOTE`, `notes` in `EVENT` | `text` | open |
| `STATE`, `state_rows` in `EVENT` | `text` (0 or 1 row, non-empty `state_words`) | open |
| `MINE`, `mine` in `EVENT` | `id` (shift id), `text` (`work_words`): only the asker's own shift | open |
| `MINE_NOTE`, `mine_notes` in `EVENT` | `text` (notes of matching shifts in order) | open |
| `WAY`, `ways` | `id` (`night`), `to` (link to the night), when the night has an event | open |
| `LEAD`, `lead` | `id` (0 or 1 row, omitted with `one_night` or when `lead` refuses) | open |
| `LEAD_OPEN`, `open_rows` in `LEAD` | `id`, `when`, `title`, `opens`, `to` (link to the night of the event that leads: a party of the night before leads to its own night) | open |
| `LEAD_LINE`, `lines` in `LEAD` | `text`: the opening words when nothing can be opened, cancelled events, the asker's own work | open |

Every column has label, rank (`ROWS_RANK_THING` for ids), and class. Missing or empty source cells are omitted. Any `CALENDAR_VIEW_SHAPE_NIGHT_EVENT` rest count is forwarded as `EVENT` rest, together with any calendar event rows beyond the first 40.

`night_plan_table` takes its columns, lists, and event emission from `apps/club/face/evening` (`evening_plan_table` / `evening_emit_events`): it has no `sides` or `miss` list, emits events in `calendar.night` order, and flattens each event's cards into 0-or-1-row lists (`head_first`, `head_more`, `work`, `line_up`, `door`, `about`). `night_table` (Tonight) is unchanged.

When `one_night` is false, `night_fill` calls `night_lead_emit` (`src/night_lead.c`, using `apps/club/face/lead`) after writing the outer row, without copying `night_ctx`. It scans running and tonight events once (remembering up to 8 `rows_place` slots) and shifts once, then writes `title`, `first`, and `second` one line at a time into a single `LEAD_LINE_BYTES` stack buffer. On success, `lead` holds the opening words and `night` omits the duplicated `title` and `time_words` of the leading event (in `before` or `events`), the shown shift row in `before_mine` or `mine` (preserving `mine_notes`), and the exact calm sentence `"No event on this night."`. With `one_night` true, or when `lead_put_first` returns empty (refusal / invalid UTF-8), no `lead` row is emitted and every row stands unchanged.

The own shift is open because it is the asker's: `shifts.mine` holds nobody else. A column about other people would be `staff`.

`running` (the read `calendar.upcoming`, optional) gives one row in `before` for each event of an earlier night that has begun and is not over,
ahead of the events of this night that are over, and the asker's own work there. `NIGHT_NOT_ASKED` is the state of a source nobody asked.

## Sentences

- Calendar failed, `NIGHT_NOT_FOR_YOU`, invalid state, NULL pointer, or no `NIGHT` row:
  `The events of this night could not be read just now. Load the page again.`
- Only shifts failed (or invalid state / NULL pointer):
  `Your own shift could not be read just now. Load the page again.` (without `Load the page again.` when it stands directly below the failed running-event sentence).
- Missing event for a shift of this night (`state` is `gone`, or no event of this night without rest):
  `You have a shift on this night, but its event is no longer in the calendar.`
- Missing event for a shift without a `night` (the event was removed before it began, and the roster does not know its times either), not with
  `one_night`, because nobody knows that it is that night:
  `You have a shift whose event is no longer in the calendar. Its day is not known here. Ask who plans the shifts.`
- `state` is `gone` and the shift is of an earlier night, not with `one_night` (`shifts.mine` from now on holds it only while it runs):
  `You have a shift that still runs, but its event is no longer in the calendar.`
- Unmatched shift of this night when events were left out (rest > 0):
  `You also work at another event of this night: <title>` (written with `rows_text_masked(..., ROWS_MASK_SPACE)` so control bytes and line breaks become spaces)
- `time_words` of a party that still runs:
  `Still running, since 22:00 until 09:00`
- `time_words` of an event that is over:
  `<source time_words>, over`

Each trouble sentence appears at most once; rule 5 compares the full shift titles before any cut.

## Left out of the output

From the calendar source: `NIGHT.id` (replaced with `"night"`), `start`, `end`, `kind`, `series`, `state`, `over`, and ticket `price`.

From the shifts source: `event`, `title` (used only in the rest trouble line), `day_words`, `time_words`, `position`, `night`, `start`, `end`, `state`, `overlap`, and `to`.

Cells of another kind are taken as the text returned by `rows_data_text`: `night` values are compared as those digits, `over` is true for exactly `"1"`, and `night`/`count` are parsed into checked signed 64-bit integers (`core_parse_u64` with sign and overflow checks; overflowing values are omitted) before writing with `rows_signed_data`. Rows with an empty `id`, duplicate `id`, empty shift `event`, or non-numeric shift `night` are skipped; for duplicate ids the first valid row wins.

## Limits and bounded work

- `night_join` writes through `rows_collect` into the caller's buffer and never writes past `place + capacity`.
- On any failure (NULL argument or buffer too small) it returns `false` and sets `*bytes = 0`.
- Joined strings (`<time_words>, over` and the unmatched-with-rest trouble sentence) are built in a fixed 384-byte stack buffer. Cuts step back over UTF-8 continuation bytes so a multi-byte character is never split; the walk back is bounded by the available room (at most 384 bytes).
- Row caps bound every search regardless of the 65,488-byte source size:
  - `NIGHT_EVENT_ROWS_MAX` (40): at most 40 event rows are inspected; any rows past 40 are only counted once into `EVENT` rest via `rows_data_next` (zero cell reads).
  - `NIGHT_SHIFT_ROWS_MAX` (40): at most 40 shift rows are inspected; any rows past 40 are ignored.
  - `NIGHT_OTHER_ROWS_MAX` (40): at most 40 rows are read from `calm`, `tickets`, `notes`, and shift `mine_notes`.
- All per-row deduplication, event existence checks, and rule 5 title checks operate strictly over those 40-row caps using bitmasks cached during indexing (`event_first_bits`, `shift_first_bits`, `shift_missing_bits`, `shift_orphan_bits`, `shift_here_bits`).
- `night_lead_emit` (`src/night_lead.c`) scans running events once (at most 40), night events once (at most 40), and shifts once (at most 40), matching shifts only against at most 8 cached `rows_place` slots. `night_lead_last_comma` and `core_str_split_once` scan `work_words` linearly.
