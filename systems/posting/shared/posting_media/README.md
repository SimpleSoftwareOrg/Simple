# posting.media

Pure helpers shared by `channels.sync` and `channels.instagram` for Instagram carousel state, the publishing
limit, outcall outcome classification, and small numeric/JSON parsing helpers.

## Carousel state

`posting_media_carousel_add` records one item in a `posting_media_carousel_state`: `slot` is 1-based (1..`total`),
`total` is 2..4, and `container_id` is 1..31 bytes of `[A-Za-z0-9_-]`. It clears the slot's id buffer, copies the id,
stores its length, sets `total`, and sets `done = slot`. Invalid slots, totals, ids, or a NULL state/container id
are refused without changing the state. The `channels.carousel_item_ready` catalog entry carries these fields as
fixed fields plus its own container-id text tail, not through `channels.ended`.

## Done classification

`posting_media_done_classify` maps one `outcall.done` input (`operation`, `step`, `attempts`, `outcome`, flags,
HTTP status, retry-after, expiry, check verdict, and remote id) to the generic `channels.ended` result class,
reason, wait, retryable flag, check verdict, image count, and remote id bytes. It keeps `channels.sync`'s
classification out of the module and reads only the contract codes pinned in `channels_catalog.h`. A `DELETE` answered 404 is
`LIVE` (already gone), except with outcome `UNAUTHORIZED` (the key was refused) or
`BAD_ANSWER` (unreadable): then nobody said that the message is gone.

## Publishing limit wait

`posting_media_quota_wait` returns 0 while `used < total`. At or above the limit it returns the seconds until the oldest
recorded post leaves the 24-hour window, clamped to `1..3600`; with no recorded post in the window it returns `3600`.
The ring holds up to 128 live-post timestamps.

`posting_media_quota_needs_read` asks for a fresh read when no reading is cached, when the cached reading is a full hour
old or older, or when it is full (`used >= total`). `posting_media_quota_set_reading` stores `used`/`total` and the read
time, clears the in-flight quota call, and returns the hold wait for a full reading. `posting_media_quota_decide` maps
`outcall` outcomes to OK, rate-limit (wait `max(retry_after_s, 360)` clamped to one hour), auth alert, or retry.
`posting_media_parse_quota` reads `quota_usage` and `config.quota_total` from the first `data[]` object or the root
object, rejecting missing, duplicated, negative, or non-numeric fields.

## Width casts

`posting_media_to_u8`, `posting_media_to_u16` and `posting_media_to_u32` clamp a `size_t` to the target unsigned
type's maximum without narrowing casts; values at or below the maximum convert exactly.

Tests: posting_media_test.c, pmedia_parse_test.c, pmedia_quota_test.c, pmedia_done_test.c, pmedia_carousel_test.c; fuzz: pmedia_fuzz.c.
