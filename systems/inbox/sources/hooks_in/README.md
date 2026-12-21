# sources.hooks_in

Pure inbound webhook parser for Page and Instagram API bodies in `systems/inbox/sources`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
It never sees a signature, secret, or display name, and never writes message text or raw account identifiers
into any emitted event.

Design sources: [docs/posting/reading.md](../../../../docs/posting/reading.md) and
[inbox.sources catalog](../catalog/README.md).

## How the endpoint feeds this module

A later public endpoint verifies the far-side signature against the raw body bytes, answers the verification
handshake, stores the raw body as a blob named by its SHA-256 hash, and emits `sources.hook_received` with:
- `blob_hash`: 32-byte SHA-256 hash of the stored body blob.
- `byte_count`: exact byte length of the stored body (`0..1048576`).
- `arrived_utc`: arrival time in UTC seconds.
- `product`: `1` (page) or `2` (instagram).

The module reads the raw body bytes through `ev_view_blob(view, event->blob_hash, &bytes)` (the same host blob
window used by `telegram_in` and `reviews_in` for stored HTTP answers). It does not use `outcall`. If the blob
is missing, empty, or its length disagrees with `byte_count`, one `sources.hook_ended` with `malformed = 1` is
emitted and nothing else.

## Text ranges (escaped raw bytes)

Text strings (`message.text`, `value.text`, `value.message`) are never interpreted or unescaped.
`sources.text_span.offset` is the byte offset of the first byte after the opening quote of the JSON string
inside the body blob. `sources.text_span.raw_bytes`, `sources.text_span.text_bytes`, and
`sources.message_ready.text_bytes` are the byte length of the raw **escaped** JSON string content (excluding
both quotes). `text_hash` is the SHA-256 of those raw escaped bytes, or `SHA-256("")` when empty or absent.

A future reader or display layer is responsible for unescaping the JSON string bytes when presenting them to
a person. Because the bounded JSON walk uses `lib/fmt/jpull`, control characters must be JSON-escaped
(`\n`, `\r`, `\t`, `\u00XX`); unescaped raw bytes below `0x20` are rejected as malformed JSON per RFC 8259.

## Accepted shape and emitted entries

Top object requires `object` (`"page"` for product 1, `"instagram"` for product 2) and `entry[]`.
Each entry requires `id` (account id), `time` (seconds, or milliseconds if `>= 10^12`), and at least one of
`messaging[]` or `changes[]`:
- `messaging[]` items require `sender.id`, `recipient.id`, `timestamp` (ms), and `message.mid`.
  `message.text` (optional) and `message.is_echo` (optional bool) are read when present.
- `changes[]` items require `field` (`"comments"` or `"feed"`) and `value` holding `id` or `comment_id`,
  `from.id` (required unless `verb` is `"remove"`), optional `text` or `message` (`text` wins if both appear),
  optional `parent_id`, `post_id`, or `media.id`, optional `created_time`, and optional `verb`
  (`"add"`, `"edited"`, or `"remove"`, defaulting to `"add"`).

Each accepted item emits four events in order, plus a fifth for a lawful Page comment:
1. `sources.message_ready` (136 B, matching `mail.receive_message` byte for byte)
2. `sources.message_window` (48 B, matching `mail.receive_window` byte for byte, carrying `window_closes_utc`)
3. `sources.text_span` (120 B, `in_blob = 1`, raw escaped byte range in `blob_hash`)
4. `sources.hook_seen` (88 B, carrying `item_utc`, `window_closes_utc`, `channel`, `no_text`, `edited`)
5. `sources.recipient_blob_long` (104 B) for a Page or Instagram comment with a lawful comment id, or a Page or
   Instagram direct message with a lawful sender id: `thread_key_hash`, `recipient_mark_hash = sender_hash`,
   `blob_hash = SHA-256(id)`, `blob_bytes` `1..128`, channel `4` for a Page comment, `3` for a Page direct message,
   `6` for an Instagram comment, or `5` for an Instagram direct message.

The id is never in an event. The application ingest edge stores the decoded id bytes (comment id or far-side sender
id) in `lib/drv/blobs` under that hash. An unlawful id (not a path segment of `1..128` bytes of letters, digits,
`-`, `.`, `_`, `~`, or `.` or `..`) gets no recipient blob.

Every `sources.hook_received` ends with one `sources.hook_ended` carrying per-body counts for `accepted`,
`no_text`, `malformed`, `wrong_account`, `echo`, `own_sender`, `removed`, `duplicate`, and `cut`.

## Channels, hashes, and windows

- Channels: `3` page message, `4` page comment, `5` instagram message, `6` instagram comment.
- Own account hash: `SHA-256("hook:acct:" || account_id)` (same domain used for `sender_hash`).
- Direct message id hash: `SHA-256("hook:dm:" || product_digit || ":" || mid)`.
- Comment thread hash: `SHA-256("hook:thread:" || product_digit || ":" || parent_or_post_or_comment_id)`.
- Direct message thread hash: `sender_hash`.
- Comment id hash (`add`): `SHA-256("hook:cmt:" || product_digit || ":" || comment_id || ":add")`.
- Comment id hash (`edited`): `SHA-256("hook:cmt:" || product_digit || ":" || comment_id || ":edited:" || time_le64 || text_hash)`.
- Answer windows: defaults `86400` s (direct messages) and `604800` s (comments), configurable via
  `sources.hook_settings` (`1..31536000` s; `0` keeps the current or default setting).
  Close time saturates at `INT64_MAX`.

## Drops and limits

- `HOOKS_IN_ACCOUNTS_MAX = 8`: own `(product, account_hash)` pairs set by `sources.hook_settings`.
  `account_count = 0` clears the list.
- Wrong account: an entry whose account is not in own accounts for `product` is one counted `wrong_account`
  drop and emits nothing else.
- Echo: `message.is_echo == true` is counted as `echo` and emits nothing.
- Own sender: items whose sender matches an own account for `product` are counted as `own_sender` and emit
  nothing.
- Removed comments: `verb == "remove"` is counted as `removed` and emits nothing (siblings have no removal
  event).
- Attachment-only / empty text: emitted as one record with `text_bytes = 0`, `text_hash = SHA-256("")`,
  `text_span.offset = 0`, `raw_bytes = 0`, `hook_seen.no_text = 1`, and counted in `no_text`.
- `HOOKS_IN_DEDUP_CAP = 256`: ring of the last 256 accepted `ext_id_hash` values; repeats are counted as
  `duplicate` and emit nothing. An edited comment produces a new `ext_id_hash` in the same thread.
- `HOOKS_IN_ITEMS_MAX = 32`: at most 32 items processed per body; remaining items are counted as `cut`.
- `HOOKS_IN_JSON_DEPTH = 16`, `HOOKS_IN_JSON_TOKENS_MAX = 8192`, `HOOKS_IN_ID_MAX_BYTES = 128`.
- Malformed bodies (bad JSON, wrong `object`, missing required fields, bad types, unknown `field`/`verb`,
  depth or token limit exceeded, missing blob, or `byte_count` mismatch): one `malformed` drop and no item
  events emitted.

## Selectors

- `hooks_in_dm_window_s`, `hooks_in_comment_window_s` — effective answer windows in seconds.
- `hooks_in_account_count`, `hooks_in_account_allowed` — configured own account pairs.
- `hooks_in_dedup_count`, `hooks_in_dedup_seen` — dedup ring state.
- `hooks_in_counters_of` — cumulative saturating counters across all folded `sources.hook_ended` events.
