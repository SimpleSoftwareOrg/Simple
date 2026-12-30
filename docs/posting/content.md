# Event content for posting and where its master lives

*Design note for issue 311. `venue.calendar` content, `venue.calendar_content`, `calendar_view`, and `outside/d1` mirroring exist; see end for gaps.*

## 1. Context

Today `venue.calendar` mirrors only the event core, name, slug, brand, flags, kind, status and series.
That is enough for listings and reservations, but not enough to draft a post about an event.
The website database holds nine extra content fields per event (`plan/wave2/d1.md` §5.1 leaves them out today).

In Simple's event model (`lib/rt/evcontract/evcontract.h`):
- The event head is 32 bytes (`EV_HEAD_BYTES`).
- The fixed part is at most 256 bytes (`EV_MAX_FIXED_BYTES`).
- A payload is at most 65,504 bytes (`EV_MAX_PAYLOAD_BYTES`), aligned to 8 bytes.
- Each catalog entry has one optional variable tail: `EV_TAIL_TEXT` or `EV_TAIL_RECORDS` (`lib/rt/evdecl/evdecl.h`).
- Existing `venue.calendar` entries live at indices 0..24 (kinds 4096..4120). Existing entries do not change shape.

## 2. Content fields and catalog entries

All new content rides in three new input-and-fact entry pairs appended to `systems/venue/calendar/catalog` at indices 25..30 (kinds 4121..4126),
plus `calendar.content_answered` at index 31 (kind 4127).
Splitting text, tickets and images into three pairs lets each change independently without rewriting the other two.
Every pair is `EV_EXTERNAL` so Outside can send inputs and Venue can emit facts.

| Source key | Meaning | Bound (bytes) | Form | Entry pair (input / fact) |
|---|---|---|---|---|
| `djs` | Artist names, `\n`-separated UTF-8 | 1,024 (<= 16, <= 64 B ea.) | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `description_en` | Full description, EN, UTF-8 | 4,096 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `description_bg` | Full description, BG, UTF-8 | 8,192 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `short_description_en` | Short teaser, EN, UTF-8 | 512 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `short_description_bg` | Short teaser, BG, UTF-8 | 1,024 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `dress_code` | Dress code note, EN, UTF-8 | 256 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `dress_code_bg` | Dress code note, BG, UTF-8 | 512 | `EV_TAIL_TEXT` | `put_content` / `event_content_set` |
| `ticket_type[]` | Two-language name, price, per person/couple | 208/row, max 16 (3,328) | `EV_TAIL_RECORDS` | `put_tickets` / `event_tickets_set` |
| `event_image[]` | Variant, public HTTPS address, order | 296/row, max 16 (4,736) | `EV_TAIL_RECORDS` | `put_images` / `event_images_set` |

All entry names carry the `calendar.` prefix (for example, `calendar.put_content` and `calendar.event_content_set`).

No field needs a sequence of part events or a blob named by hash.
The largest text tail is 15,616 bytes, far under the 65,504-byte payload cap, so one event keeps all text fields atomic.
Bulgarian bounds are 2x English bounds because Cyrillic takes 2 bytes per letter in UTF-8.

Why these bounds:
- `djs` (1,024 B): typical lineup is 1..4 names (~60 B); 16 names covers a large showcase.
- `description_en` (4,096 B) / `description_bg` (8,192 B): about 600 words per language, enough for a full post without bloating the log.
- `short_description_en` (512 B) / `short_description_bg` (1,024 B): 1..2 teaser sentences for cards and previews.
- `dress_code` (256 B) / `dress_code_bg` (512 B): a short rule phrase in each language.
- `ticket_type[]` (16 rows): covers early bird, regular, door, table, VIP and couple variants.
- `event_image[]` (16 rows): covers multiple variants and gallery images per event.

### Fixed parts and tail records

| Struct | B | Fields (`offset: type name`) |
|---|---:|---|
| `calendar_put_content` / `_event_content_set` | 40 | `0: u8 event_id[16]`, `16..29: 7 x u16 *_bytes`, `30: u16 cut_fields`, `32: u8 reserved[8]` |
| `calendar_put_tickets` / `_event_tickets_set` | 24 | `0: u8 event_id[16]`, `16: u8 count` (0..16), `17: u8 cut` (0..1), `18: u8 reserved[6]` |
| `calendar_ticket_row` | 208 | `0: i64 price`, `8: u8 per_couple`, `9: u8 en_len`, `10: u8 bg_len`, `11: u8 res[5]`, `16: name_en[64]`, `80: name_bg[128]` |
| `calendar_put_images` / `_event_images_set` | 24 | `0: u8 event_id[16]`, `16: u8 count` (0..16), `17: u8 cut` (0..1), `18: u8 reserved[6]` |
| `calendar_image_row` | 296 | `0: u16 order`, `2: u8 var_len`, `3: u8 res`, `4: u16 url_len`, `6: u8 pad[2]`, `8: char variant[32]`, `40: char url[256]` |

Every struct is 8-byte aligned with explicit padding and zero-filled reserved bytes.
`cut_fields` in `calendar_event_content_set` is a bitmask: bits 0..6 correspond to the seven text fields in table order; bits 7..15 stay zero.
`price` is non-negative minor units (EUR cents; 0 means free). Multi-currency is listed in §8.

## 3. Image references only

Image bytes never enter an event, the raw event file, the selector state or the blob store.
An image entry stores only metadata:
- `variant`: ASCII slug up to 32 bytes (examples: `portrait`, `landscape-text`, `square`).
- `url`: public HTTPS address up to 256 bytes (invented example: `https://media.club.example/events/<uuid>/portrait.jpg`).
- `order`: `uint16_t` sort key (0..65,535).

Bounds:
- At most **16 images** per event.
- At most **256 bytes** per public address (non-empty, ASCII `0x21..0x7E`, starts with `https://`).
- At most **32 bytes** per variant name (ASCII `a-z`, `0-9`, `-`).

A formatter passes these addresses to the posting adapter as references.
If a downstream service needs image bytes, an outside driver fetches them directly from the public address without routing bytes through the event host.

## 4. Values over the bound

The event is never dropped because a content field is too long or a list has too many items.
Outside (`d1_parse`) mirrors the event, cuts or drops what exceeds the bound, and marks the field as cut.

| Field kind | Rule when over the bound |
|---|---|
| Text fields | Cut at a valid UTF-8 boundary within the byte bound. Set that field's bit in `cut_fields`. |
| `djs` | Strip `\n` inside each name, cut names past 64 B on UTF-8, stop at 16 names or 1,024 B. Set `djs` bit. |
| `ticket_type[]` | Keep first 16 rows. Cut names past 64 B (EN) or 128 B (BG) on UTF-8. Set `cut = 1`. |
| `event_image[]` | Keep up to 16 valid rows. Drop rows with overlong URL or variant (never cut a URL). Set `cut = 1`. |

A truncated URL points nowhere, so dropping the row and marking the list cut is safer than storing a broken link.
If any row in `event_image[]` has a non-`https://` scheme or control bytes, drop it and set `cut = 1`.

Where the mark lives and how it is checked:
- In the log: `cut_fields` (bits 0..6) in `calendar.event_content_set`, `cut` (0..1) in `calendar.event_tickets_set` and `calendar.event_images_set`.
- In state: the content selector combines them into one `uint16_t cut_mask` per event (bits 0..6 for texts, bit 7 `CUT_TICKETS`, bit 8 `CUT_IMAGES`).
- Exposed by: `venue_calendar_content_cut(content, event_id)` (see §7).
- Gate rule: a draft builder may still build a preview draft from a cut event, but must flag which fields are cut.
  A draft whose source event has any cut bit set for a field used by that draft **cannot be approved**
  (see [records.md](records.md) §3: refused with `editorial.rejected`, reason `CUT_FIELD`).
  The approval check rejects it until the source value on the website fits the bound and the next sync clears the bit.

## 5. Where the master lives

The website database stays the master of events, series, descriptions, tickets and image references.
Simple remains a read-only mirror of event content, just as `plan/wave2/d1.md` specifies today.

For Simple to become the master of events later (not decided here), all of the following would have to exist:
1. A write path and push state machine for events and series, matching `reservations` (`CHECK` before `PUSH`, retries, backoff, conflict handling, idempotency).
2. Authoring tools and validation for creating, editing, publishing, hiding and cancelling events, series, brands, bilingual text and ticket tiers.
3. An image upload and hosting pipeline outside the event host (object store, CDN URLs, variant generation, orphan cleanup).
4. Schema ownership and migration rules for replacing the website's `event`, `event_series` and JSON `data` columns.
5. Access control, approval and audit rules for staff who publish changes to the live website.
6. A website read or sync contract (push to D1, webhook or read API) plus a cutover and rollback plan.
7. A policy for partial failure when Simple has accepted an event edit that the website has not yet received.

## 6. Compatibility and log size

Every catalog change is additive and rollback-safe under the one-way shape check (`docs/architecture.md` §6.4):
- Entries 0..24 in `systems/venue/calendar/catalog` stay untouched (no changed struct, field, range or name).
- Six new entries append at indices 25..30 (`calendar.lock` grows only at the end).
- `outside.foreign` appends matching foreign entries for the new kinds.
- Only new kinds are routed between Outside and Venue; no known kind gains a route into a known system.
- Systems that do not build posts (such as Money) receive no routes for the new kinds.
- Result: one PR, `oneway=no` in both `club_shape_test` and `.github/ci/shape.sh`.

Existing `cal` idempotence applies: if a 10-minute D1 poll returns identical content, tickets or images, `cal` emits nothing.
Steady-state log growth for unchanged events is therefore 0 bytes per poll.

### Stored bytes per event (raw event file `EVENT` records)

Each `EVENT` record in the raw event file takes `48 + round8(payload_bytes)` bytes (`lib/rt/rawfile/README.md`).
Cross-system `RECEIVED` records add 16 origin bytes per routed copy in format 1, or 72 bytes total as a reference in format 2.
The table below counts `EVENT` records for one initial import of an event: "Facts" is Venue's 4 (before) or 7 (after) fact events;
"Input + fact" doubles that to include Outside's matching input events.

Assumptions for a typical event: 24 B name, 30 B slug, 60 B `djs`, 400 B `description_en`, 800 B `description_bg`,
120 B `short_description_en`, 240 B `short_description_bg`, 40 B `dress_code`, 80 B `dress_code_bg` (1,740 B text tail),
2 ticket tiers, and 3 image references.

| Event | Before (facts) | After (facts) | Before (in + fact) | After (in + fact) | Delta (in + fact) |
|---|---:|---:|---:|---:|---:|
| Typical (1 event) | 368 B | 3,648 B | 736 B | 7,296 B | +6,560 B |
| Largest allowed (1 event) | 424 B | 24,336 B | 848 B | 48,672 B | +47,824 B |
| Typical (1,000 events) | 368,000 B | 3,648,000 B | 736,000 B | 7,296,000 B | +6,560,000 B |
| Largest allowed (1,000 events) | 424,000 B | 24,336,000 B | 848,000 B | 48,672,000 B | +47,824,000 B |

Breakdown of new fact records:
- Typical: `content` 1,832 B (`48 + round8(40 + 1,740)`), `tickets` 488 B (`48 + 24 + 2*208`), `images` 960 B (`48 + 24 + 3*296`) = 3,280 B.
- Largest: `content` 15,704 B (`48 + 40 + 15,616`), `tickets` 3,400 B (`48 + 24 + 16*208`), `images` 4,808 B (`48 + 24 + 16*296`) = 23,912 B.

For 1,000 typical events imported once, the raw event file grows by ~6.56 MB (facts + inputs).
Even if every one of 1,000 events hit every bound simultaneously, growth is ~47.8 MB once.
Edits append only the changed pair (content, tickets or images), not all three.

Note on connector paging: `D1_OP_EVENTS` currently selects 50 rows per page (`systems/outside/d1/d1_request/src/d1_request_sql.c`)
against `OUTCALL_ANSWER_MAX = 1,048,576`. With worst-case UTF-8 JSON escaping, full content rows should be pulled in a separate
operation or smaller page size (see §8).

## 7. Selectors and `calendar_view`

Keep `venue_calendar_calendar` unchanged at 95,312 bytes (`_Static_assert` in `systems/venue/shared/venue_calendar/venue_calendar.h`).
Add a separate shared selector `venue.calendar_content` that folds the three new fact kinds.
Existing readers of `venue.calendar` do not pay for content memory they never read.

Memory note: 512 dense full-size content slots would need ~12.1 MB of static RAM (`512 * (15,616 + 3,328 + 4,736)`).
A smaller window of 64 events would take ~1.5 MB; see §8.

### Selectors a formatter needs

All selectors are pure functions taking `const venue_calendar_content *`, returning NULL or 0 for unknown events or NULL arguments:

| Function | Returns |
|---|---|
| `venue_calendar_content_of(state, event_id)` | Pointer to stored texts (`core_str_t`), `cut_fields`, presence flag; NULL if absent. |
| `venue_calendar_content_djs(state, event_id, out, cap)` | Count of DJ names written into `core_str_t out[cap]`, in lineup order. |
| `venue_calendar_content_tickets(state, event_id, out, cap)` | Count of `calendar_ticket_row` entries copied, in tier order. |
| `venue_calendar_content_images(state, event_id, out, cap)` | Count of `calendar_image_row` entries copied, sorted by `order`. |
| `venue_calendar_content_image_by_variant(state, event_id, variant)` | First row matching `variant` by lowest `order`; NULL if absent. |
| `venue_calendar_content_cut(state, event_id)` | Combined `u16 cut_mask` (bits 0..6 texts, 7 tickets, 8 images); 0 if clean or absent. |

### What `calendar_view` shows

The three existing tools (`list_upcoming_events`, `find_events`, `list_series`) keep their current wire output byte for byte.
No existing caller breaks.

Add one read-only tool `get_event_content` (row index 3 in `calendar_table`, taking `event_id`, answered via `calendar.content_answered`):
- Shows name, times, series, status, DJs, short and full descriptions (both languages), dress code (both languages),
  ticket tiers (price, per person or couple, both names), and image references (variant, order, public address).
- Shows a clear `cut_fields` line whenever `cut_mask != 0`, naming each cut field.
- Shows `(none)` for empty optional fields and `content not mirrored` if no content fact exists for that event yet.
- Invalid UTF-8 triggers the same error path as existing calendar reads (`the calendar holds text that is not valid UTF-8`).
- Respects the 24,000-byte text budget; if a maximal event exceeds it after formatting, the view marks it `truncated` instead of silently dropping bytes.

## 8. Open questions

1. **In-memory capacity of `venue.calendar_content`.**
   Options: (a) all 512 events (~12.1 MB static RAM); (b) 64 upcoming/recent events (~1.5 MB), older events only in the log.
   Built first as (b) with 64 slots, now **(a)**: only a removal frees a slot, so 64 slots would have filled up with past events, and
   new content would have been refused.
2. **D1 fetch operation.**
   Options: (a) extend `D1_OP_EVENTS` and shrink page size; (b) add `D1_OP_EVENT_CONTENT` with small pages (5..10 rows).
   Recommendation: **(b) new operation**, keeping schedule sync fast and isolating parse risk.
3. **Currency on `ticket_type`.**
   Options: (a) implicit EUR cents (matches `lib/fmt/euro` venue pricing); (b) add ISO 4217 `uint16_t currency` (978 EUR, 975 BGN).
   Recommendation: **(b) add `currency`** if the website still holds any BGN amounts; otherwise (a). Confirm website schema first.
4. **Image `variant` representation.**
   Options: (a) bounded ASCII string (32 B); (b) closed enum (`portrait`, `landscape-text`, `square`, ...).
   Recommendation: **(a) bounded string**, so new website variants need no catalog change.
5. **Cut-field approval scope.**
   Options: (a) block approval if any cut bit is set on the event; (b) block only if a field read by that draft is cut.
   Recommendation: **(b) field-level check** via `cut_mask` (refused with `CUT_FIELD`, [records.md](records.md) §3),
   so an unused cut field does not block a draft.
6. **Storage form for `djs`.**
   Options: (a) `\n`-separated text part inside `content`; (b) fourth entry pair `put_djs` / `event_djs_set` with 64 B records.
   Recommendation: **(a) text part**; switch to (b) only if DJ entries gain metadata such as links or handles.
7. **Image address form.**
   Options: (a) full `https://` address (256 B); (b) base URL on brand plus relative path.
   Recommendation: **(a) full address**, which handles external CDNs without coupling images to brand URLs.

## Built so far and open gaps


- §4: `systems/outside/d1` mirrors content, tickets, and images into `calendar.put_content`,
  `calendar.put_tickets`, and `calendar.put_images` through `d1_parse` and `d1_content` (`systems/outside/d1`).
- §6: `D1_OP_EVENT_CONTENT` (8) is built with page size 5 in `d1_parse`; `D1_OP_EVENTS` keeps `LIMIT 50`
  (`systems/outside/d1`).
- §6: `outside.foreign` carries `calendar.put_content`, `calendar.put_tickets`, and `calendar.put_images` (kinds
  4121, 4123, 4125); it does not yet carry kinds 4122, 4124, and 4126 (`systems/outside/foreign`).
- §7: `venue.calendar_content` holds 512 slots (12,144,648 bytes), one for every event of the calendar (`systems/venue/shared/venue_calendar_content`).
