# mail.reply_rules

Pure helper for `systems/inbox/mail/replies` that holds the argument-only reply rules: field checks, the state-move
table, the rejection reason texts, id derivation, saturating time arithmetic, and the answer-window pickers.
It holds no state, does no I/O, allocates nothing, and depends only on the inbox mail catalog and `lib/fmt/sha256`.

## Field checks

- `mail_reply_all_zero` is true for a null pointer, for count 0, and when every counted byte is 0.
- `mail_reply_valid_channel` accepts channels `1..16`; 0 and 17 or above are false.
- `mail_reply_valid_author` accepts person kind 1 with `person >= 1`, and model kind 2 with `person == 0`.
  Any other kind, person with 0, or model with a nonzero person is false.
- `mail_reply_valid_retention` accepts days `1..365`; 0 and 366 or above are false.
- `mail_reply_is_open_state` is true for drafted (1), approved (2), ready (3), failed (5), and unknown (6).
- `mail_reply_is_closed_state` is true for sent (4) and withdrawn (7).

## States and moves

States are empty (0), drafted (1), approved (2), ready (3), sent (4), failed (5), unknown (6), withdrawn (7).
`mail_replies_can_move` refuses any state above 7. Allowed moves are exactly:

- empty -> drafted.
- drafted -> drafted, approved, withdrawn.
- approved -> drafted, ready, withdrawn.
- ready -> drafted, sent, failed, unknown, withdrawn.
- sent -> none; withdrawn -> none.
- failed -> drafted, approved, withdrawn.
- unknown -> sent, failed.

`mail_replies_reason_text` maps 0..17 to these exact sentences; any code above 17 returns
`Unknown reply rejection reason.`

| Code | Sentence |
|---:|---|
| 0 | ok |
| 1 | The replies table has 256 open replies and cannot accept another draft. |
| 2 | The reply id does not exist in the replies state. |
| 3 | The thread id has no recorded inbound message and recipient mark. |
| 4 | The request carries an invalid field value or non-zero reserved bytes. |
| 5 | The hash field is all zeroes or malformed. |
| 6 | The channel number is outside 1 to 16. |
| 7 | The author kind must be person or model. |
| 8 | A person identifier greater than zero is required for this action. |
| 9 | The reply cannot make that state transition from its current state. |
| 10 | The approved hash or revision does not match the current draft. |
| 11 | A person rewrite must change the text hash; disclosure stays set on model drafts. |
| 12 | The channel answer window for this thread has already closed. |
| 13 | Another reply for this thread is already ready and in flight. |
| 14 | A reply with unknown outcome cannot be made ready until a person resolves it. |
| 15 | The answer window exceeds the allowed maximum of 31536000 seconds. |
| 16 | A reply with this thread and nonce already exists. |
| 17 | The far-side answer window for this record has already closed. |

## Ids

- `mail_replies_derive_id` hashes `thread_id[16] || nonce[16]` with SHA-256 and copies the first 16 bytes.
- `mail_reply_derive_msg_id` hashes `channel[1] || ext_hash[32] || thread_hash[32]` and copies 16 bytes.
- `mail_reply_derive_thread_id` hashes `channel[1] || thread_hash[32]` and copies 16 bytes.
- A null input or output pointer makes each derivation return false.

## Time arithmetic

- `mail_reply_time_seconds` divides microseconds by 1000000 and rounds negative values down, so -1 is -1 second.
- `mail_reply_add_days_sat` adds `days * 86400` and returns `INT64_MAX` when the sum would overflow.
- `mail_reply_add_window_sat` adds `window_s` and returns `INT64_MAX` when the sum would overflow.
- `mail_reply_bump_counter` adds 1 to a `uint32_t` unless it is already `UINT32_MAX`.

## Answer windows

- `mail_reply_pick_closed_window` ignores a record or channel limit at or below 0.
- A limit is hit when `now_utc >= limit`; if both are hit, record wins on an earlier or equal limit and returns 17.
- Otherwise a hit channel limit returns 12, and no hit returns 0. The output gets the chosen limit, or 0 when none.
- `mail_reply_pick_effective_close` returns false and leaves the output untouched when both limits are at or below 0.
  Otherwise it writes the smallest positive limit and returns true.

## Event field checks

All functions below return 0 when accepted, or the rejection code shown; boolean checks return true when accepted.

- `mail_reply_check_draft_fields`: reserved zero and `text_bytes <= 1048576` else 4; nonzero thread id else 3;
  nonzero text hash else 5; nonzero nonce else 4; author kind 1 or 2 else 7; valid author-person pair else 8.
- `mail_reply_check_edit_fields`: reserved and `text_bytes <= 1048576` else 4; text hash nonzero else 5;
  author kind 1 or 2 else 7; valid author-person pair else 8.
- `mail_reply_check_rewrite_fields`: reserved and `text_bytes <= 1048576` else 4; person nonzero else 8;
  text hash nonzero else 5.
- `mail_reply_check_approve_fields`: reserved else 4; person nonzero else 8; revision nonzero else 4.
- `mail_reply_check_withdraw_fields`: reserved else 4; person nonzero else 8.
- `mail_reply_check_resolve_fields`: reserved else 4; person nonzero else 8; resolution 1 or 2 else 4.
- `mail_reply_check_window_set_fields`: reserved else 4; channel 1..16 else 6; `window_s <= 31536000` else 15.
- `mail_reply_check_sent_fields`: reserved else 4; far-side id hash nonzero else 5.
- `mail_reply_next_disclosure_version` returns 0 when disclosure is 0, else `existing` if nonzero, else `version`.
- `mail_reply_valid_receive_fields` requires reserved zero, `text_bytes <= 1048576`, channel 1..16, and all four
  receive hashes nonzero.
- `mail_reply_valid_drafted_fields` requires channel 1..16, valid author pair, disclosure equal to model (2),
  `text_bytes <= 1048576`, reserved zero, and nonzero reply id and text hash.
- `mail_reply_check_editable_fields`: swept else 9; unknown state (6) else 14; state may move to drafted else 9;
  revision not `UINT32_MAX` else 4.
- `mail_reply_check_approve_slot_fields`: swept else 9; disclosure differs from model_drafted else 4;
  unknown state (6) else 14; state may move to approved else 9.
- `mail_reply_approve_matches` requires the event revision to equal the expected revision and the expected hash
  to equal the text hash.
- `mail_reply_valid_revised_fields` requires a valid author pair, event revision above the current revision,
  `text_bytes <= 1048576`, nonzero text hash, and reserved zero.
- `mail_reply_valid_approved_fields` requires person nonzero, matching revision and disclosure, matching
  approved hash, and reserved zero.

## Layout

| File | Content |
|---|---|
| `reply_rules.h` | all public declarations and the mail catalog include |
| `src/reply_rules_state.c` | state checks, the move table, and the reason texts |
| `src/reply_rules_id.c` | id derivation, second conversion, and saturating adds |
| `src/reply_rules_window.c` | closed-window and effective-close pickers, and counter bump |
| `src/reply_rules_checks.c` | event field checks |
| `tests/reply_rules_state_test.c` | whole move table, field edges, and exact reason texts |
| `tests/reply_rules_id_test.c` | pinned ids, time floor, and saturation limits |
| `tests/reply_rules_window_test.c` | window edges, tie-break, and counter saturation |
| `tests/reply_rules_fields_test.c` | accepted and refused edges for the handler field checks |
| `tests/reply_rules_fold_fields_test.c` | accepted and refused edges for the fold field checks |
| `tests/reply_rules_refusal_test.c` | author kind and state refusals, and guarded window outputs |
| `tests/reply_rules_refusal_output_test.c` | null id derivation refusals and guarded output edges |
| `tests/reply_rules_fuzz.c` | fuzz target over the public checks, id derivation, time and windows |
