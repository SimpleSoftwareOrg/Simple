# inbox.sources catalog

The catalog of the `sources` subsystem of `systems/inbox` (system 8, scope 2, kinds from 8192).
All 50 entries are external and consumed. It imports `clock_library` (`lib/mod/clock/catalog`),
`io_library` (`lib/mod/io/catalog`), `outcall_library` (`lib/mod/outcall/catalog`),
`call_library` (`lib/mod/call/catalog`), `declare_library` (`lib/mod/declare/catalog`), and
`hooks_library` (`lib/mod/hooks/catalog`).
No own entry carries a secret, a raw chat id, a reviewer display name, or any comment/message text byte.
Only `sources.reviews_page` carries a variable text tail (the percent-encoded opaque pagination cursor, up to 1,024 B).

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Entries

| Index | Kind | Entry | Fixed (B) | Notes |
|---:|---:|---|---:|---|
| 0 | 8192 | `sources.poll_started` | 16 | `offset` (0..`INT64_MAX`), `call`, `limit` (1..64), `timeout_s` (0..60) |
| 1 | 8193 | `sources.poll_ended` | 32 | `next_offset`, `call`, `retry_after_s`, `updates`, `accepted`, `dropped`, `no_text`, `http_status`, `outcome` |
| 2 | 8194 | `sources.offset_advanced` | 16 | `offset` (0..`INT64_MAX`), `call` |
| 3 | 8195 | `sources.chat_added` | 40 | `chat_hash[32]`, `channel` (1..16) |
| 4 | 8196 | `sources.chat_removed` | 40 | `chat_hash[32]`, `channel` (1..16) |
| 5 | 8197 | `sources.settings_set` | 8 | `period_s` (10..86400), `timeout_s` (0..60), `limit` (1..64), `channel` (1..16) |
| 6 | 8198 | `sources.stopped` | 8 | `call`, `http_status` (0..599), `reason` (1..2), `channel` (1..16) |
| 7 | 8199 | `sources.rejected` | 40 | `subject[32]`, `reason` (1..6), `channel` (1..16) |
| 8 | 8200 | `sources.text_span` | 120 | `ext_id_hash`, `text_hash`, `blob_hash`, `received_utc`, `offset`, `raw_bytes`, `text_bytes`, `in_blob`, `channel` |
| 9 | 8201 | `sources.message_ready` | 136 | Matches `mail.receive_message` layout byte for byte |
| 10 | 8202 | `clock.tick` | 16 | From `clock_library` |
| 11 | 8203 | `clock.wake` | 8 | From `clock_library` |
| 12 | 8204 | `outcall.want` | 72 | From `outcall_library` |
| 13 | 8205 | `outcall.go` | 96 | From `outcall_library` |
| 14 | 8206 | `outcall.result` | 72 | From `outcall_library` |
| 15 | 8207 | `outcall.done` | 72 | From `outcall_library` |
| 16 | 8208 | `outcall.request` | 64+tail | From `outcall_library` |
| 17 | 8209 | `outcall.answered` | 104+tail | From `outcall_library` |
| 18 | 8210 | `sources.review_seen` | 88 | `thread_key_hash`, `ext_id_hash`, `created_utc`, `updated_utc`, `stars` (0..5), `has_reply` (0..1), `channel` |
| 19 | 8211 | `sources.reviews_summary` | 16 | `call`, `total_count`, `average_milli` (0..5000), `has_rating`, `has_total`, `channel` |
| 20 | 8212 | `sources.reviews_stopped` | 8 | `call`, `http_status` (0..599), `reason` (1..4), `channel` (1..16) |
| 21 | 8213 | `sources.reviews_settings` | 8 | `period_s` (60..86400), `cold_start_days` (0..90), `channel` (1..16) |
| 22 | 8214 | `sources.reviews_page` | 32+tail | Percent-encoded `nextPageToken` tail (max 1024 B), pending newest timestamp, page index (0..3), and running counts |
| 23 | 8215 | `sources.reviews_mark` | 24 | `mark_utc` (0..`INT64_MAX`), `mark_nanos` (0..999999999), `call`, `channel` (1..16) |
| 24 | 8216 | `io.blob_stored` | 56 | From `io_library` (slot 5 of `outcall.queue`) |
| 25 | 8217 | `sources.hook_received` | 48 | Unused (append-only): `blob_hash[32]`, `arrived_utc`, `byte_count`, `product` (1..2) |
| 26 | 8218 | `sources.hook_settings` | 16+records | `dm_window_s`, `comment_window_s`, up to 8 `(account_hash[32], product)` |
| 27 | 8219 | `sources.hook_seen` | 88 | `ext_id_hash`, `thread_key_hash`, `item_utc`, `window_closes_utc`, `channel`, `no_text`, `edited` |
| 28 | 8220 | `sources.hook_ended` | 56 | `blob_hash[32]`, counts (`accepted`, `no_text`, drops, `cut`), `product` |
| 29 | 8221 | `call.asked` | 32+tail | From `call_library` |
| 30 | 8222 | `call.reply` | 16+tail | From `call_library` |
| 31 | 8223 | `declare.row` | 48+tail | From `declare_library` |
| 32 | 8224 | `sources.submit_settings` | 144+records | 4 worker hashes, `rate_per_hour` (0..256), `max_text_bytes`, up to 16 site marks |
| 33 | 8225 | `sources.submit_seen` | 80 | `dedup_hash[32]`, `worker_hash[32]`, `submitted_utc`, `message_utc` |
| 34 | 8226 | `sources.submit_refused` | 40 | `worker_hash[32]`, `reason` (1..11), `tool` (0..1) |
| 35 | 8227 | `sources.submit_answered` | 40+tail | `call_request`, `known_bits`, `text_bytes` (0..256), `outcome` (1..6), `reason` (0..11) |
| 36 | 8228 | `sources.message_window` | 48 | Matches `mail.receive_window` layout byte for byte (`ext_id_hash[32]`, `window_closes_utc`, `channel`) |
| 37 | 8229 | `sources.source_enabled_set` | 8 | Fact: `channel` (1..16), `enabled` (0..1) to switch sources off or on |
| 38 | 8230 | `sources.setup_viewed` | 40 | Fact: metadata-only owner setup audit (`action` 0..4, `outcome` 1..4, `caller` 1..5) |
| 39 | 8231 | `outcall.request_blobs` | 224+tail | From `outcall_library` |
| 40 | 8232 | `outcall.answered_blobs` | 104+tail | From `outcall_library` |
| 41 | 8233 | `sources.recipient_blob` | 104 | Outlet: matches `mail.recipient_blob` (`thread_key_hash`, `recipient_mark_hash`, `blob_hash`, `blob_bytes`) |
| 42 | 8234 | `sources.send_wanted` | 160 | Input: matches `mail.send_wanted` (forwarded from `mail.send_wanted`) |
| 43 | 8235 | `sources.send_ended` | 64 | Outlet: matches `mail.send_ended` (forwarded to `mail.send_ended`) |
| 44 | 8236 | `sources.send_cancel` | 24 | Input: matches `mail.send_cancel` (forwarded from `mail.send_cancel`) |
| 45 | 8237 | `sources.reviews_target` | 72 | Configured `account` and `location` (`1..32` digits each) for review paths and name checks |
| 46 | 8238 | `sources.recipient_blob_long` | 104 | Outlet: matches `mail.recipient_blob_long`; `blob_bytes` `1..128` |
| 47 | 8239 | `sources.send_wanted_long` | 160 | Input: matches `mail.send_wanted_long`; `recipient_blob_bytes` `1..128` |
| 48 | 8240 | `sources.send_wanted_page` | 168 | Input: matches `mail.send_wanted_page`; adds `window_closes_utc` |
| 49 | 8241 | `hooks.received` | 48 | From `hooks_library`; input of `hooks_in`, same layout as `sources.hook_received` |

`hooks.received` at index 49 is the library entry the inbox system uses as the webhook input.
`hooks_in` reads it instead of the unused `sources.hook_received` at index 25.

## Allow-list hashing

Only the SHA-256 hash of a chat id (`SHA-256("tg:chat:<decimal>")`) is stored in `sources.chat_added` and
`sources.chat_removed`. Plain signed 64-bit Telegram chat ids are never written to any event because for direct
messages `chat.id` equals the sender's user id, which is personal data.

## Limits and codes

- Channel numbers: `1` Telegram, `2` business profile reviews, `3` page message, `4` page comment,
  `5` instagram message, `6` instagram comment, `7` notification mail. Channels: `1..16`.
- Notification mail submit limits: up to `16` sites (name `1..32` B), `4` worker hashes, `1024` dedup digests,
  `32` digest ids per `inbox_known`, rate default `120`/hour (max `256`, `0` keeps default), max text `1048576` B.
- Tool declaration rows live in `sources_submit_table.c` (`inbox_submit`, `inbox_known`, family `inbox`).
- Hook products: `1` page, `2` instagram. Own accounts cap: `8`. Dedup cap: `256`. Items per body cap: `32`.
- Hook window defaults: `86400` s (direct message), `604800` s (comment), bounds `1..31536000` (`0` keeps current/default).
- Service numbers: `1` Telegram, `2` reviews, `3` Telegram send, `4` reviews send, `5` Page send, `6` Instagram send.
- Operations: `1` `getUpdates`, `2` list reviews, `3` refresh token, `4` send message, `5` reply review,
  `6` reply Page comment, `7` reply Page direct message, `8` reply Instagram comment, `9` reply Instagram message.
- Allow-list capacity: `64` chats.
- Telegram poll defaults: `period_s = 60` (`10..86400`), `timeout_s = 0` (`0..60`), `limit = 20` (`1..64`, capped by `EV_MAX_MOST = 64`).
- Reviews poll defaults: `page_size = 50`, `pages_max = 3`, `period_s = 3600` (`60..86400`), `cold_start_days = 7` (`0..90`).
- Review reply limits: reply text `1..4096` B; review id `1..128` B lawful path segment; fail reason `5` too long.
- Page comment reply limits: reply text `1..8192` B; comment id `1..128` B lawful path segment; fail reason `5` too long.
- Page direct message reply limits: reply text `1..8192` B; sender id `1..128` B lawful path segment; window closed class `6`.
- Recipient blob long for Page comments: `blob_hash = SHA-256(comment id)`, `blob_bytes` `1..128`, `channel = 4`.
- Recipient blob long for Page direct messages: `blob_hash = SHA-256(sender id)`, `blob_bytes` `1..128`, `channel = 3`.
- Recipient blob long for Instagram comments: `blob_hash = SHA-256(comment id)`, `blob_bytes` `1..128`, `channel = 6`.
- Recipient blob long for Instagram messages: `blob_hash = SHA-256(sender id)`, `blob_bytes` `1..128`, `channel = 5`.
- Instagram comment and message replies: text `1..8192` B; id blob `1..128` B lawful path segment; message window class `6`.
- Stop reasons: `1` conflict (`409`), `2` credential refused (`401`), `3` permission refused (`403`, reviews), `4` location not found (`404`, reviews).
- Reject reasons: `1` `FULL`, `2` `BAD_CHANNEL`, `3` `BAD_HASH`, `4` `BAD_SETTING`, `5` `BAD_INPUT`, `6` `STOPPED`.
- `sources.lock` is generated by `python3 -I -B tools/evlock.py write systems/inbox/sources/catalog`.
- All reserved bytes must be zero. `evcat_values` enforces declared scalar bounds and zero padding.
