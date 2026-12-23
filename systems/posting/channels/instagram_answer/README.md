# posting.channels instagram_answer helper

Stateless answer parsers for the Instagram channel codec in `systems/posting/channels`. They turn a Graph API answer
body and a call record into `instagram_parse_outcome`: the `outcall.result`, the container state, the remote id, the
permalink and a refusal message. It was moved out of `systems/posting/channels/instagram` when that package had no room
below the 2,000-line limit; the module includes `instagram_answer.h` and calls `instagram_parse_answer`.

## What it parses

- `SEND` step 0 or `PUBLISH_STEP` step 2, 2xx: JSON object with one string `"id"`; remote id 1..31 B for `SEND`,
  1..36 B for `PUBLISH_STEP`.
- `CHECK` step 1 (container), 2xx: JSON object with `"status_code"` and optional `"id"`. `FINISHED` and `PUBLISHED`
  are present, `IN_PROGRESS` is unsure, `ERROR` and `EXPIRED` are absent. An `"id"` that is not the container asked for is a bad
  answer; with `PUBLISHED` it is not compared, because there it is read as the id of the post.
- `CHECK` step 0 or 2 (listing), 2xx: JSON object with `"data"`, an array of items. An item matches when it has a
  valid id, a UTC time at or after the target, and a caption equal to the short target or starting with the 64-byte
  target prefix. With `by_name` only the id of this publication matches. Ids of other publications never match, and 10 rows
  without a match are unsure. With `is_moved` (the route has another user than at the send) every listing is unsure.
  Two items with different ids that match, or one that may belong to another publication
  (`CHAN_WHOSE_MAYBE`), are unsure without an id. One match is a possible match, never proof: see `../../editorial/publications`,
  "Who gave the number".
- `CHECK` step 0, ref `"quota"`, 2xx: JSON quota object (`quota_usage`, `config.quota_total`). `error_code` is the
  usage and `expires_in_s` is the total.
- Any non-2xx: JSON `"error"` object. `190` is auth; `4`, `17`, `32`, `613`, `429`, `9` with `2207042` are limited;
  `10` and `200..299` are auth; `9007` and `2207027` on step 2 are limited; `1`, `2` and 5xx are unknown; `100` and
  `36003` are refused; anything else is a bad answer.
- A driver outcome other than `ANSWERED`: no body; the mapped driver outcome, preserving whether bytes were exchanged.

A JSON `"id"` allows only `[A-Za-z0-9_-]`. A malformed envelope, missing or duplicate fields, wrong value types,
overlong strings, trailing data, unknown status, unknown Graph code or an invalid error object is a bad answer or an
unsure verdict and never a clean success. Error messages are copied raw up to 128 bytes into the outcome; the module
`instagram_on_answered` sanitizes them through `channels_sanitize_refusal` before emitting `channels.refusal_text`.

## Limits and failure cases

- `INSTAGRAM_PARSE_SCRATCH_BYTES` is 20480, `INSTAGRAM_PARSE_TOK_CAP` is 9000, `INSTAGRAM_MEDIA_ID_MAX` is 36,
  `INSTAGRAM_CONTAINER_ID_MAX` is 31, `INSTAGRAM_PERMALINK_MAX` is 512 and `INSTAGRAM_CHECK_PREFIX_BYTES` is 64.
- A null input, record, event or outcome leaves the outcome untouched. A non-`ANSWERED` driver outcome with no scratch
  still fills the mapped result; an `ANSWERED` outcome with no scratch is a bad answer.
- JSON parsing uses `lib/fmt/jpull` with maximum depth 16 and overlong strings skipped; a body at most 1 MiB comes from
  the outcall driver. No allocation, no writable static data, no I/O.

## Layout

- `instagram_answer.h`: parser types, constants and public functions; the module includes it.
- `src/instagram_parse.c`: answer dispatch, id and container status parsing, driver outcome mapping.
- `src/instagram_parse_err.c`: Graph error object parsing and code classification.
- `src/instagram_parse_list.c`: media listing walk and caption prefix matching.
- `src/instagram_answer_support.c`: id validation, ISO UTC wrapper and quota call check.
- `tests/`: moved parse, list, quota and fuzz tests, direct tests of each public function, and refusal tests
  `instagram_refusal_answer_test`, `instagram_refusal_error_test`, `instagram_refusal_list_test` and
  `instagram_refusal_parse_test`.
