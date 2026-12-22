# editorial/posts_checks

Stateless value checks, content hashes, transition predicates, and reason text extracted from
`systems/posting/editorial/posts`. It holds no state, does no I/O, and calls no other module.

## Checks and limits

- `posts_is_zero(bytes, len)`: true when all `len` bytes are zero.
- `posts_valid_state(state)`: post state is `1..6` (`draft` through `withdrawn`).
- `posts_valid_lang(lang)`: two bytes, each `a-z`.
- `posts_valid_image_char(byte)`: `a-z`, `0-9`, or `-`.
- `posts_valid_images(images, image_count)`: 0..4 slots, each non-empty `a-z0-9-` up to 32 bytes, rest zero.
- `posts_valid_draft_fields(draft, text, reason)`: channel 1..16, text at most 8,192 bytes, at most 4 images,
  non-zero ids, brand 1..8, kind 0..3, origin system or person, zero reserved bytes, `a-z` lang, valid images.
  Failure reasons are `2` channel, `3` text length, `4` image count, `7` any other rule.
- `posts_reject_with(rejected, subject, reason)`: clears `rejected`, copies a non-NULL 16-byte subject, sets reason,
  and returns false.
- `posts_content_hash(content, out)`: calls `posting_approval_content_hash` of `shared/posting_approval`, SHA-256 over text, resolved image variant/URL rows, and language;
  refuses NULL out, text over 8,192 bytes, more than 4 images, missing text/images, and URL over 256 bytes.
- `posts_content_hash_legacy(content, out)`: v1 SHA-256 over text, raw image slots, and language; ignores URLs.
- `posts_can_draft`, `posts_can_stale`, `posts_can_approve`, `posts_can_reject`, `posts_can_withdraw`,
  `posts_can_schedule`: post state transition predicates by actor (`system=1`, `person=2`, `worker=3`).
- `posts_reason_text(reason)`: maps reason codes `0..7` and unknown codes to one plain sentence.
- `posts_stale_text(action, state, reason)`: the sentence for an `approve` refused because the post is stale; it names
  `edit`. `NULL` for every other action, state or reason.

## Layout

- `posts_checks.h`: public declarations, moved reason/actor/hash constants, `posts_content_ref`.
- `src/posts_checks.c`: the checks, hashes, predicates, and reason text.
- `tests/posts_checks_test.c`: one test per check with accepted and refused edges pinned by value.
- `tests/posts_checks_fuzz.c`: fuzz target over the validators and hashes.
