# posting_page

Pure helper for building `posting.waiting` data rows (`posting_columns_waiting`) from plain values gathered by
`editorial.posting_view` and the `posting_parts` spans recorded by `posting_view_fill_wait_row`. Holds no state,
depends on no event module, and never allocates.

Also holds pure helpers moved unchanged from `editorial.posting_view`: `posting_page_fill_text_line`,
`posting_page_put_held_back`, `posting_page_old_post_stays`, `posting_page_put_taken_down`,
`posting_page_say_changed_setup`, `posting_page_put_answer_words`.

## Waiting rows

- `posting_page_build_wait`: fills one `posting_columns_waiting` from a `posting_page_wait_row` and the
  `posting_view_buf` written by `posting_view_fill_wait_row` for that item.
  - `needs` comes from `POSTING_PART_REASON`, falling back to `posting_columns_state_long(state)`.
  - `step` comes from `POSTING_PART_DO`; omitted when empty.
  - `leaves` and `leaves_words` come from `plan` and `POSTING_PART_PROPOSED`; when no proposal is present and
    `due_moment.utc > 0`, `leaves` is `due_moment.utc` and `leaves_words` uses `posting_when_put_time`.
  - `night` uses `words_shown_day(start_utc, base_offset_s)` (`lib/fmt/eutime`, 07:00 local rule matching
    `calendar.upcoming`). Omitted when no post or `start_utc <= 0`.
  - `picture` and `picture_state` resolve the first non-empty variant name via `posting_content_picture_out`
    (1 with address, 2 unshowable, 0 none).
  - `lang` uppercases the two ASCII letters when present.
  - `test` compares `posting_route_account_of` with `EDITORIAL_ACCOUNT_TEST`.
- `posting_page_fill_wait`: runs once per `rows_prepare` / `rows_fill_asked` pass over the pre-chosen items (at most
  40). Each row is measured with a counting builder before writing; rows stop before exceeding `ROWS_TAIL_MAX`
  (reserving 23 bytes for `rows_rest` when more rows remain). Never cuts a row and never calls `rows_restore`.

## Bounds

- `posting_page_put_picture` scans at most `EDITORIAL_IMAGES_MAX` variant slots of `EDITORIAL_IMAGE_NAME_BYTES`.
- `posting_columns_channel_words` and `posting_columns_beginning` run in a single bounded forward pass.
- No search scans row text: `REASON`, `DO` and `PROPOSED` are O(1) span reads from `posting_parts`.
- The backing buffers pointed to by `posting_page_room` live in caller scratch so stack frames stay under 512 bytes.
