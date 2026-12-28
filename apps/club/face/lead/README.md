# lead

Pure helper that writes the opening words for the "Tonight" page of the club face, one line at a time into a single caller-owned buffer. It reads nothing, stores nothing, allocates nothing, and has no clock or events table.

## Public API (`lead.h`)

- `lead_facts`:
  - `event` (`name`, `from`, `until`, `is_running`): the leading event; empty (all strings empty and `is_running` false) when none leads.
  - `more`: count of further events of tonight that are not over.
  - `over`: count of events of tonight that are over (used when no event leads).
  - `events_known`: whether tonight's events could be read.
  - `shift` (`place`, `from`, `until`, `other`, `state`): the viewer's shift; `other` is the name of the shift's event when it is not the leading one.
  - `next` (`name`, `day_words`): the next event when nothing leads tonight and no active shift is shown.
- `lead_put_name(const lead_facts *facts, char room[LEAD_LINE_BYTES])`
- `lead_put_first(const lead_facts *facts, char room[LEAD_LINE_BYTES])`
- `lead_put_second(const lead_facts *facts, char room[LEAD_LINE_BYTES])`
- `lead_put_when`: the quiet line above the name: `Saturday 16 January, 22:00 to 05:00`, `No event tonight. Next: Friday 22 January, 21:30 to 03:00`, `The event of tonight is over. Next: ...`.
- `lead_put_opens`: the line below the name: `Opens in 2 h 40 min`, `Open until 05:00`; for the next event `Today`, `Tomorrow` or `In 6 days` (`next.in_days`, days of the calendar, when `has_days`).
- Each function returns the NUL-terminated text written into `room` (`LEAD_LINE_BYTES = 260`), or `{NULL, 0}` with `room[0] == '\0'` when there is nothing to say or on refusal (`facts == NULL`, `room == NULL`, invalid UTF-8, or non-empty `core_str_t` with `ptr == NULL` in any field of `facts`).
- Event names written by `lead_put_name` are capped at `LEAD_NAME_BYTES - 1` (199 bytes).

## Opening words

| Case | `name` | `first` | `second` |
|---|---|---|---|
| runs, `LEAD_SHIFT_RUNNING` | Lantern Night | `Open until 05:00.` | `You: Bar 2, until 05:00.` |
| runs, `LEAD_SHIFT_BEFORE` | Lantern Night | `Open until 05:00.` | `You: Bar 2, 01:00 to 05:00.` |
| runs, `LEAD_SHIFT_OVER` | Lantern Night | `Open until 05:00.` | `Your shift is over.` |
| runs, `LEAD_SHIFT_NONE` | Lantern Night | `Open until 05:00.` | `You do not work tonight.` |
| runs, `LEAD_SHIFT_UNKNOWN` (or 5..255) | Lantern Night | `Open until 05:00.` | empty |
| before it | Lantern Night | `Tonight, 22:00 to 05:00.` | as above |
| nothing tonight / all over | empty | `No event tonight.` / `The event of tonight is over.` / `The events of tonight are over.` | shift if `BEFORE`, `RUNNING`, or `OVER`; else `Next: Paper Boats, Fri 22 January.` or empty |
| calendar not read | empty | `The events of tonight could not be read just now. Load the page again.` | shift if `BEFORE`, `RUNNING`, or `OVER`; else empty |

- Missing parts are omitted with their connecting words (`Open now.`, `Tonight from 22:00.`, `Tonight until 05:00.`, `Tonight.`, `You work until 05:00.`, `You work 01:00 to 05:00.`, `You: Bar 2.`, `You work tonight.`).
- `"You do not work tonight."` appears only for `LEAD_SHIFT_NONE`.
- `more` adds ` One more event tonight.` or ` N more events tonight.` after `first` when an event leads.
- An active shift (`BEFORE` or `RUNNING`) with non-empty `other` adds `, at <other>` before the full stop when `events_known` is true.

## Text safety and bounded cost

- UTF-8 is checked strictly with `json_utf8_seq_len` in one forward pass per field (`lead_all_utf8`).
- Bytes `<= 0x20`, `0x7F`, and `json_utf8_hidden` signs (except `U+200D` and `U+FE0F` accepted by `json_utf8_in_emoji`) collapse to a single space; leading and trailing spaces are dropped.
- Text that exceeds its room ends in `…` (`U+2026`) at a complete code-point / emoji cluster boundary (never splitting UTF-8 bytes, ZWJ sequences, VS16, keycaps, skin tones, tag sequences, flag pairs, or combining marks).
- Times, place, day words, and the trailing full stop are budgeted before event names (`LEAD_PLACE_BYTES = 96`, `LEAD_TIME_BYTES = 48`, `LEAD_DAY_BYTES = 80`).
- Each line is written independently into `room`, so a long value in one cell never cuts another cell.
- Every scan is linear with no backtracking:
  - `lead_in_emoji` copies at most 16 bytes (`LEAD_EMOJI_BACK = 8` before `place`) before calling `json_utf8_in_emoji`.
  - `lead_put_clean` advances `place` by `step >= 1` on every iteration and stops as soon as cleaned output exceeds `room`.
  - `lead_is_modifier` scans a fixed 5-entry combining-range table.
