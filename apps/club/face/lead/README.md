# lead

Pure helper that builds the opening words for the "Tonight" page of the club face. It reads nothing, stores nothing, allocates nothing, and has no clock or events.

## Public API (`lead.h`)

- `lead_write(const lead_facts *facts, lead_words *words)` returns `lead_result`:
  - `LEAD_DONE` (0)
  - `LEAD_ERR_NULL` (1): `facts` or `words` is `NULL`
  - `LEAD_ERR_EVENTS` (2): `count > LEAD_EVENTS_MAX` (8)
  - `LEAD_ERR_SHIFT_EVENT` (3): `shift.event != LEAD_NO_EVENT` and `shift.event >= count`
  - `LEAD_ERR_UTF8` (4): invalid UTF-8 or non-empty `core_str_t` with `ptr == NULL`
- `lead_write_into(const lead_input *input, lead_output *output)` runs the same logic with caller-owned output slices and a `lead_event_reader` callback so callers with a 512-byte stack frame limit can call it without holding `lead_facts` or `lead_words` on one frame.
- On every refusal (when `words != NULL`), `name`, `first`, and `second` are empty, `event` is `LEAD_NO_EVENT`, and `words->result` holds the refusal code.
- Buffer sizes in `lead_words`: `name[200]`, `first[260]`, `second[260]`, each NUL-terminated.

## Leading event

1. Running (`is_running && !is_over`): the one matching `shift.event`, else the first running event.
2. Otherwise: the first event that is neither running nor over.
3. Otherwise: `LEAD_NO_EVENT`.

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
| calendar not read | empty | `The events of tonight could not be read just now.` | shift if `BEFORE`, `RUNNING`, or `OVER`; else empty |

- Missing parts are omitted with their connecting words (`Open now.`, `Tonight from 22:00.`, `Tonight until 05:00.`, `Tonight.`, `You work until 05:00.`, `You work 01:00 to 05:00.`, `You: Bar 2.`, `You work tonight.`).
- `"You do not work tonight."` appears only for `LEAD_SHIFT_NONE`.
- Further events that are not over (including `events_left`) add ` One more event tonight.` or ` N more events tonight.` after `first`.
- An active shift (`BEFORE` or `RUNNING`) attached to another event adds `, at <event>` before the full stop when `events_known` is true.

## Text safety and bounded cost

- UTF-8 is checked strictly with `json_utf8_seq_len` in one forward pass per field (`lead_text_valid_utf8`).
- Bytes `<= 0x20`, `0x7F`, and `json_utf8_hidden` signs (except `U+200D` and `U+FE0F` accepted by `json_utf8_in_emoji`) collapse to a single space; leading and trailing spaces are dropped.
- Text that exceeds its room ends in `…` (`U+2026`) at a complete code-point / emoji cluster boundary (never splitting UTF-8 bytes, ZWJ sequences, VS16, keycaps, skin tones, tag sequences, flag pairs, or combining marks).
- Times, place, day words, and the trailing full stop are budgeted before event names (`LEAD_PLACE_BYTES = 96`, `LEAD_TIME_BYTES = 48`, `LEAD_DAY_BYTES = 80`).
- Every scan is linear with no backtracking:
  - `lead_text_in_emoji` copies at most 16 bytes (`LEAD_EMOJI_BACK = 8` before `place`) before calling `json_utf8_in_emoji`.
  - `lead_text_put_clean` advances `place` by `step >= 1` on every iteration and stops as soon as cleaned output exceeds `room`.
  - `lead_text_is_combining` scans a fixed 5-entry range table.
  - Event loops run over at most `LEAD_EVENTS_MAX` (8) entries.
