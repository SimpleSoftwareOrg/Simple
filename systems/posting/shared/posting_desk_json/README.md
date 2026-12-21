# posting_desk_json

Pure shared helper for `systems/posting` that builds and checks the compact JSON field object typed by a desk worker.
It depends only on `lib/base/core` and `lib/fmt/post` so `shared/posting_content`, `assist/desk_ask`,
`editorial/publications`, and `editorial/posting_ask` all call the same single builder.

## What it does

- `posting_desk_json_build` writes the compact JSON object with keys `title`, `short_text`, `body_text`,
  `event_date`, `event_time`, `lineup`, `dress_code`, and `ticket_note`. Empty sources are omitted.
  `event_url` is omitted until event links are recorded in the catalog.
- Every text byte is decoded as strict UTF-8. Only the 97 printable characters (`0x20..0x7E`, `\n`, `\t`) pass.
- Characters outside those 97 and invalid UTF-8 sequences are counted across all emitted fields, even past byte 8,192.
- `first_field` points to the static ASCII literal name of the first field holding an untypeable character, never text.
- `posting_desk_json_format_wait_note` formats a metadata-only note for `editorial.pub_waits_person` (counts, field name,
  or rule sentence only, never post text).
- `posting_desk_json_format_untypeable` formats `"bad_content: text not typeable (<N> character[s])"` for `desk_ask`.

## Limits and failure cases

- Output object bound: 8,192 bytes (`POSTING_DESK_JSON_TEXT_MAX`). Over the bound returns `POSTING_DESK_JSON_TOO_LONG`.
- Untypeable characters or invalid UTF-8 take priority over length and return `POSTING_DESK_JSON_UNTYPEABLE`.
- Ticket rows are capped at 16 (`POSTING_DESK_JSON_TICKETS_MAX`).
- Null inputs or zero capacity return `POSTING_DESK_JSON_BAD_ARG`.
- All dates outside years 1970..2199 or invalid month/day/hour/minute values are omitted.
- No allocation, no mutable static data, no I/O.
