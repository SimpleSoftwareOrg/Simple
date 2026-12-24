# posting_desk_json

Pure shared helper for `systems/posting` that builds and checks the compact JSON field object typed by a desk worker.
It depends only on `lib/base/core` and `lib/fmt/post` so `shared/posting_content`, `assist/desk_ask`,
`editorial/publications`, and `editorial/posting_ask` all call the same single builder.

## What it does

- `posting_desk_json_build` writes the compact JSON object with keys `title`, `short_text`, `body_text`,
  `event_date`, `event_time`, `lineup`, `dress_code`, and `ticket_note`. Empty sources are omitted.
  `event_url` is omitted until event links are recorded in the catalog.
- Every text byte is decoded as strict UTF-8. Every character passes except control characters (`\n` and `\t` pass),
  `0x7F` and the marks that turn text around (U+202A to U+202E, U+2066 to U+2069). This does not use the desk's key
  table, so the desk may still refuse a text that passes here (`systems/desk/work/content_bind/README.md`).
- Refused characters are counted once per code point, and invalid UTF-8 bytes are counted one by one, across all
  emitted fields, even past byte 8,192.
- `first_field` points to the static ASCII literal name of the first field holding an untypeable character, never text.
- `posting_desk_json_format_wait_note` formats a metadata-only note for `editorial.pub_waits_person` (counts, field name,
  or rule sentence only, never post text).
- `posting_desk_json_format_untypeable` formats `"bad_content: text not typeable (<N> character[s])"` for `desk_ask`.

## Limits and failure cases

- Output object bound: 8,192 bytes (`POSTING_DESK_JSON_TEXT_MAX`). Over the bound returns `POSTING_DESK_JSON_TOO_LONG`.
- Untypeable characters or invalid UTF-8 take priority over length and return `POSTING_DESK_JSON_UNTYPEABLE`.
- Ticket rows are capped at 16 (`POSTING_DESK_JSON_TICKETS_MAX`).
- `posting_desk_json_build` returns `POSTING_DESK_JSON_BAD_ARG` for null fields or output or zero capacity.
- `posting_desk_json_format_untypeable` and `posting_desk_json_format_wait_note` return 0 for a null buffer or zero
  capacity. A null result with zero images writes an empty string and returns 0; with images the image note is formatted
  even if the result is null.
- The writer helpers `posting_desk_json_begin` through `posting_desk_json_close_tickets` return nothing and expect a
  non-null writer and valid output storage. `posting_desk_json_finish` returns `POSTING_DESK_JSON_TOO_LONG` when the
  capacity is zero or too small.
- All dates outside years 1970..2199, invalid month/day/hour/minute values, and impossible calendar days are omitted.
- No allocation, no mutable static data, no I/O.

## Tests

- `posting_desk_json_test` checks field assembly, typeability counts, the 8,192-byte bound, bad arguments and the ticket cap.
- `posting_desk_json_audit_bound_test` pins exact 8,192 and 8,193 byte output with escapes, untypeable priority, counts past the bound and small capacity.
- `posting_desk_json_audit_utf8_test` covers each invalid UTF-8 form and first_field output order.
- `posting_desk_json_audit_escape_test` covers quote, backslash, tab and newline escaping.
- `posting_desk_json_audit_tickets_test` covers 16 kept rows, 17 dropped rows and null or zero rows.
- `posting_desk_json_audit_dates_test` covers year, month, day and time edges and end-time omission.
- `posting_desk_json_audit_format_test` covers message text, singular and plural forms, buffer limits and null or zero capacity.
- `posting_desk_json_audit_api_test` covers bad arguments, empty fields, writer helpers and small capacity.
- `posting_desk_json_fuzz` fuzzes build, date and ticket shapes, bad arguments and both formatters.
