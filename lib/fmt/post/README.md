# lib/fmt/post

Pure formatters that turn one event content view and one channel limits view into post text, a short title, and chosen
image references. No allocation, no clock, no random source, no I/O, no mutable static state.

## Dependencies

- `//lib/base/core:core` (`core_str_t`)
- `//lib/fmt/jutf8:jutf8` (`json_utf8_seq_len`)

## Functions

| Function | Purpose |
|---|---|
| `post_format_text(event, limits, out, cap)` | Formats event text in `POST_LANG_EN` (1) or `POST_LANG_BG` (2) up to `text_max_bytes` |
| `post_format_title(event, limits, out, cap)` | Formats a short title `<name> - <DD> <Mon> <YYYY>` up to `title_max_bytes` |
| `post_pick_images(event, limits, out, cap)` | Picks image rows by `accepted_variants` preference order, then ascending `order` |

Outputs are raw UTF-8 bytes with no trailing NUL terminator. `result.length` gives the exact byte count written.

## Bounds and cut mask

Field bounds match `docs/posting/content.md` and `systems/venue/calendar/catalog/calendar_catalog.h`:

| Field | Max | Cut bit |
|---|---|---|
| `name` | 56 B | none |
| `djs` | 1,024 B (at most 16 names, 64 B each, `\n`-separated) | bit 0 (`POST_CUT_DJS`) |
| `description_en` | 4,096 B | bit 1 (`POST_CUT_DESC_EN`) |
| `description_bg` | 8,192 B | bit 2 (`POST_CUT_DESC_BG`) |
| `short_description_en` | 512 B | bit 3 (`POST_CUT_SHORT_EN`) |
| `short_description_bg` | 1,024 B | bit 4 (`POST_CUT_SHORT_BG`) |
| `dress_code` | 256 B | bit 5 (`POST_CUT_DRESS_EN`) |
| `dress_code_bg` | 512 B | bit 6 (`POST_CUT_DRESS_BG`) |
| `tickets` | 16 rows (`post_ticket_row`, 208 B each; EN 64 B, BG 128 B) | bit 7 (`POST_CUT_TICKETS`) |
| `images` | 16 rows (`post_image_row`, 296 B each; variant 32 B, URL 256 B) | bit 8 (`POST_CUT_IMAGES`) |

- `cut_mask` bits 9..15 must be zero.
- `text_max_bytes` is measured in UTF-8 bytes; `0` or values above `8192` clamp to `POST_TEXT_OUTPUT_MAX` (8,192).
- `title_max_bytes` must be non-zero for `post_format_title`; values above `8192` clamp to `8192`.
- Caller output buffer `cap` must be at least the effective limit (or `limits->image_max` for images).

## Text layout

Parts appear in this fixed order when non-empty:

1. Name
2. Date (`<Weekday>, <DD> <Mon> <YYYY>, <HH>:<MM>`, weekday 0 = Monday .. 6 = Sunday)
3. Short description (`short_description_en` or `short_description_bg`)
4. Artists (`Lineup: ` or `Артисти: `, names joined by `, `)
5. Dress code (`Dress code: ` or `Дрескод: `)
6. Prices (`Tickets: ` or `Билети: `, rows joined by `; `, when `show_prices == 1`)

Separators: single `\n` between Name and Date; blank line `\n\n` before every later part. No trailing newline.
Price `0` formats as `Free` / `Безплатно`. Positive prices format as `<euros>.<cc> EUR / person` or `/ couple`
(`/ човек` or `/ двойка` in Bulgarian). Empty ticket names omit the label and show only the price phrase.

### Example (English)

```
Night Session
Fri, 15 May 2026, 23:00

Late-night showcase with resident selectors.

Lineup: DJ Nova, DJ Kestrel

Dress code: Smart casual

Tickets: Early bird: 15.00 EUR / person; Couple pass: 25.00 EUR / couple; Guest list: Free
```

### Example (Bulgarian)

```
Night Session
Пет, 15 май 2026, 23:00

Късна вечер с резидент артисти.

Артисти: DJ Nova, DJ Kestrel

Дрескод: Елегантно облекло

Билети: Ранен билет: 15.00 EUR / човек; Двоен билет: 25.00 EUR / двойка; Списък: Безплатно
```

## Drop and cut rules

When formatted text exceeds the channel limit, present parts are dropped in this order (lowest priority first):

1. Dress code (`POST_PART_DRESS`)
2. Prices (`POST_PART_PRICES`)
3. Artists (`POST_PART_DJS`)
4. Short description (`POST_PART_SHORT`)
5. Date (`POST_PART_DATE`, only when Name is present)

Dropped bits are recorded in `result.dropped_parts`. Absent parts are never marked dropped. If the single remaining
part still exceeds the limit, it is cut at the largest valid UTF-8 character boundary within the limit and
`result.truncated` is set to `1`.

For `post_format_title`, if `<name> - <DD> <Mon> <YYYY>` exceeds `title_max_bytes`, the date is dropped
(`POST_PART_DATE`). If the remaining part still exceeds the limit, it is cut on a UTF-8 character boundary and
`result.truncated` is set to `1`.

## Image choice

`post_pick_images` iterates `accepted_variants[0..accepted_count)` in preference order. For each variant it picks all
unpicked matching rows sorted by ascending `order` (ties keep lower input index), stopping at `limits->image_max`.
Duplicate entries in `accepted_variants` never emit the same row twice.

Each image row must have a non-empty ASCII variant slug (`a-z`, `0-9`, `-`, max 32 B) and an `https://` URL (ASCII
`0x21..0x7E`, 9..256 B).

If `require_variant == 1` and zero images are picked, or if `count < image_min`, `missing_variant` is set to `1` and
the result is `POST_UNAPPROVABLE` with `POST_REASON_MISSING_VARIANT` (unless `POST_CUT_IMAGES` also fired, in which
case `reason` is `POST_REASON_CUT_FIELD` and `missing_variant` remains `1`).

## Failure and unapprovable codes

| Code | Meaning |
|---|---|
| `POST_OK` (0) | Built cleanly and approvable (`approvable == 1`) |
| `POST_UNAPPROVABLE` (1) | Preview built, cannot be approved; inspect `reason` and `cut_fields_used` / `missing_variant` |
| `POST_ERR_ARG` (2) | NULL required pointer, bad language/flag, zero title cap, `image_min > image_max`, or required empty variants |
| `POST_ERR_BOUND` (3) | Field length, DJ count/length, ticket/image/variant count, price, `per_couple`, or `cut_mask` out of bound |
| `POST_ERR_UTF8` (4) | Invalid UTF-8 in any event text or ticket name field |
| `POST_ERR_DATE` (5) | Year outside 1970..2199, invalid month/day (leap-year aware), hour > 23, minute > 59, or weekday > 6 |
| `POST_ERR_IMAGE` (6) | Bad variant slug characters or empty/non-`https://`/non-printable-ASCII URL |
| `POST_ERR_SPACE` (7) | Caller output buffer `cap` is smaller than the effective limit or `image_max` |

In `post_format_text`, `cut_mask` marks the result `POST_UNAPPROVABLE` (`POST_REASON_CUT_FIELD`) only when a cut bit
for a field read by that call is set: `DJS`, the requested language's `SHORT` and `DRESS`, and `TICKETS` when
`show_prices == 1`. Unused cut bits (such as `DESC_EN`, `DESC_BG`, `IMAGES`, or the other language's fields) do not
block approval. `post_format_title` uses only `name` and date, so it ignores `cut_mask`.
