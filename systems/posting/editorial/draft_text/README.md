# posting.editorial draft_text

Pure helper for `systems/posting/editorial/drafting` that builds draft text, selects ordered image variant names,
and computes the draft source hash from a caller-filled `draft_text_input` view. It holds no state, does no I/O,
and reads no clock. Each slice in `draft_text_input` carries its bytes, length and maximum, so stored lengths are
clamped to the caller's field limits before use. Ticket and image rows are read through the caller's `ticket_of`
and `image_of` callbacks, alongside the row byte sizes in the view.

`draft_event_checks.h` holds the bounds checks of the editorial events that `drafting` folds (drafted, stale, scheduled,
rejected, withdrawn, due, live, route, channel). They read one event and its tail and change nothing.

## Text assembly

`draft_text_assemble` builds the draft text for `en` or `bg` from name, teaser, description, lineup, dress code
and ticket rows. It writes at most 8,192 bytes on a UTF-8 boundary and preserves the `Cut: ...` suffix when
`input->cut_mask` is nonzero. Missing slices and zero counts are skipped. Text is capped by `EDITORIAL_TEXT_MAX`;
the suffix fits `DRAFT_TEXT_SUFFIX_MAX` (256 bytes) and names no more than 9 cut bits. Null input, language,
output or suffix and a missing row callback return 0 without writing text.

## Image selection

`draft_text_select_images` sorts up to `DRAFT_TEXT_IMAGES_MAX` (16) image rows by `order` then index, keeps rows
whose variant is 1..32 bytes of `a-z`, `0-9` or `-`, and copies at most 4 variant names into 32-byte slots of a
128-byte `out` buffer. It zero-fills `out` first and returns the number of picked names.

## Source hash

`draft_text_source_hash` computes the 32-byte source hash over `cut_mask`, language, core fields, name, slug,
language-specific content slices, raw ticket rows and ordered raw image rows. The raw row shapes are passed by
`ticket_row_bytes` and `image_row_bytes`; `ticket_count` and `image_count` are clamped to the view capacities
for iteration while the ticket header keeps the supplied count. Invalid language, null input, language or
output, or a missing row callback returns false without writing the output.

## Value helpers

`drafting_u8_of`, `drafting_u16_of`, `drafting_u32_from_size` narrow without wider-than-target arithmetic;
`drafting_time_us_to_utc` floors microseconds to seconds; `drafting_is_zero` checks zero bytes;
`drafting_valid_lang`, `drafting_is_bg` and `drafting_valid_variant` check language and variant forms; and
`drafting_valid_tail` checks a tail length and non-null pointer when non-empty.

## Layout

- `draft_text.h`: public view types, callback fields, limits and builders.
- `src/draft_text_util.c`: language, variant, zero, tail and narrow helpers.
- `src/draft_text_text.c`: text sections, ticket formatting and cut suffix.
- `src/draft_text_hash.c`: image ordering, image selection and source hash.
- `tests/`: public-header-only tests for text, images, hash vectors and value helpers.

Depends on `lib/fmt/sha256`, `systems/posting/shared/posting_utf8` and the `editorial` catalog types and constants.
