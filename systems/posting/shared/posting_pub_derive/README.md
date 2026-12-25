# posting_pub_derive

Pure shared helper for `systems/posting` with the stateless derivations, view builders and shared value types of
`editorial/publications`. It depends only on `lib/base/core`, `lib/fmt/sha256` and `posting_pub_rules`.
It owns no module state, emits no events and does no I/O.

## What it does

- `publications_key` computes `SHA-256(post_id || revision_le32 || channel)` through `lib/fmt/sha256` and
  takes the first 16 bytes as the publication id.
- `posting_pub_key_matches` checks a stored publication id against the computed key.
- `publications_hash_slot` derives the FNV slot of a publication id masked by the caller.
- `publications_all_zero` checks that a byte range is all zero.
- `posting_pub_safe_count`, `posting_pub_slot_valid`, `posting_pub_find_slot` and `posting_pub_index_insert`
  implement the bounded hash index over caller arrays.
- `posting_pub_channel_view_build`, `posting_pub_unknown_view_build`, `posting_pub_channel_of` and
  `posting_pub_outcome_class` build and read view and channel values.
- `posting_pub_insert_channel_view` and `posting_pub_insert_unknown_view` insert a view into a bounded sorted
  array, keeping the lowest `channel` and `revision` or the earliest `next_check_utc`.
- `posting_pub_bounded_slice`, `posting_pub_desk_slice`, `posting_pub_desk_is_bg`, `posting_pub_pending_remote_len`,
  `posting_pub_fill_chan_live` and `posting_pub_write_fixed` are bounded copies and packing helpers.
- `publications_unclear`: whether the answer to this publication's call was lost, before or after a person was asked.
- `posting_pub_is_unsent` is true for a failed API post for which no call was made: the system ended it and its outcome is
  `POSTING_PUB_DERIVE_NO_CALL`. A post that the channel refused has another outcome.
- `posting_pub_bump_counter`, `posting_pub_flight_actor_map`, `posting_pub_wait_allowed_in_fold` and
  `posting_pub_check_move_step` are stateless predicates used by folds and apply.

The header also carries `publications_record`, `publications_channel`, `publications_pending`,
`publications_channel_view`, `publications_unknown_view`, `publications_emitted` and `posting_pub_slice`.
`editorial/publications` pins their layout and numeric constants against `editorial_catalog.h` with static asserts.

## Limits and failure cases

- `publications_key` rejects a null id, a null output or a channel outside 1..16.
- `posting_pub_find_slot` and `posting_pub_index_insert` use 8,192 index slots and 4,096 records.
- `posting_pub_slot_valid` rejects a null record array, an out-of-range slot or a state outside 1..6.
- View insertion keeps the first `cap` rows in sorted order and ignores a later row once full.
- No allocation, no mutable static data, no I/O.

## Layout

| File | Content |
|---|---|
| `posting_pub_derive.h` | shared types, constants and function declarations |
| `src/posting_pub_derive_key.c` | zero check, key derivation and hash slot |
| `src/posting_pub_derive_index.c` | bounded hash index lookup and insertion |
| `src/posting_pub_derive_view.c` | view builders, channel lookup and view insertion |
| `src/posting_pub_derive_helpers.c` | packing, counter, actor, wait and move helpers |
| `tests/` | key, index, view and helper tests plus `posting_pub_derive_fuzz.c` |

Tests: `posting_pub_derive_key_test.c`, `posting_pub_derive_index_test.c`, `posting_pub_derive_view_test.c`,
`posting_pub_derive_helpers_test.c`; fuzz: `posting_pub_derive_fuzz.c`.
