# systems/inbox/sources/reviews_answer

Pure stateless answer parser for business profile review list responses in `systems/inbox/sources`. It holds
no writable static data, does no I/O, reads no clock, and emits no events. It parses one JSON answer body into
a summary and parsed review items, and converts review timestamps and star ratings. Comment text and names are
only hashed or measured; they are never copied into output events by this helper.

## Accepted answer shape

- Root object keys: `reviews` (array of review objects, at most `50` per answer), `error` (object with numeric
  `code`, at most `599`), `averageRating` (number `0..5`, truncated to thousandths), `totalReviewCount`
  (unsigned 32-bit), `nextPageToken` (string up to `1024` bytes, percent-encoded within `1024` bytes), and
  any other key (skipped as a JSON value).
- Each review object requires `reviewId`, `name`, `starRating`, and `updateTime`. Optional fields are `comment`,
  `createTime`, and `reviewReply`. `starRating` accepts `STAR_RATING_UNSPECIFIED` and `ONE`..`FIVE`. Times are
  RFC 3339 with `Z` or an `±HH:MM` offset.
- Parsed items older than or equal to the cutoff are counted as dropped; once an item is dropped, all later
  items in the array are dropped too. Accepted items above the page size are dropped. Missing or empty
  `comment` produces `REVIEWS_ANSWER_ITEM_NO_TEXT` with the hash of an empty string.
- A recipient hash and blob length are produced only when `reviewId` matches the lawful tail of `name` under
  the configured `accounts/<account>/locations/<location>/reviews/` prefix and the id is a lawful path segment.

## Limits and failure cases

- Max JSON depth `16`, decoded comment scratch `16384` bytes, comment text and raw text span at most
  `SOURCES_TEXT_BYTES_MAX`, review id at most `256` bytes, review name at most `360` bytes, target account and
  location each at most `32` bytes, and preimage scratch `384` bytes.
- Malformed JSON, trailing data, wrong shapes, unknown star ratings, invalid timestamps, out-of-range numbers
  or overflow make the parse fail and leave the caller to report a bad answer. No partial event is produced by
  this helper.
- Duplicate keys in a review object are refused, as are an error object without `code` and a duplicate error
  `code`. A leap-second time-second `60` is accepted and counts as the following second.
- The parser never allocates, recurses, or keeps mutable static state; callers provide a `reviews_answer_work`.
  `reviews_answer_parse_begin` and `reviews_answer_parse_step` stream accepted items one at a time to the caller;
  `reviews_answer_parse_envelope` is the sink wrapper over that stream.

## Files

- `reviews_answer.h` — public types, limits, sink callback, and function declarations.
- `src/reviews_answer_json.c` — streaming JSON reader wrappers, scalar reads, keys, and raw string spans.
- `src/reviews_answer_time.c` — RFC 3339 parsing, rating parsing, and timestamp ordering.
- `src/reviews_answer_hash.c` — domain-separated hashes for review threads, senders, edits, and text.
- `src/reviews_answer_item.c` — one review item parser and recipient finalization.
- `src/reviews_answer_parse.c` — reviews array, error object, scalar fields, cutoff, staging, and parse steps.
- `src/reviews_answer_root.c` — root object keys and the envelope sink wrapper.
- `tests/reviews_answer_test.c` — pinned hash, time, rating, JSON helper, and limit tests.
- `tests/reviews_answer_parse_test.c` — item, array, error, scalar, root, envelope, and capacity tests.
- `tests/reviews_answer_audit_json_test.c` — hash preimage, JSON reader, key and raw-span refusals.
- `tests/reviews_answer_audit_time_test.c` — RFC 3339, rating and update-time edge refusals.
- `tests/reviews_answer_audit_item_test.c` — item key, type, length, star and recipient refusals.
- `tests/reviews_answer_audit_comment_test.c` — comment scratch limits, escapes and text-free output.
- `tests/reviews_answer_audit_array_test.c` — review count, page, cutoff and ordering refusals.
- `tests/reviews_answer_audit_root_test.c` — root shape, scalar, token, error, depth and trailing refusals.
- `tests/reviews_answer_audit_step_test.c` — root key dispatch and parse begin/step refusals.
- `tests/reviews_answer_fuzz.c` — fuzz target for answer bodies, direct helpers and synthesized limits.
