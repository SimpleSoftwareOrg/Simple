# mail.actor

Pure outbound reply gatekeeper in `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no clock, and never reads reply text bytes.
It checks hashes, lengths, approval state, disclosure agreement, thread status, answer windows for Page and
Instagram messages, and recipient blob availability.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Contract

- Reads selectors `mail.actor`, `mail.messages`, `mail.replies`, and `mail.inbox_access`.
- On `mail.reply_ready`, checks that the reply exists, is unswept, is in state `approved`, matches the ready event,
  has `disclosure == model_drafted` (with non-zero `disclosure_version` when `model_drafted == 1`), and belongs to a
  thread that is not erased and still has a `new` or `seen` message.
- On unsupported channels (`channel` other than `1` Telegram, `2` reviews, `3` Page message, `4` Page comment,
  `5` Instagram message, and `6` Instagram comment), emits `mail.reply_unsupported` so `mail.replies` returns the
  reply to `approved` without sending.
- On channels `1` Telegram, `2` reviews, `3` Page message, `4` Page comment, `5` Instagram message, and `6`
  Instagram comment, checks text length `1..8192`, no in-flight send on the thread, and a matching recipient blob
  (`1..20` bytes on Telegram, `1..128` bytes on reviews, Page and Instagram messages and comments, non-zero hash),
  then emits `mail.send_wanted_long` on channels `2`, `4`, and `6`, `mail.send_wanted_page` with the thread's
  `window_closes_utc` on channel `3` and channel `5`, and `mail.send_wanted` on channel `1`.
- For channels `3` and `5` the answer window is checked again at the actor's host event time before any send; a
  closed window emits `mail.reply_failed_window_closed` (class `window closed`, reason `6`) without a sender call.
- A sender failure that is `NOT_SENT` with status `0` on channel `3` or `5` after the window closed is also
  classified as `mail.reply_failed_window_closed`, so a reply approved inside the window but attempted after it
  ends `failed`.
- Because `evstep_blob` only exposes blobs whose 32-byte hash appears in the triggering payload (`mail.reply_ready`
  carries `text_hash`, not the recipient hash), `mail_actor` checks the recorded recipient metadata while
  `lib/drv/https` re-verifies that both blobs exist with exact length and SHA-256 before sending.
- On `mail.send_ended`, emits `mail.reply_sent`, `mail.reply_failed`, or `mail.reply_unknown` for an in-flight reply
  still in state `ready`.
- On `mail.reply_withdrawn`, `mail.reply_edited`, `mail.reply_rewritten`, or `mail.thread_erased`, emits
  `mail.send_cancel` for any matching in-flight send and clears its slot.
- On `rt.started`, emits `mail.reply_unknown` with reason `1` (restart) for every in-flight send.

## Limits

| Limit | Value | Past the limit |
|---|---:|---|
| Recipient blob slots | 256 | New threads ignored |
| Concurrent in-flight sends | 16 | Refused (`IN_FLIGHT`, reason 9) and marked `failed` (`NOT_SENT`) |
| Sends in flight per thread | 1 | Refused (`IN_FLIGHT`, reason 9) |
| Telegram text length | 1..8192 bytes | Refused (`BAD_LENGTH`, reason 8) and marked `failed` (`NOT_SENT`) |
| Telegram recipient blob length | 1..20 bytes | Refused (`BAD_LENGTH`, reason 8) |
| Reviews id, Page and Instagram message sender id, and comment id blob length | 1..128 bytes | Refused (`BAD_LENGTH`, reason 8) |

## Tests

- `tests/mail_actor_test.c`: happy paths for supported channels, unsupported channels, missing
  recipient, erased and dismissed threads, long text, outcomes, withdraw, and pinned limits.
- `tests/mail_actor_refusal_test.c`: each send refusal code, window-closed refusal, and failed or
  unknown send outcomes, checking no send event is written past a refusal.
- `tests/mail_actor_fuzz.c`: arbitrary ready, ended, started, and seeded reply events with refold.
