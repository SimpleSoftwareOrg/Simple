# inbox.mail catalog

The catalog of the `mail` subsystem of `systems/inbox` (system 8, scope 1, kinds from 4096).
All 62 entries are external and consumed. It imports `clock_library`, `call_library`, `declare_library`, and
`io_library`.
No own entry carries a variable tail or any text byte.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Entries

| Index | Kind | Entry | Fixed (B) | Notes |
|---:|---:|---|---:|---|
| 0 | 4096 | `mail.receive_message` | 136 | Request with hashes only (`ext_id_hash`, `thread_key_hash`, `text_hash`, `sender_hash`) |
| 1 | 4097 | `mail.mark_seen` | 24 | Request: `message_id[16]`, `person` (`u32` >= 1) |
| 2 | 4098 | `mail.mark_answered` | 24 | Request: `message_id[16]`, `person` (`u32` >= 1) |
| 3 | 4099 | `mail.mark_dropped` | 24 | Request: `message_id[16]`, `person` (`u32` >= 1) |
| 4 | 4100 | `mail.set_retention` | 8 | Request: `open_days` 1..365, `closed_days` 1..365, `channel` 1..16 |
| 5 | 4101 | `mail.thread_opened` | 32 | Fact: `thread_id[16]`, `opened_utc`, `channel` |
| 6 | 4102 | `mail.message_received` | 112 | Fact: `message_id[16]`, `thread_id[16]`, `text_hash[32]`, `sender_hash[32]`, `received_utc`, `text_bytes`, `channel` |
| 7 | 4103 | `mail.message_seen` | 32 | Fact: `message_id[16]`, `changed_utc`, `person`, `channel` |
| 8 | 4104 | `mail.message_answered` | 32 | Fact: `message_id[16]`, `changed_utc`, `person`, `channel` |
| 9 | 4105 | `mail.message_dropped` | 32 | Fact: `message_id[16]`, `changed_utc`, `person`, `channel` |
| 10 | 4106 | `mail.message_removed` | 64 | Fact: `message_id[16]`, `blob_hash[32]`, `removed_utc`, `channel`, `reason` (1..2) |
| 11 | 4107 | `mail.retention_set` | 8 | Fact: `open_days` 1..365, `closed_days` 1..365, `channel` |
| 12 | 4108 | `mail.rejected` | 24 | Fact: `subject[16]`, `reason` (1..7) |
| 13 | 4109 | `clock.tick` | 16 | From `clock_library` |
| 14 | 4110 | `mail.reply_draft` | 80 | Request: `thread_id[16]`, `text_hash[32]`, `nonce[16]`, `text_bytes`, `person`, `author_kind` (1..2) |
| 15 | 4111 | `mail.reply_edit` | 64 | Request: `reply_id[16]`, `text_hash[32]`, `text_bytes`, `person`, `author_kind` (1..2) |
| 16 | 4112 | `mail.reply_rewrite` | 64 | Request: `reply_id[16]`, `text_hash[32]`, `text_bytes`, `person` (>= 1) |
| 17 | 4113 | `mail.reply_approve` | 64 | Request: `reply_id[16]`, `expected_hash[32]`, `revision` (>= 1), `person` (>= 1) |
| 18 | 4114 | `mail.reply_withdraw` | 24 | Request: `reply_id[16]`, `person` (>= 1) |
| 19 | 4115 | `mail.reply_resolve_unknown` | 64 | Request: `reply_id[16]`, `far_id_hash[32]`, `person` (>= 1), `resolution` (1..2) |
| 20 | 4116 | `mail.set_answer_window` | 8 | Request: `window_s` (0..31536000), `channel` (1..16) |
| 21 | 4117 | `mail.reply_drafted` | 120 | Fact: `reply_id`, `thread_id`, `recipient_mark_hash`, `text_hash`, `created_utc`, `text_bytes`, `person`, `channel`, `author_kind`, `disclosure` |
| 22 | 4118 | `mail.reply_edited` | 72 | Fact: `reply_id`, `text_hash`, `changed_utc`, `revision` (>= 2), `text_bytes`, `person`, `author_kind`, `disclosure` |
| 23 | 4119 | `mail.reply_rewritten` | 72 | Fact: `reply_id`, `text_hash`, `changed_utc`, `revision` (>= 2), `text_bytes`, `person`, `author_kind`, `disclosure` |
| 24 | 4120 | `mail.reply_approved` | 72 | Fact: `reply_id`, `approved_hash`, `approved_utc`, `revision`, `person`, `disclosure` |
| 25 | 4121 | `mail.reply_ready` | 120 | Fact: `reply_id`, `thread_id`, `recipient_mark_hash`, `text_hash`, `ready_utc`, `revision`, `text_bytes`, `approved_by`, `channel`, `disclosure` |
| 26 | 4122 | `mail.reply_sent` | 64 | Fact: `reply_id`, `far_id_hash`, `sent_utc` |
| 27 | 4123 | `mail.reply_failed` | 32 | Fact: `reply_id`, `failed_utc`, `reason` (1..4) |
| 28 | 4124 | `mail.reply_unknown` | 32 | Fact: `reply_id`, `unknown_utc`, `reason` (1..5) |
| 29 | 4125 | `mail.reply_resolved` | 64 | Fact: `reply_id`, `far_id_hash`, `resolved_utc`, `person` (>= 1), `resolution` (1..2) |
| 30 | 4126 | `mail.reply_withdrawn` | 32 | Fact: `reply_id`, `withdrawn_utc`, `person` (>= 1) |
| 31 | 4127 | `mail.answer_window_set` | 8 | Fact: `window_s` (0..31536000), `channel` (1..16) |
| 32 | 4128 | `mail.reply_rejected` | 32 | Fact: `subject[16]`, `detail_utc`, `reason` (1..17) |
| 33 | 4129 | `mail.receive_window` | 48 | Request: `ext_id_hash[32]`, `window_closes_utc` (1..`INT64_MAX`), `channel` (1..16) |
| 34 | 4130 | `call.asked` | 32 | From `call_library` (text tail up to 65,472 B) |
| 35 | 4131 | `call.reply` | 16 | From `call_library` (text tail up to 65,488 B) |
| 36 | 4132 | `declare.row` | 48 | From `declare_library` (wire tail up to 32,768 B) |
| 37 | 4133 | `io.blob_part` | 24 | From `io_library` (blob part tail up to 65,480 B) |
| 38 | 4134 | `io.blob_close` | 32 | From `io_library` |
| 39 | 4135 | `mail.access_set` | 32 | Request: `thread_id[16]` (all zero = all threads), `end_utc` (0 = no end), `person` (>= 1), `enabled` (0..1) |
| 40 | 4136 | `mail.thread_erased` | 32 | Fact: `thread_id[16]`, `erased_utc`, `person` (>= 1) |
| 41 | 4137 | `mail.inbox_viewed` | 40 | Fact: `conn`, `thread_id[16]`, `person`, `items`, `action` (0..11), `outcome` (1..4), `caller` (1..5) |
| 42 | 4138 | `mail.inbox_answered` | 96 | Fact: `call`, `thread_id`, `reply_id`, `detail_utc`, `offset`, `items`, `action`, `outcome` (1..8), `reply_reason`, filters |
| 43 | 4139 | `clock.wake` | 8 | From `clock_library` |
| 44 | 4140 | `mail.setup_viewed` | 40 | Fact: metadata-only owner setup audit (`action` 0..6, `outcome` 1..4, `caller` 1..5) |
| 45 | 4141 | `mail.recipient_blob` | 104 | Request: matches `sources.recipient_blob` (hashes and byte length only, no raw id) |
| 46 | 4142 | `mail.send_wanted` | 160 | Outlet: matches `sources.send_wanted` (hashes and lengths only, no text or raw id) |
| 47 | 4143 | `mail.send_ended` | 64 | Input: matches `sources.send_ended` (`outcome` 1..3, `reason` 0..5, `http_status` 0..599) |
| 48 | 4144 | `mail.send_cancel` | 24 | Outlet: matches `sources.send_cancel` (`reason` 1 withdrawn, 2 edited, 3 erased) |
| 49 | 4145 | `mail.reply_unsupported` | 32 | Fact: reply channel has no sender; `replies` returns `ready` to `approved` |
| 50 | 4146 | `mail.send_refused` | 32 | Fact: actor send-time refusal (`reason` 1..11) |
| 51 | 4147 | `mail.thread_linked` | 32 | Fact: `thread_id[16]`, `linked_utc`, `person_id` (>= 1), `linked_by` (>= 1) |
| 52 | 4148 | `mail.thread_unlinked` | 32 | Fact: `thread_id[16]`, `unlinked_utc`, `person_id` (>= 1), `unlinked_by` (>= 1) |
| 53 | 4149 | `mail.link_viewed` | 40 | Fact: metadata-only link audit (`action` 0..2, `outcome` 1..4, `caller` 1..5) |
| 54 | 4150 | `mail.reply_failed_too_long` | 32 | Fact: `reply_id`, `failed_utc`, `reason` (`5` too long) |
| 55 | 4151 | `mail.recipient_blob_long` | 104 | Request: matches `sources.recipient_blob_long`; `blob_bytes` `1..128` |
| 56 | 4152 | `mail.send_wanted_long` | 160 | Outlet: matches `sources.send_wanted_long`; `recipient_blob_bytes` `1..128` |
| 57 | 4153 | `mail.reply_failed_window_closed` | 32 | Fact: `reply_id`, `failed_utc`, `reason` (`6` window closed) |
| 58 | 4154 | `mail.send_wanted_page` | 168 | Outlet: matches `sources.send_wanted_page`; adds `window_closes_utc` |
| 59 | 4155 | `io.blob_stored` | 56 | From `io_library`; reply of the blob driver for long-list answers |
| 60 | 4156 | `mail.waiting_summary` | 16 | Outlet: `oldest_received_utc` (`int64_t`), `waiting_count` (`0..1024`), `replies_pending_count` (`0..256`) |
| 61 | 4157 | `mail.waiting_for_posting` | 16 | Outlet: same fields as `mail.waiting_summary`; routed to posting |

## Limits and codes

- Channels: `1..16`. Text size bound: `0..1048576` bytes. Retention bounds: `1..365` days (defaults 30 open, 7 closed).
- Answer window bound: `0..31536000` seconds (`0` means no limit).
- Waiting summary and posting counts: `waiting_count` `0..1024`, `replies_pending_count` `0..256`, oldest arrival `0`
  when none.
- Message states: `0` empty, `1` new, `2` seen, `3` answered, `4` dropped (`dismissed` in `reading.md`), `5` removed (`expired` in `reading.md`).
- Reply author kinds: `1` person, `2` model.
- Reply states: `0` empty, `1` drafted, `2` approved, `3` ready, `4` sent, `5` failed, `6` unknown, `7` withdrawn.
- Unknown resolutions: `1` sent, `2` not sent.
- Reply fail reasons: `1` refused, `2` unreachable, `3` bad config, `4` not sent, `5` too long, `6` window closed.
- Reply unknown reasons: `1` restart, `2` lost, `3` timeout, `4` bad answer, `5` lease expired.
- Removal reasons: `1` open retention, `2` closed retention.
- Reject reasons: `1` `FULL`, `2` `BAD_CHANNEL`, `3` `BAD_HASH`, `4` `BAD_RETENTION`, `5` `BAD_TRANSITION`, `6` `NOT_FOUND`, `7` `BAD_INPUT`.
- Reply reject reasons: `1..17` (`12` channel window closed, `17` record window closed; see
  `systems/inbox/mail/replies/README.md`).
- `mail.lock` is generated by `python3 -I -B tools/evlock.py write systems/inbox/mail/catalog`.
- All reserved bytes must be zero. `evcat_values` enforces declared scalar bounds and zero padding.
