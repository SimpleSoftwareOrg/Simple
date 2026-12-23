# sources.reviews_in

Pure inbound polling, request-building, and answer-parsing module for business profile reviews in
`systems/inbox/sources`. It holds no writable static data, performs no I/O, reads no clock, and calls no other
module. All comment text is treated strictly as untrusted data. No reviewer display name, profile photo URL,
comment text, reply text, page token, error detail, or credential ever enters any emitted event.

Design sources: [docs/posting/reading.md](../../../../docs/posting/reading.md),
[docs/posting/token-refresh.md](../../../../docs/posting/token-refresh.md), and
[inbox.sources catalog](../catalog/README.md).

The list answer parser (JSON reader, item/summary parse, hashing, RFC 3339 and rating conversion) moved to `../reviews_answer`.
This module drives `reviews_answer_parse_begin` and `reviews_answer_parse_step` itself and stages each returned item.

## Package targets

- `:core` — state fold, selectors, and public hash wrappers.
- `:request` — `outcall.go` codec for list reviews and OAuth2 token refresh.
- `:parse` — answer staging, event emission, and error handling.
- `:sync` — `clock.tick` and `outcall.done` scheduling.
- `:reviews_in` — `reviews_in_module` descriptor and event glue.

## Request format

- List reviews (`SOURCES_OP_LIST_REVIEWS = 2`):
  - Method: `GET`, host: `mybusiness.googleapis.com`, `to_blob = 1`, `answer_max = 1048576`.
  - Path template: `/v4/accounts/<account>/locations/<location>/reviews?pageSize=50&orderBy=updateTime%20desc`
    plus `&pageToken=<percent-encoded token>` for pages 2 and 3.
  - `<account>` and `<location>` are the digits of `sources.reviews_target`. Without them no call is made.
  - Authorization template: `Bearer ` + `CRED_TAKEN("access_token")`.
- Refresh token (`SOURCES_OP_REFRESH_TOKEN = 3`):
  - Method: `POST`, host: `oauth2.googleapis.com`, path: `/token`, content type: `application/x-www-form-urlencoded`,
    `to_blob = 0`.
  - Body template: `grant_type=refresh_token&client_id=...&client_secret=...&refresh_token=...` with
    `CRED_PERCENT(CRED_SECRET(...))` for `GBP_CLIENT_ID`, `GBP_CLIENT_SECRET`, and `GBP_REFRESH_TOKEN`, the keys of the Google posts.
  - Capture rules: `CRED_TAKEN("access_token")`, `CRED_PLAIN_NUMBER(86400, "expires_in")`,
    `CRED_PLAIN_TEXT(64, "error")`.

## Polling, paging, and cold start

- One call in flight at a time (`SOURCES_SERVICE_REVIEWS = 2`, `SOURCES_CHANNEL_REVIEWS = 2`).
- Default period: `3600` ticks (bounds `60..86400`). Default cold start window: `7` days (bounds `0..90`).
- Page size: `50`. Maximum pages per poll: `3`.
- Calls per day at the default `3600` period (`24` polls/day):
  - Steady state (stops on page 1): `24` list calls/day (up to `48` HTTPS calls/day if tokens expire hourly).
  - Worst case (3 pages plus 1 token refresh every poll): `96` HTTPS calls/day.
- Reviews are scanned newest-updated first. Paging stops at the first review whose `updateTime` is not after the mark
  (or cold-start cutoff).
- `sources.reviews_mark` is emitted only after all accepted records of the completed poll have been emitted, so a
  restart between an answer and the mark event neither loses nor repeats records (`mail.messages` deduplicates by
  deterministic `message_id`).
- On a cold start (no mark), only reviews updated after `now_utc - cold_start_days * 86400` are recorded, and the mark
  is set (to the newest recorded review, or to `now_utc` when the window is empty).
- Multi-page reads store the percent-encoded opaque `nextPageToken` cursor (up to `1024` bytes) in the tail of
  `sources.reviews_page`, because `evstep_blob` only exposes blobs whose hash appears in the current event's payload.
  This works across both blob and inline answers, restarts, and token refreshes.

## Identity, hashing, and text-free ratings

- `ext_id_hash`: `SHA-256("gmb:rev:<reviewId>:<utc_s>.<nanos9>")` (so an edit produces a new record).
- `thread_key_hash`: `SHA-256("gmb:thread:<reviewId>")` (an edit stays in the same thread).
- `sender_hash`: `SHA-256("gmb:name:<name>")` (never the reviewer's `displayName`).
- `recipient_hash`: `SHA-256(reviewId)` for a lawful review id; the recipient blob holds the review id only.
- `text_hash`: `SHA-256(comment)` or `SHA-256("")` when `comment` is absent or empty.
- `mail.messages` accepts `text_bytes = 0` with a non-zero `text_hash` (`SHA-256("")`). A rating without text
  therefore emits `sources.message_ready` (`text_bytes = 0`), `sources.text_span` (zero span), and
  `sources.review_seen` (with `stars` `0..5`, `has_reply` `0..1`, `created_utc`, and `updated_utc`).

## Errors

- `401`, or no access token held (`HTTPS_NO_SECRET`, as after every restart): triggers one refresh exchange and retries
  the same list page once. A second refusal, or a failed refresh
  (`400`, `401`, `403`, `404`, or `captured == 0`), emits `sources.reviews_stopped` with reason `2` (credential refused).
- A stop ends when an owner switches the source off and on again.
- `403`: stops polling with reason `3` (permission refused).
- `404`: stops polling with reason `4` (location not found).
- `429`: returns `OUTCALL_OUTCOME_LIMITED` with clamped `Retry-After` (`1..3600`, fallback `30` or period) and retries.
- `5xx`: returns `OUTCALL_OUTCOME_UNKNOWN` and tries again at the next period.
- Malformed JSON or undocumented shape: returns `OUTCALL_OUTCOME_BAD_ANSWER`, emits no review records, and does not
  advance the mark.

## Recipient blob and replies

For each accepted review with a lawful recipient this module emits `sources.recipient_blob_long` (104 B) with
`thread_key_hash`, `recipient_mark_hash = sender_hash`, `blob_hash = SHA-256(review id)`, `blob_bytes`
(`1..128`), and `channel = 2`. The blob content is the review id only: the last segment of the review's `name`, or
the answer's `reviewId` field when they agree. The full `name` path is never written to any event or blob.
A review whose name does not start with the configured account and location from `sources.reviews_target`
(`accounts/<account>/locations/<location>/reviews/`), or whose review id is not a lawful path segment (1 to 128
bytes of letters, digits, `-`, `.`, `_`, `~`, not `.` or `..`), gets no recipient blob. The thread stays readable;
a reply to it ends `failed` before any call. A review id longer than 256 bytes is refused as a bad item.
The application ingest edge stores the decoded review id bytes under the hash emitted in the recipient blob.
Replying to a review is handled by `sources.reviews_send`.

## Selectors

- `reviews_in_mark` — stored `(mark_utc, mark_nanos)` and whether a mark exists.
- `reviews_in_last_counts` — `reviews`, `accepted`, `dropped`, and `no_text` of the last completed poll.
- `reviews_in_stopped` — whether polling is stopped and why (`2`, `3`, or `4`).
- `reviews_in_summary` — `average_milli` (`0..5000`), `total_count`, `has_rating`, and `has_total` last seen.
- `reviews_in_in_flight` — whether a call is currently in flight.
- `reviews_in_poll_settings` — effective `period_s`, `cold_start_days`, and `channel`.

## Service checks

- `mybusiness.googleapis.com` v4 reviews list endpoint returns the documented JSON shape and honors
  `pageSize=50&orderBy=updateTime%20desc&pageToken=<token>`.
- `oauth2.googleapis.com/token` accepts form-encoded `grant_type=refresh_token` with `client_id`, `client_secret`,
  and `refresh_token`, and returns `access_token` and `expires_in`.
- A credentials passage binds `oauth2.googleapis.com` as giver to `mybusiness.googleapis.com`.
- `reviews` is absent when there are no reviews; `comment` and `reviewReply` are absent or `null` when missing.
- `starRating` is one of `STAR_RATING_UNSPECIFIED`, `ONE`, `TWO`, `THREE`, `FOUR`, `FIVE`.
- `updateTime` and `createTime` are valid RFC 3339 timestamps with UTC offset `Z` or `±HH:MM`.
- `averageRating` fits `0..5` rounded/truncated to thousandths (`average_milli`).
- `nextPageToken` decodes within `1024` bytes and percent-encodes within `3072` bytes.
- Decoded comment text fits within `REVIEWS_IN_TEXT_SCRATCH = 16384` bytes.
- Error responses use `{"error":{"code":N,"message":"...","status":"..."}}`; `message` is ignored.

## Tests

- `tests/reviews_in_parse_test.c` — answer staging, recipient, and empty review cases.
- `tests/reviews_in_first_key_test.c` — the first token, the numbers in the path, and the end of a stop.
- `tests/reviews_in_error_test.c` — HTTP error, refresh, retry, and bad shape cases.
- `tests/reviews_in_poll_test.c` — polling, paging, cold start, and settings cases.
- `tests/reviews_in_privacy_test.c` — no sensitive text in emitted events.
- `tests/reviews_in_refusal_request_test.c` — outcall argument and page token refusals.
- `tests/reviews_in_refusal_answer_test.c` — answer body, refresh, and list error refusals.
- `tests/reviews_in_refusal_driver_test.c` — driver outcome mapping refusals.
- `tests/reviews_in_refusal_input_test.c` — settings, target, page, mark, summary, and stopped refusals.
- `tests/reviews_in_refusal_event_test.c` — outcall fold and clock handler refusals.
- `tests/reviews_in_parse_fuzz.c` — fuzz target for arbitrary answer bodies.
