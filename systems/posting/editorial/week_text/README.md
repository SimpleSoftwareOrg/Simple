# week_text

Pure helper that builds the text of one weekly round-up message from calendar events. No state, no events, no clock,
no allocation, and no sending.

## Functions

| Function | Purpose |
|---|---|
| `week_text_make(ask, out)` | Checks the request, keeps and orders the seven nights of the week, picks the first form that fits, and fills `out`; `out->outcome` says how it went. |
| `week_text_build(ask, out)` | The same, and returns the outcome; `WEEK_TEXT_BAD_ARG` also when `out` itself cannot be written. |
| `week_text_say_refusal(buf, out)` | Writes one plain English sentence for a refusal in `out`, naming only ways to shorten it that are still open. Writes nothing on `WEEK_TEXT_OK`. |

## Rules

- **Week and nights:** seven nights starting at `ask->first_day` (local date; only `year`, `month`, `day` are used).
  An event starting before `06:00` belongs to the night before and keeps its own clock time, with its own day behind it: `00:30 (Sat)`. Cancelled events in the
  week are left out and counted in `out->cancelled`. Duplicate `event_id` values across all input rows are refused
  with `WEEK_TEXT_DUPLICATE_ID`.
- **Order:** ascending start (`cal_day`, `hour`, `minute`), then lexicographic title bytes, then `event_id`.
- **Forms (tried in order until `posting_length_fits` accepts, or `0` limit is set):**
  1. `WEEK_TEXT_FORM_FULL`: `<Weekday>, <day> <Month>` heading once per night, `<HH>:<MM> <title>` per event, optional
     link on the line below when `ask->with_links` is set, blank line between opening, day blocks, and closing.
  2. `WEEK_TEXT_FORM_NO_LINKS`: same layout without links (tried only when `ask->with_links` is set and an included
     event has a non-empty link).
  3. `WEEK_TEXT_FORM_SHORT`: `<Wk> <day> <Mon> <HH>:<MM> <title>` on one line per event, with the day of the
     clock time (an event at 00:30 has the day that has begun), without links and without empty lines.
  4. `WEEK_TEXT_TOO_LONG`: no title is shortened and no event is dropped; `out->over_by` holds how many units the short
     form exceeds `out->limit`. Because links are already dropped before this refusal, `week_text_say_refusal` offers
     only leaving out the opening or closing line, or sending without a picture when the text limit is higher.
- **Characters written:** only caller bytes plus digits, weekday and month names, `:`, `,`, `(`, `)`, spaces, and `\n`.
- **Refusals:** `WEEK_TEXT_EMPTY`, `WEEK_TEXT_TOO_LONG`, `WEEK_TEXT_DUPLICATE_ID`, `WEEK_TEXT_NO_TITLE`,
  `WEEK_TEXT_BAD_TEXT` (invalid UTF-8, line break, or unseen sign via `jutf8` and `text_signs`),
  `WEEK_TEXT_BAD_LANGUAGE`, `WEEK_TEXT_TOO_MANY_EVENTS` (more than 128 rows, `POSTING_EVENT_SEATS`: every event posting holds fits), `WEEK_TEXT_NO_SPACE`,
  `WEEK_TEXT_BAD_DATE`, `WEEK_TEXT_BAD_ARG`, `WEEK_TEXT_LINE_TOO_LONG` (opening or closing over 300 bytes).
- **Date names:** `lib/fmt/post` does not export its weekday/month tables or a standalone date formatter and holds only
  short names. `week_text` holds English and Bulgarian long and short tables matching `lib/fmt/post`'s short names
  (`Пон..Нед`, `яну..дек`). Civil day math reuses `lib/fmt/eutime`.

## Search and loop bounds

- Duplicate `event_id` scan (`week_text_has_duplicate_id`): pairwise loop over at most `128` rows (at most `8,128`
  comparisons).
- Event ordering (`week_text_sort`): insertion sort over at most `128` picked rows (at most `8,128` comparisons).
- Line checks (`week_text_valid_utf8_line`, `text_signs_look`): single forward pass per string; `json_utf8_in_emoji`
  looks at most two signs back and one ahead.
- Form selection (`week_text_pick_form`): at most `3` render passes.
