# posting_page

Pure helper for building `posting.waiting` data rows (`posting_columns_waiting`) from plain values gathered by
`editorial.posting_view` and the `posting_parts` spans recorded by `posting_view_fill_wait_row`. Holds no state,
depends on no event module, and never allocates.

Also holds pure helpers moved unchanged from `editorial.posting_view`: `posting_page_fill_text_line`,
`posting_page_put_held_back`, `posting_page_old_post_stays`, `posting_page_put_taken_down`,
`posting_page_say_changed_setup`, `posting_page_put_answer_words`. A post gets a yes (`can_approve` 1) only when the real `approve` accepts it and every action advised in `step`, the list, `refused:`, or `online:` is `approve` (or `edit` when the writer marked `"approve this new text"`). Only `posting.show` decides and carries `can_approve`. `posting.waiting` only says what waits, using `"Needs a look"` instead of `"Needs a yes"`.

## Waiting rows

- `posting_page_build_wait`: fills one `posting_columns_waiting` from a `posting_page_wait_row` and the
  `posting_view_buf` written by `posting_view_fill_wait_row` for that item.
  - `needs` comes from `POSTING_PART_REASON`, else from `approval_words_refuse` when `refuse_post` and `refuse_found`
    are given (for a draft that cannot go out, with `step` extracted from the advice sentence when `DO` is empty),
    falling back to `posting_columns_state_waiting(state)`.
  - `step` comes from `POSTING_PART_DO`; omitted when empty (unless filled by `posting_page_refuse_step`).
  - `leaves` is `plan.leaves.utc` (the time when only this post is approved) and `leaves_words` keeps `POSTING_PART_PROPOSED`
    (both times when the week batch gives both); when no proposal is present and `due_moment.utc > 0`, `leaves` is
    `due_moment.utc` and `leaves_words` uses `posting_when_put_time`.
  - `night` uses `words_shown_day(start_utc, base_offset_s)` (`lib/view/words`, 07:00 local rule). Omitted when no
    post or `start_utc <= 0`.
  - `picture` and `picture_state` resolve the first non-empty variant name via `posting_content_picture_out`
    (1 with address, 2 unshowable, 0 none).
  - `lang` uppercases the two ASCII letters when present.
  - `test` compares `posting_route_account_of` with `EDITORIAL_ACCOUNT_TEST`.
- `posting_page_fill_wait`: runs once per `rows_prepare` / `rows_fill_asked` pass over the pre-chosen items (at most
  40). Each row is measured with a counting builder before writing; rows stop before exceeding `ROWS_TAIL_MAX`
  (reserving 23 bytes for `rows_rest` when more rows remain). Never cuts a row and never calls `rows_restore`.

## One row for each post

`posting_page_dedup_list` keeps the row with the highest `DEDUP_RANK_*` of a post. `posting_page_id_mix` spreads the post ids over the table,
with the first three primes of XXH32; `posting_left` uses it too.

## Bounds

- `posting_page_put_picture` scans at most `EDITORIAL_IMAGES_MAX` variant slots of `EDITORIAL_IMAGE_NAME_BYTES`.
- `posting_columns_channel_words` and `posting_columns_beginning` run in a single bounded forward pass.
- No search scans row text: `REASON`, `DO`, `PROPOSED`, `STATE`, `AFTER`, `HASH`, `BUTTON`, `PLACE` and `WRITTEN` are
  O(1) span reads from `posting_parts`.
- The backing buffers pointed to by `posting_page_room` and `posting_page_show_room` live in caller scratch so stack
  frames stay under 512 bytes.

## Show rows

- `posting_page_build_show`: fills the caller's `posting_columns_show` (`dest`) from a `posting_page_show_input` and
  the sheet written once by `posting_view_show_sheet` (with `parts`), and sets `room->picture_count`,
  `room->place_count` and `room->place_total`.
  - Shared item fields (`title`, `night`, `leaves`, `leaves_words`, `picture`, `picture_state`, `lang`, `test`,
    `can_approve`, `id`, `post`, `open`, `pub`) are built by the same `posting_page_put_shared_item` helper used by
    `posting_page_build_wait`.
  - `needs` comes from `POSTING_PART_REASON`, else from the first `cannot go out: ` sentence before `text:` (then that
    sentence is not repeated as a `cannot_go_out` note); `step` comes from `POSTING_PART_DO` with no fallback.
  - `state_says`, `goes_to`, `button`, `deed_words`, `written`, `hash` come from `POSTING_PART_STATE`,
    `POSTING_PART_PLACE`, `POSTING_PART_BUTTON`, `POSTING_PART_AFTER`, `POSTING_PART_WRITTEN`, `POSTING_PART_HASH`.
  - `day` is the local day of `event_start_utc` (`rules_utc_to_local` and `rules_day_from_ymd`, UTC when no zone is
    set); `starts` and `ends` come from `posting.content`.
  - `prices` formats tickets via `room->get_ticket` (or `input->tickets`) in order (`name_en`, else `name_bg`, else
    `Ticket N`), cleaning bytes `< 0x20` or `0x7F` (including line breaks) inside each name to spaces, money from
    `face_words_money` (negative clamped to 0), `" for two"` when `per_couple != 0`, joined by `"\n"`, up to
    `POSTING_PAGE_PRICES_MAX` (3,232 bytes = `16 * (200 + 2)`), cut only between tickets with `"\nand N more"` (or
    `"and N more"` when none fits). Any cut, overflow, missing ticket reader with `ticket_count > 0`, or
    `ticket_count > 16` sets bit 32 (`POSTING_COLUMNS_UNREAD_PRICES`). An event with `ticket_count == 0` leaves
    `prices` empty without bit 32; when the post text then names an amount (`posting_columns_names_amount`),
    `posting_page_said_walk` emits note `price` (`price: the text names an amount, the calendar has no prices`).
  - `text` is passed unchanged (up to 8,192 bytes); raw bytes including tabs, zero-width signs, newlines, control bytes
    and invalid UTF-8 are preserved in the row tail (`rows_data_text`), while JSON rendering follows `rows_words`.
  - `posting_page_fill_pictures_and_places` runs after `posting_columns_put_show` writes `dest` (and its
    `item.picture`) into the builder, so resolving picture addresses through `room->wait.picture` into
    `room->pic_addr` never overwrites `dest->item.picture`. Each picture is built with `posting_page_build_one_picture`
    (at most 4, in post order, with unique ids derived from `post_id` XOR `(slot + 1)`).
  - Each place is built with `posting_page_build_one_place` via `room->get_place` (or `input->places`), writing
    channel names into `room->place_chan` (at most 16 publications in the order returned by `publications_by_post`,
    with `since` in UTC seconds).
  - `deed`: `APPROVAL_WORDS_GOES_OUT` / `APPROVAL_WORDS_NEEDS_SCHEDULE` -> 1 (`NEW`), `APPROVAL_WORDS_CHANGES` -> 2
    (`CHANGE`), `APPROVAL_WORDS_DOES_NOTHING` -> 3 (`BY_HAND`), `APPROVAL_WORDS_NOT_ASKED` / `APPROVAL_WORDS_CANNOT` -> 0.
  - `channel_state`: 0 (omitted) when unknown (`has_desc == 0 && has_set == 0`), 5 disabled (`enabled == 0` or
    `pub_disabled != 0`), 4 by hand (`posting_content_by_hand`), 3 stopped (`pub_stopped != 0`), 2 off
    (`switched_off != 0`; `EDITORIAL_ACCOUNT_TEST` is not off), else 1 on.
  - `can_delete` is not covered by the content hash, so a page that shows it has to compare it again before it acts on a yes.
  - `unread`: sets `POSTING_COLUMNS_UNREAD_GOES_TO`, `POSTING_COLUMNS_UNREAD_LEAVES`, `POSTING_COLUMNS_UNREAD_BUTTON`,
    `POSTING_COLUMNS_UNREAD_DEED` and `POSTING_COLUMNS_UNREAD_HASH` on sheet overflow or matching bits in
    `parts->twice`, `POSTING_COLUMNS_UNREAD_TITLE`, `POSTING_COLUMNS_UNREAD_DAY`, `POSTING_COLUMNS_UNREAD_STARTS` and
    `POSTING_COLUMNS_UNREAD_PRICES` when `has_event == 0`, `POSTING_COLUMNS_UNREAD_PICTURES` when
    `raw_image_count > 4`, `POSTING_COLUMNS_UNREAD_TEXT` when `text.len > 8192` or `built` alone exceeds
    `ROWS_TAIL_MAX`, and `POSTING_COLUMNS_UNREAD_HASH` when `can_approve != 0 && hash.len != 64`
    (`posting_columns_put_show` also checks lowercase hex validity).
- `posting_page_fill_show`: runs deterministically on both `rows_prepare` and `rows_fill_asked` passes without calling
  `posting_view_show_sheet` again. Writes the show row with `posting_columns_put_show`, then calls
  `posting_page_fill_pictures_and_places` to measure each picture and each place against `ROWS_TAIL_MAX`, dropping
  `places` first and emitting `rows_rest` for every omitted place.

### State fallback tables

Used when neither the post nor any of its publications waits in a `posting.waiting` group (post's own group first,
then present revision's publication, then first waiting publication):

| Publication state | Value | `posting_columns_state` |
|---|---:|---|
| (unknown / 0) | 0, >= 7 | 0 (omitted / falls through to post) |
| `EDITORIAL_PUB_DUE_STATE` | 1 | `POSTING_COLUMNS_STATE_PLANNED` (4) |
| `EDITORIAL_PUB_IN_FLIGHT_STATE` | 2 | `POSTING_COLUMNS_STATE_SENDING` (5) |
| `EDITORIAL_PUB_LIVE_STATE` | 3 | `POSTING_COLUMNS_STATE_POSTED` (6) |
| `EDITORIAL_PUB_FAILED_STATE` | 4 | `POSTING_COLUMNS_STATE_NOT_SENT` (8) |
| `EDITORIAL_PUB_UNKNOWN_STATE` | 5 | `POSTING_COLUMNS_STATE_NOT_SURE` (7) |
| `EDITORIAL_PUB_WAITS_PERSON_STATE`, by hand | 6 | `POSTING_COLUMNS_STATE_BY_HAND` (12) |
| the same, the answer is lost or the reason is not known | 6 | `POSTING_COLUMNS_STATE_NOT_SURE` (7) |
| the same, any other reason | 6 | `POSTING_COLUMNS_STATE_NEEDS_HELP` (23) |

| Post state | Value | `posting_columns_state` |
|---|---:|---|
| (unknown / 0) | 0, >= 7 | 0 (omitted) |
| `EDITORIAL_POST_DRAFT` (non-empty text) | 1 | `POSTING_COLUMNS_STATE_NEEDS_YES` (1) |
| `EDITORIAL_POST_DRAFT` (empty text) | 1 | `POSTING_COLUMNS_STATE_NO_TEXT` (18) |
| `EDITORIAL_POST_STALE_STATE` | 2 | `POSTING_COLUMNS_STATE_TEXT_OLD` (2) |
| `EDITORIAL_POST_APPROVED_STATE` | 3 | `POSTING_COLUMNS_STATE_NO_TIME_YET` (15) |
| `EDITORIAL_POST_SCHEDULED_STATE` | 4 | `POSTING_COLUMNS_STATE_PLANNED` (4) |
| `EDITORIAL_POST_REJECTED_STATE` | 5 | `POSTING_COLUMNS_STATE_TAKEN_BACK` (11) |
| `EDITORIAL_POST_WITHDRAWN_STATE` | 6 | `POSTING_COLUMNS_STATE_TAKEN_BACK` (11) |

### Show loop bounds

- `posting_page_build_prices`: at most `POSTING_PAGE_TICKETS_MAX` (16) tickets; `posting_page_more_bytes` formats a
  single suffix once per ticket.
- `posting_page_fill_show`: at most `POSTING_PAGE_NOTES_MAX` (40) notes, `POSTING_PAGE_PICTURES_MAX` (4) pictures and
  `POSTING_PAGE_PLACES_MAX` (16) places; re-walks at most once if a picture or place is dropped by `ROWS_TAIL_MAX`,
  setting `POSTING_COLUMNS_UNREAD_SENTENCE` (2048) before the second walk and capping written counts to those the walk
  was told. Notes are emitted before `pictures` and `places` so a long list of places cannot push a note out.
- `posting_columns_names_amount`: single forward pass in `posting_columns/src/posting_columns_amount.c` (no backtracking, fixed 7-token table).
- `posting_page_refuse_step`: scans `full` once for `". "`, checking a fixed table of 20 advice prefixes at each break.
- `show_scan_pubs` (in `editorial.posting_view`): O(1) lookup of the channel and the current revision's publication
  (no loop over older publications for the post's state).

Line reading, `pub ` formatting, search bounds and the table of sheet line beginnings live in `posting_page_said`.
