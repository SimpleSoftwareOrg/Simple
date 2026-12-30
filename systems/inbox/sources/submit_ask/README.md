# sources.submit_ask

Pure tool-answering module for submitting extracted notification mails into `systems/inbox` (subsystem `sources`).
It holds no writable static data, performs no I/O, reads no blob bytes, and calls no other module.

Tool family name: `inbox` (`docs/posting/reading.md` keeps inbound messages in `systems/inbox`, separate from
`systems/posting`).
Declaration rows live in `sources/catalog/sources_submit_table.c`, declared by `declare.rows` in `inbox.system`.
Calls arrive across `inbox.foreign` as `call.request_8` and are unwrapped by `call.unwrap_8` into `call.asked`.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Actions

| Index | Name | Role |
|---:|---|---|
| 0 | `inbox_submit` | Submits one mail by blob reference (`site`, `message_id`, `time_utc`, `sender`, `thread`, `text_blob`) |
| 1 | `inbox_known` | Checks up to 32 `message_id` digests for one `site`; returns one bit per id (`'1'`/`'0'`) and stores nothing |

Inline `text` in `inbox_submit` is refused with `refused: upload the text and pass its blob reference.`.

## Digests only

`message_id`, `sender`, `thread`, and every item of `message_ids` must be exactly 64 lowercase hex characters
(the worker's keyed or plain SHA-256 digest; the module does not care which), and not all zero.
Any missing value, wrong type, uppercase digit, wrong length, all-zero digest, or raw text is refused with reason 11
(`refused: send a 64-character lowercase hex digest.`).
Nothing of the refused value is echoed in any emitted entry or reply.

Because tool call arguments are recorded inside the stored call entry (`call.request_8` and `call.asked`), a raw value
sent by a broken worker still sits in that one stored call entry.
That is why the worker must compute the digests first before sending the tool call.

## Caller gating

Today `call_request.ticket` carries a caller class (`CALL_CALLER_PERSON = 1`, `CALL_CALLER_READER = 2`,
`CALL_CALLER_LOGGED = 3`, `CALL_CALLER_DESK = 4`, `CALL_CALLER_INBOX = 5`) and a directory `person` id (`uint32_t`), not a
cryptographic client identity hash.
This module fails closed unless all three hold:

- `ticket.caller == CALL_CALLER_INBOX` (5)
- `ticket.person != 0`
- `SHA-256("inbox:worker:" || u32_le(ticket.person))` is in the allow-list set by `sources.submit_settings` (max 4).

The authorization check runs before JSON parsing, site lookup, dedup lookup, or rate limiting.
A refused caller receives the exact same refusal (`refused: caller not permitted.`) regardless of site, id, or body,
and the refusal is recorded in `sources.submit_refused`.

## Refusal sentences

| Reason | Code | Sentence |
|---|---:|---|
| Caller | 1 | `refused: caller not permitted.` |
| Rate | 2 | `refused: slow down.` |
| Site | 3 | `refused: unknown site.` |
| Inline | 4 | `refused: upload the text and pass its blob reference.` |
| Too large | 5 | `refused: text exceeds 1048576 bytes.` |
| Hash | 6 | `refused: invalid blob hash.` |
| Time | 7 | `refused: invalid time.` |
| Field | 8 | `refused: invalid argument.` |
| Batch | 9 | `refused: too many message ids (max 32).` |
| Unavailable | 10 | `refused: inbox submit is not available.` |
| Digest | 11 | `refused: send a 64-character lowercase hex digest.` |

## Limits and dedup behaviour

- Sites: up to `16` closed ASCII marks (`[a-z0-9_-]`, `1..32` bytes), configured by `sources.submit_settings`.
- Worker identities: up to `4` SHA-256 hashes, configured by `sources.submit_settings`.
- Dedup ring: last `1,024` `SHA-256("inbox:mail:dedup:" || u8(site_len) || site || ext_id_hash)` digests.
  Beyond 1,024 distinct accepted messages, the oldest entry is overwritten and forgotten.
  A very late repeat submitted after eviction is treated as new and stored again (downstream `mail.messages` also
  deduplicates while its own record remains in state).
- Rate limit: exact 3,600-second sliding window per worker identity using the event header time (`time_us / 1000000`).
  Default `120` submits/hour (`0` in settings keeps current/default); max setting `256`.
  If the clock moves backward relative to a stored timestamp, that timestamp stays counted until the window passes.
- Blob byte bound: default `1,048,576` bytes (`0` in settings keeps current/default). Blob bytes are never read.
- `inbox_known` batch cap: `32` message id digests per call.

## Emitted entries

- Accepted `inbox_submit`: `sources.message_ready` (136 B, `channel = 7`), `sources.submit_seen` (80 B),
  `sources.submit_answered` (`STORED`, `"stored"`), and `call.reply` (`is_error = 0`, `"stored"`).
- Duplicate `inbox_submit`: `sources.submit_answered` (`KNOWN`, `"known"`) and `call.reply` (`is_error = 0`, `"known"`).
- `inbox_known`: `sources.submit_answered` (`BITS`, bitmask + bit string) and `call.reply` (`is_error = 0`, bit string).
- Refused call: `sources.submit_refused` (40 B), `sources.submit_answered` (`REFUSED`, reason), and `call.reply`
  (`is_error = 1`, sentence).

## Tests

- `tests/submit_ask_submit_test.c`: accepted submit, repeat known, per-site dedup, known bits, refold.
- `tests/submit_ask_auth_test.c`: caller classes, zero and unlisted workers, silent envelope drops, four-worker list.
- `tests/submit_ask_limits_test.c`: pinned limits, rate window, dedup ring, oversized blob, batch cap, site cap.
- `tests/submit_ask_privacy_test.c`: inline text, raw digests, bad hash, header and argument time, unknown keys.
- `tests/submit_ask_refusal_test.c`: open-args, tool range, missing fields, blob shape, time, known keys, broken.
- `tests/submit_ask_fuzz.c`: arbitrary calls, settings, seen and refused folds, and bound checks.
