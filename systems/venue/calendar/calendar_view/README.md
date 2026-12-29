# calendar.view

The view module of Venue's `calendar` tool group (`plan/wave5/port.md` 4.1, 4.5 and the T611c row of 11.2;
`plan/wave5/host.md` 5.2 to 5.4 its shape; ruling BD1): it turns the one closing record `calendar.answered` into the
bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every reply text of the old `caltool`
(`systems/club/calendar/caltool`). It is built against what `calendar_ask` (T611b) puts in `calendar.answered`.

| Part | Content |
|---|---|
| module name | `calendar.view`; descriptor `calendar_view_module` (`src/calendar_view_glue.c`) |
| handles | `calendar.answered` (`CALENDAR_ANSWERED`, tools 0..2) and `calendar.content_answered` (`CALENDAR_CONTENT_ANSWERED`, tool 3) |
| emits | `call.reply` (`CALENDAR_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `venue.calendar` (`venue_calendar_calendar`) and `venue.calendar_content` (`venue_calendar_content`) |
| state, selector | none; the module is pure |
| scratch | 12,928 bytes (`calendar_view_scratch`): event/series pointers plus `djs`, `tickets`, `images` buffers |

The tool is `call.ticket.tool`: 0 `list_upcoming_events`, 1 `find_events`, 2 `list_series`, 3 `get_event_content`
(`CALENDAR_VIEW_TOOL_*`, the rows of `calendar_table`). "Now" is the call's admission time, `head->time_us` of the
answer, in whole seconds (D11, 4.10: the old tool read it from the call): events end at or after it, a series counts
its upcoming events with it. A time that is unknown (`INT64_MIN`) counts as the epoch, as `resv_seconds_of` does.

## Texts, by outcome

| Outcome | Tool | Text | `is_error` |
|---|---|---|---|
| `UPCOMING` (1), `limit` 1..50, `brand` 0 or a slot | 0 | one JSON object, no line end: `{"now_utc":"<ISO>","count":<n>,"events":[{"name":..,"start_utc":..,"end_utc":..,"brand":..,"kind":..,"sold_out":..[,"url":..]},..]}` | 0 |
| `FOUND` (2) (`date`), `first_night` = `last_night` | 1 | `<N> event[s] on the night of <date> (local time)[; showing from offset <K>].\n`, then one line per event | 0 |
| `FOUND_RANGE` (6) (`from_date`, `to_date`, 1 to 62 nights; ruling BD1) | 1 | `<N> event[s] on the nights <from> to <to> (local time)[; ...].\n`, even for one night | 0 |
| `SERIES` (3) | 2 | `<N> series.\n`, then `<name> \| upcoming: <k> \| id: <uuid>\n` for each series | 0 |
| `BAD_ARGUMENTS` (4) | any | the tail as it is, no line end added (`caltool_tool_error`) | 1 |
| `BROKEN` (5), and every combination below | any | `the calendar is not available` | 1 |
| any read whose text holds a byte sequence that is not UTF-8 | | `the calendar holds text that is not valid UTF-8` | 1 |

`calendar.content_answered` serves `get_event_content` (tool 3):

| Outcome | Tool | Text | `is_error` |
|---|---|---|---|
| `CONTENT` (1) | 3 | head, DJs, short/full EN/BG descriptions, EN/BG dress code, tickets, images, and `cut_fields:` when non-zero | 0 |
| `BAD_ARGUMENTS` (2) | 3 | the tail as it is, no line end added | 1 |
| `BROKEN` (3), or wrong tool/tail/missing selector | any | `the calendar is not available` | 1 |

For `get_event_content`, an unknown event prints `event not found: <uuid>\n`, absent content prints
`content not mirrored\n`, empty fields print `(none)`, and exceeding the 24,000-byte budget prints `truncated\n`.
Cut marks combine `cut_fields` (bits 0..6), `tickets` (bit 7) and `images` (bit 8) via `venue_calendar_content_cut`.

An event line is `<night> <HH:MM>-<end> <name> | series: <series> | status: <status> | id: <uuid>\n` with the night of the
start (`YYYY-MM-DD`, clamped to 1970-01-01 to 2199-12-31), local clock times (`VENUE_CALENDAR_UTC_OFFSET_S` with summer time,
`lib/fmt/eutime`), `<end>` as `HH:MM` when it falls on the start's local day or the next and else `YYYY-MM-DD HH:MM`, the
series as `none`, the id alone (a series with no name or not in the table) or `<name> (<id>)`, and the status as `draft`,
`published`, `completed`, `cancelled`, `hidden` or `unknown`.

The events of a find are the events with a core (brand not 0) whose nights overlap `first_night` to `last_night`, of the
brand as organizer or co-organizer (`brand` 0 is every brand) and of the series (`series_given` 1 with `series_id`; a zero
id selects the events with no series), by start then id bytes. The shared selector sorts and the module filters with the
old `matches` rule (not `venue_calendar_events_between`'s span test, which fails for nights at the end of 2199).
`offset` at or past the count shows only the head. At most 100 lines are shown, and a line that would bring the text
within 96 bytes of the 24,000-byte budget is dropped (`rows_restore`): the closing line is
`<M> more event[s] not shown; call find_events again with offset <K>.\n`. The series list keeps the first record of each
non-zero id (`venue_calendar_series`), by name bytes then id bytes.

Names are written as `caltool_put_plain` wrote them: a masked text (tag 8, rule `ROWS_MASK_SPACE`, D43) in which each byte
below 0x20 and 0x7F is a space and every other byte is as it is; an empty name is `(no name)`; a name that is not valid
UTF-8 (`json_utf8_seq_len`) makes the whole answer the error text above. A JSON string is written with the escapes of
`lib/fmt/jw`: `\"`, `\\`, `\u00xx` for a byte below 0x20 (lower-case hex), every other byte as it is; a string that is not
valid UTF-8 (a name, a brand name, or the url as one string, base then slug) makes the whole answer the error text.

How the error text is made: a fill function cannot change the reply's `is_error`, so a fill that meets an invalid text sets
a flag and stops, and the handler measures again with the error text. A prefix already above the 32,767 bytes of the old
text buffer is an overflow of the old tool (`call.reply` flagged `overflow`, or a text `rows_render` refuses), and the
invalid text then is written as it is, so that the overflow stays (`an_invalid_text_after_an_overflowing_prefix_is_still_an_overflow`).

What is broken (the `BROKEN` text): a `text_bytes` unlike the tail's length; for `calendar.answered`, a tool above 2,
an outcome the tool cannot give (`UPCOMING` for a tool but 0, `FOUND` and `FOUND_RANGE` for a tool but 1, `SERIES` for
a tool but 2), an outcome outside 1..6, an `UPCOMING` with `limit` outside 1..50, a `FOUND` with `first_night` unlike
`last_night`, a `FOUND_RANGE` of fewer than 1 or more than 62 nights; for `calendar.content_answered`, a tool other than
3, an outcome outside 1..3, or missing `venue.calendar_content`; a missing `venue.calendar`, or scratch that is not
12,928 bytes. These come only from a stored record (ruling T3), and a reply is still given so the call ends.

Values from state and from the answer are checked before use (T1, D41): `brand` is a slot only when 1 to 8 (the co-organizer
bit is shifted only then), a brand record counts only when its stored `brand` equals its slot (`caltool`'s `brand_of`), the
offset is compared as unsigned and cast only when below the count (at most 512), times and nights are clamped by
`lib/fmt/eutime` or by the ISO conversion (1970-01-01T00:00:00Z to 9999-12-31T23:59:59Z), and `end_utc - 1` is formed only
when the end is above the start.

## Files

| File | Content |
|---|---|
| `calendar_view.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/calendar_view_on.c` | the handler and the plan (which text, error or not), the two-pass measure |
| `src/calendar_view_json.c` | `list_upcoming_events`: the JSON writer over rows |
| `src/calendar_view_find.c` | `find_events`: matching, head, lines, paging |
| `src/calendar_view_series.c` | `list_series` |
| `src/calendar_view_content.c` | `get_event_content` |
| `src/calendar_view_time.c`, `src/calendar_view_put.c` | ISO time, local clock, days, uuids, plain names, counts |
| `src/calendar_view_text.c` | the argument, unavailable and invalid-text replies |
| `src/calendar_view_glue.h`, `src/calendar_view_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read row, descriptor, emit function, accessor |
| `tests/calendar_view_bench.c`, `.h` | the bench (the calendar catalog, the real `venue.calendar` as the system's shared instance and this module on the kit; the calendar staged as a struct and published as a preset) and a direct harness for what the kit cannot deliver |
| `tests/calendar_view_upcoming_test.c` | the 17 cases of `caltool_list_test.c` |
| `tests/calendar_view_time_test.c` | the 10 cases of `caltool_time_test.c`, the admission time |
| `tests/calendar_view_text_test.c` | the reply cases of `caltool_text_test.c`, invalid text in brands and urls |
| `tests/calendar_view_find_test.c`, `_page_test.c` | the reply cases of `caltool_find_test.c`, all of `caltool_find_page_test.c`, the budget cut at the old place |
| `tests/calendar_view_series_test.c` | the reply cases of `caltool_series_test.c` |
| `tests/calendar_view_user_test.c` | `user_texts_are_written_as_caltool_wrote_them`: every byte value 1 to 127 in names, every byte 0x80 to 0xFF refusing the answer |
| `tests/calendar_view_table_test.c`, `_broken_test.c`, `_stored_test.c`, `_reply_test.c` | the argument texts of `calendar_ask`, stored answers no tool gives, stored extremes, one reply per answer, the descriptor, the overflow |
| `tests/calendar_view_content_test.c` | full content, cut marks, not mirrored, invalid UTF-8, truncation, missing event |
| `tests/calendar_view_model*.c`, `.h`, `tests/calendar_view_fuzz.c` | the model in standard C and the fuzz target: stored calendars with extreme times, bad texts and odd brand bytes, up to 130 events for the paging, arbitrary answers and tails, every reply compared byte for byte; a quarter of the inputs through the kit |

## Old cases not ported here, and where they went

- Argument cases (`caltool_args_test.c`, `caltool_find_args_test.c`, the argument half of `caltool_series_test.c`'s
  `arguments_are_refused`, and the brand and series lookups of `caltool_text_test.c`) are `calendar_ask`'s (T611b); here
  `the_brand_filter_matches_non_ascii_names_byte_for_byte`, `brand_filter_ignores_letter_case` and
  `series_matches_by_id_or_by_name_in_any_case` keep their names and their expected reply strings with the brand slot and
  series id the ask would have found, and `every_argument_text_of_the_ask_is_written_as_it_came` prints every ask text.
- The caller's text buffer cases (`a_text_too_small_for_the_result_returns_false`, `a_text_too_small_returns_false`,
  `a_null_text_or_error_flag_returns_false`), the binding cases (`bind_*`), the table cases (`the_toolset_has_three_read_only_tools_in_order`,
  `the_upcoming_row_describes_the_wave1_tool`, `the_limits_in_the_descriptions_are_the_constants`,
  `the_input_schemas_list_exactly_the_arguments`: the catalog's rows, T601a) and the wave 1 comparison
  `the_toolset_upcoming_events_gives_the_wave1_text` have no counterpart: the text is a reply's tail, the selector is the view
  the runtime gives, and the second table is gone (as in the README of `calendar_ask`).
- `a_context_without_calendar_or_call_is_unavailable_for_every_tool` is the missing selector (and, as
  `a_missing_or_short_scratch_is_unavailable_for_every_tool`, the missing scratch) of every tool.

## Named columns for a screen

`calendar_view_upcoming_collect` writes the rows of `calendar.upcoming` for a screen (`lib/view/rows`, "Rows as data"): at most `rows` (1 to 50) of
them, in the order of `list_upcoming_events`, and counts the rest. The columns are `calendar_view_upcoming_table`. They are facts; the words a person
reads stand in the document of the block (`apps/club/face/blocks`). Written by `src/calendar_view_facts.c`:

| Fact | What it is |
|---|---|
| `id` | the event |
| `title`, `title_short` | the name; the same cut after a word at 40 letters with "…" (no function of a document can cut a text). Both not known when nobody entered a name |
| `night_day` | the day of its start, a day lasting from 07:00 to 07:00 |
| `other_year` | that day is in another year than today, so its year has to be written |
| `start_at`, `end_at` | the two moments |
| `near` | `tonight`, `today` (it begins before 18:00), `tomorrow`, `other`; while it runs it is of today |
| `running`, `from_before` | it has begun and is not over; and it began on an earlier day |
| `week`, `week_first` | `this`, `next`, `later`, `before`, seen from today; whether it is the first of its week in this answer, so that a page in the middle names its week again |
| `kind`, `series` | `party`, `social`, `class`; the name of the series. Not known when there is none |
| `state` | `draft`, `open`, `completed`, `cancelled`, `hidden`, `sold_out` |
| `to_night` | the link `night:<day>` |

`near`, `week`, `running` and `from_before` are here because they depend on the clock and on the 07:00 rule. A day or moment outside the calendar is left out.

Five old columns stay until their last reader has gone: `event`, `start`, `night`, `end` (the block of tonight), `day_words` ("Tonight, 22:00") and `start`
("22:00", or "since 22:00" for a night from before; both also the first page `apps/club/clubd/page/first.json`).

`calendar.line_up_due` (`calendar_view_line_up_due_table`) has the facts `id` and `night_day` of the nights within 7 days that have no line-up.

`calendar_view_name` returns a display title of at most 59 bytes (`calendar_view_title`), used by `calendar.upcoming` (only when there is a name) and `calendar.night`:
empty names become `(no name)`, invalid UTF-8 becomes `(cannot be shown)`, and a name filling all `VENUE_CALENDAR_TEXT` (56) bytes is cut back
to the last blank (trimming trailing blanks, commas, and any split trailing UTF-8 sequence) with `…` (U+2026) appended, or `…` alone when there
is no blank. A name of exactly 56 bytes that happens to end there also gets `…`, because it cannot be told apart from a cut name. Each loop
scanning the name advances strictly toward an end bounded by `VENUE_CALENDAR_TEXT` (56). The JSON tool outputs (`calendar_view_json.c`,
`calendar_view_find.c`) are unchanged.

Only published events are coming ones. Every column is of the open class.

`before` leaves out so many rows from the start, for a list that goes on. `calendar_view_upcoming_before` finds that number for the id of the row
that was shown last, among the same days and at the same time. It says false, and 0, when that row is no longer among them or nothing stands
behind it: then the list starts at the first one again.

`days` asks for every day, for this day only, for the later ones, or for this day and the later ones without a night that began before. This day and the words come from one rule, `words_span_day`: a day lasts from
07:00 to 07:00, an event belongs to the day of its start, and while it runs it belongs to this day. So a night until 09:00 stays under "Tonight"
until 09:00, and an event at 11:00 is never one of the evening before. What has ended is in none of the three; "every day" is the list of
`list_upcoming_events`, which still holds an event in the second of its end. It is a fill of its own: the text of the tool is not touched.

`calendar_view_evening_over` says whether an event of this day has ended already, so that an empty list of this day can say "nothing more" instead of
"nothing". It looks at the same published events of the same brand; `days`, `rows` and `before` do not count.

`calendar_view_night_collect` writes the rows of `calendar.night` (`calendar_view_night_table`): always exactly one row of the night (`id`
YYYY-MM-DD, `night`, `day_words`, `count`, the links `earlier` and `later` with `earlier_words` and `later_words`), a list `calm` with one
sentence when there is no event or when there are more than 8, and a list `events` with at most 8 of them, each with its `tickets` and `notes`.
Published, over and cancelled events stand first, then drafts and hidden ones, each kind by start. With more than 8 the rest is counted, and
the sentence says how many are not shown and how to ask for all of them.

- An event has one fixed night: the day of its start, a day beginning at 07:00, also while it runs. `night`, the link `to` of a coming
  event, `earlier`, `later` and `shifts.mine` all use it, so a link opens a night that has the event. A block of tonight that shows an event
  still running from the night before takes it from `calendar.upcoming`, which asks for no night, and says so in its own words
  (`day_words`); the shift of such an event comes from `shifts.mine` without nights in the same way.
- All events of the night are there, also drafts, hidden and cancelled ones, each with its state, as `find_events` tells them. `over` is set
  once the event has ended.
- `earlier` and `later` are the nearest nights within 62 with an event that is published, over or cancelled; else the day before and after.
- `line_up` is at most 240 bytes of whole names and "and N more", `beginning` 280 and `dress` 160, cut at a space with "...". English stands
  before Bulgarian. A text that is not UTF-8 is "(cannot be shown)".
- `content` may be NULL; every event then has the note that the website's texts have not arrived. False for a missing pointer or a night
  outside 0 to 84005. Every column is of the open class; the long text and the pictures are in none.
- In `tickets`, `price_words` names `price` with `words_of`, so a list shows the price words once instead of repeating the value.

`calendar_view_night_around_page` performs one walk over the sorted calendar events (`CALENDAR_VIEW_EVENTS_CAP`) using the same day, public-status,
neighbour and title functions as `calendar_view_night_collect`, returning the title of the first event written by `calendar.night` (public before
other), the event count of the night, and the nearest earlier/later nights (within 62) with a public event.
