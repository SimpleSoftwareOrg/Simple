# venue.calendar_content

The shared content selector of Venue (`docs/posting/content.md` sections 7 and 8).
It folds `calendar.event_content_set`, `calendar.event_tickets_set`, `calendar.event_images_set` and
`calendar.event_removed` in its own state so `venue.calendar` stays 95,312 bytes.

| Part | Content |
|---|---|
| module / selector | `venue.calendar_content` (`venue_calendar_content_module`) |
| folds | `calendar.event_content_set`, `calendar.event_tickets_set`, `calendar.event_images_set`, `calendar.event_removed` |
| capacity | 512 events (`VENUE_CALENDAR_CONTENT_ROWS`), as many as `venue.calendar` holds (`cal_content.c` checks it at build time), 16 tickets and 16 images per event |
| state size | 12,144,648 bytes (`512 * 23,720 + 8`); a row that was never used is never touched |

## Selectors

All selectors return `NULL` or `0` for missing events or `NULL` arguments:

- `venue_calendar_content_of(state, event_id)`: returns the stored entry (texts, lengths, `cut_fields`, presence flags,
  ticket rows, image rows).
- `venue_calendar_content_djs(state, event_id, out, cap)`: splits `djs` on `\n` into `core_str_t` slices.
- `venue_calendar_content_tickets(state, event_id, out, cap)`: copies ticket rows in tier order.
- `venue_calendar_content_images(state, event_id, out, cap)`: copies image rows sorted by `order`.
- `venue_calendar_content_image_by_variant(state, event_id, variant)`: first row matching `variant` by lowest `order`.
- `venue_calendar_content_cut(state, event_id)`: combined `uint16_t` cut mask (bits 0..6 texts, bit 7 tickets, bit 8
  images).

## Failure cases and limits

A record with out-of-range lengths, counts, cut bits, negative ticket price, `per_couple` above 1, invalid variant or
address lengths, mismatched tail bytes, or when all 512 slots are used is ignored and increments `n_unapplied`.
Empty facts (zero text bytes for `event_content_set`, `count` 0 for `event_tickets_set` or `event_images_set`, with a
`NULL` or non-`NULL` tail pointer) are valid and clear that group's fields or rows, set its presence flag, store its
`cut_fields` or `cut`, and leave the other two groups untouched.
Removing an event (`calendar.event_removed`) clears its slot and decrements `n_entries`. Nothing else frees a slot: the content of a
past event stays readable as long as the calendar keeps the event, and because both tables have the same size, content is refused
only for an event that the calendar itself had no room for. A search ends after `n_entries` used slots.
`VENUE_CALENDAR_CONTENT_CAP` (64) is no limit of the table: only the invented days of the club's screen tests still count with it.
No image bytes are stored; images hold only variant, order and public HTTPS address references.
