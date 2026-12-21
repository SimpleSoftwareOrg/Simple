# outside.d1 content

`d1_content` parses one row of the `D1_OP_EVENT_CONTENT` answer into `calendar.put_content`, `calendar.put_tickets`
and `calendar.put_images` payloads that satisfy `systems/venue/calendar/cal`'s checks. It is a pure helper library
called by `d1.parse`; it holds no state, does no I/O and allocates nothing.

## Fields and bounds

| Column | Entry / field | Bound | On over-bound or malformed |
|---|---|---|---|
| `id` | `event_id` (16 B UUID) | canonical lowercase UUID | row skipped (`d1_content_row_ok` is false) |
| `djs` | `put_content` part 0 | 1,024 B, <= 16 names, <= 64 B each, `\n`-joined | split on `,`, trim whitespace, drop empty, strip `\r`/`\n`, cut UTF-8 at 64 B, set bit 0 |
| `description_en` | `put_content` part 1 | 4,096 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 1 |
| `description_bg` | `put_content` part 2 | 8,192 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 2 |
| `short_description_en` | `put_content` part 3 | 512 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 3 |
| `short_description_bg` | `put_content` part 4 | 1,024 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 4 |
| `dress_code` | `put_content` part 5 | 256 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 5 |
| `dress_code_bg` | `put_content` part 6 | 512 B UTF-8, no NUL | cut UTF-8 (or empty if malformed/NUL/overlong), set bit 6 |
| `tickets` | `put_tickets` JSON string | 0..16 rows of 208 B | drop bad element, keep first 16, cut names on UTF-8, set `cut = 1` |
| `images` | `put_images` JSON string | 0..16 rows of 296 B | drop bad/overlong element, keep first 16, set `cut = 1` |

`tickets` and `images` arrive as JSON strings (how SQLite's `json_group_array` returns them in D1's `/query` API).
`null` or `""` means absent (`count = 0, cut = 0`); a non-string, overlong token or invalid JSON marks `cut = 1` with
`count = 0` and leaves the rest of the row mirroring.

## Ticket and image rules

- Ticket `price` must be an integer `>= 0`; otherwise the element is dropped and `cut = 1`.
- Website `per_person` maps to calendar `per_couple`: `true` or `1` gives `0` (per person); `false`, `0`, `null` or
  absent gives `1` (per couple). Any other value drops the element and sets `cut = 1`.
- Ticket `name_en` falls back to `name` when `name_en` is `null` or empty. `name_bg` stays empty when `null` or empty.
  Names over 64 B (EN) or 128 B (BG) are cut on a UTF-8 boundary and set `cut = 1`.
- Tickets are sorted by `sort_order` ascending; rows without `sort_order` follow rows with one, keeping input order
  on ties.
- Image `url` is `image_base` concatenated directly with `storage_path`, with no added or removed slash. Both the base
  and final URL must be 9..256 ASCII bytes (`0x21..0x7E`) starting with `https://`.
- Image `variant` must be 1..32 bytes of `a-z`, `0-9`, `-`.
- Image `order` defaults to the element's 0-based array index when `sort_order` is absent or `null`; otherwise it must
  be an integer `0..65535`. Images are sorted by `order` ascending.
- Without a valid `https://` `image_base`, `has_base` stays 0, `images` is ignored and `d1.parse` emits no
  `calendar.put_images` event.

## Files

| File | Content |
|---|---|
| `d1_content.h` | types, enums and public functions |
| `src/d1_content_part.h` | internal draft structs and helpers |
| `src/d1_content_text.c` | strict UTF-8 checks, prefix cutting and text fields |
| `src/d1_content_djs.c` | comma-separated DJ parsing, trimming and capping |
| `src/d1_content_tickets.c` | `tickets` JSON string parsing |
| `src/d1_content_images.c` | `images` JSON string parsing and base URL joining |
| `src/d1_content_row.c` | base check, row dispatch, sorting and packing |
| `tests/d1_content_test.c` | unit tests named after behaviour |
| `tests/d1_content_fuzz.c` | fuzz target enforcing every `cal` validity check |
