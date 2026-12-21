# posting.channels viber

Pure request codec and answer parser for the Viber Channels Post API in `systems/posting/channels/viber`.
Both modules live in one package so `tools/evborders.py` validates them as a single 4-segment subsystem module.

| Part | Target | Descriptor | Handles | Emits |
|---|---|---|---|---|
| Request codec | `:viber_request` | `viber_module` (`"channels.viber_request"`) | `outcall.go` | `outcall.request`, `outcall.result` |
| Answer parser | `:viber_parse` | `viber_2_module` (`"channels.viber_parse"`) | `outcall.answered` | `channels.refusal_text`, `outcall.result` |

Both modules are pure: no allocation, no writable static data, no I/O, no recursion, and no calls into other modules.
The channel slot is `2` (`CHANNELS_SLOT_BROADCAST`), service is `2` (`CHANNELS_SERVICE_BROADCAST`), and outcome class is `record_only` (`2`).

## Request codec

`viber_on_go` checks `posting.content`, limits, routes, and operations, then refuses every Viber call before sending
with `OUTCALL_OUTCOME_REFUSED` (`1`), `exchanged = 0`, `http_status = 0`, `CHANNELS_DONE_FLAG_NOT_SENT` (`2`), and
`CHANNELS_REFUSE_UNSUPPORTED_OP` (`1`). It never emits `outcall.request` while the transport cannot send the
`X-Viber-Auth-Token` header verbatim.

The internal request builder (`src/viber_request_body.c`) targets `POST /pa/post` on `chatapi.viber.com` with
`Content-Type: application/json` and `to_blob = 0`.
Its auth template names the secret reference only: `GROUP(LITERAL("X-Viber-Auth-Token: "), SECRET("VIBER_AUTH_TOKEN"))`.
No credential byte ever enters an event, state, scratch buffer, or test expectation.

- `CHANNELS_OP_SEND` (`1`) with no media builds `{"from":"<member>","type":"text","text":"<escaped>"}`.
- `CHANNELS_OP_SEND` (`1`) with one JPEG media item builds `{"from":"<member>","type":"picture","text":"<caption>","media":"<url>"}`.
- Text is JSON-escaped through `lib/fmt/jw` (`json_w_string`), keeping valid Cyrillic UTF-8 verbatim and escaping quotes, backslashes, and bytes below `0x20`.
- `CHANNELS_OP_EDIT` (`2`), `DELETE` (`3`), `CHECK` (`4`), `TOKEN_REFRESH` (`5`), and `PUBLISH_STEP` (`6`) are refused before any call.
- Refusals emit `outcall.result` with `outcome = OUTCALL_OUTCOME_REFUSED` (`1`), `exchanged = 0`, `http_status = 0`, and `CHANNELS_DONE_FLAG_NOT_SENT` (`2`).
- `done_arg.error_code` uses the shared `CHANNELS_REFUSE_*` codes: `UNSUPPORTED_OP` (`1`), `CONTENT_MISSING` (`2`), `OVER_LIMIT` (`3`), `BAD_ROUTE` (`4`).
- In `viber_on_go`, an `outcall.go` for another `service` is ignored silently so multiple codecs share one `outcall.queue`.

`viber.request` reads the shared selector `"posting.content"` (slot 0) and requires `approved == 1`, matching `pub_id`,
`revision`, and `channel`. The super-admin `member_id` comes from `EDITORIAL_ROUTE_ID_MEMBER` (`5`) with fallback to
`channels_call_arg.ref` (up to 31 bytes). Media uses `images[0]` with a valid `https://` URL.

## Limits

Limits come from `editorial_channel_desc` when `has_desc` is set, with fallbacks when a field is 0:

| Limit | Descriptor (`channels.md`) | Fallback | Refusal code |
|---|---:|---:|---:|
| Text characters (code points) | 768 | 7,000 | `OVER_LIMIT` (3) |
| Picture caption characters | 768 | 768 | `OVER_LIMIT` (3) |
| Picture URL bytes (`https://`) | unspecified | 2,000 | `OVER_LIMIT` (3) / `CONTENT_MISSING` (2) |
| Image count | 1 | 1 | `OVER_LIMIT` (3) |

Image format and raw image byte size are not carried by `posting.content`; they belong to media ingestion before
publication. `docs/posting/channels.md` sets text limit to `768` characters; without a descriptor, `7,000` applies.

## Answer parser

`viber_parse_body` (taking caller-supplied `viber_parse_scratch`) parses HTTP 200 JSON bodies with `lib/fmt/jpull` (`skip_overlong = true`, max depth 64).
`message_token` is validated as 1 to 19 ASCII decimal digits with no sign, decimal point, exponent, or leading zero, and kept verbatim as text.
It is never converted through a floating-point type or signed 64-bit integer.

| Input | Outcome | `exchanged` | `done_arg` |
|---|---|---:|---|
| HTTP 200, `status = 0`, `status_message = "ok"`, valid token | `OK` (`0`) | 1 | `EXCHANGED`, `remote_id = token` |
| HTTP 200, `status` in `{1, 3, 4, 7}` | `REFUSED` (`1`) | 1 | `EXCHANGED`, `error_code = status` |
| HTTP 200, `status` in `{2, 10}` | `UNAUTHORIZED` (`6`) | 1 | `EXCHANGED`, `error_code = status` |
| HTTP 200, `status = 12` | `LIMITED` (`7`) | 1 | `EXCHANGED`, `error_code = 12`, `retry_after_s = 360` |
| HTTP 200, `status` undocumented (`5, 6, 8, 9, 11`, `>= 13`) | `BAD_ANSWER` (`4`) | 1 | `EXCHANGED`, `error_code = status` |
| HTTP 200, bad JSON, missing/duplicate keys, bad token | `BAD_ANSWER` (`4`) | 1 | `EXCHANGED` |
| HTTP 500..599 | `UNKNOWN` (`9`) | 1 | `EXCHANGED`, `retry_after_s` clamped to 3,600 |
| HTTP 429 | `LIMITED` (`7`) | 1 | `EXCHANGED`, `retry_after_s` in `360..3600` |
| HTTP 401, 403 | `UNAUTHORIZED` (`6`) | 1 | `EXCHANGED` |
| Other HTTP status | `BAD_ANSWER` (`4`) | 1 | `EXCHANGED` |
| Driver `UNREACHABLE` / `TLS` (`1`, `2`) | `UNREACHABLE` (`2`) | preserved | `NOT_SENT` or `EXCHANGED` |
| Driver `TIMEOUT` (`3`) | `TIMEOUT` (`3`) | preserved | `NOT_SENT` or `EXCHANGED` |
| Driver `TOO_LARGE` / `BAD_ANSWER` (`4`, `5`) | `BAD_ANSWER` (`4`) | 1 | `EXCHANGED` |
| Driver `NO_SECRET` (`6`) | `NOT_CONFIGURED` (`8`) | 0 | `NOT_SENT` |
| Driver `BUSY` (`7`) | `LIMITED` (`7`) | 0 | `NOT_SENT` |
| Driver `NO_ROOM` / `AGAIN` / unknown (`8`, `9`, `> 9`) | `UNKNOWN` (`9`) | 1 | `EXCHANGED` |

On `REFUSED` with a non-empty `status_message`, `viber_on_answered` emits `channels.refusal_text` (sanitized via
`channels_sanitize_refusal`, up to 128 bytes) before `outcall.result`.
`viber_2_module` owns selector `"channels.viber_parse"` (last 4 Viber gos, cleared on `rt.started`) and ignores
`outcall.answered` events whose `go_seq` is not in the table.

## Address recording

Recorded Viber answers carry only `status`, `status_message` and `message_token`; no answer holds an address and
neither this README nor the posting notes states an address form. The parser emits no `channels.address`; a live Viber
post keeps an empty address.

## Known gaps outside this package

- `lib/io/httpsx/src/request.c` unconditionally writes `Authorization: ` before `outcall_request.auth`, and
  `lib/mod/outcall/catalog/outcall_catalog.h` has no header-name field. Because `lib/fmt/cred` cannot name a custom
  header either, `viber_on_go` refuses before any call with `CHANNELS_REFUSE_UNSUPPORTED_OP` (`1`) instead of sending
  the token inside `Authorization: `.

## Assumed, to check against the live service

- `status = 0` always includes `"status_message":"ok"` and a positive 1 to 19 digit integer `message_token`.
- `status = 1..12` match the exact HTTP 200 JSON shape `{"status":N,"status_message":"..."}` and mean nothing was posted.
- `status = 10` means permission refused and is treated as `UNAUTHORIZED` (halting the channel).
- Picture posts accept an empty caption string `""`.
- Member ids are 1 to 64 printable ASCII bytes (`0x21..0x7E`).
- `HTTPS_TOO_LARGE` (`4`) is treated as `BAD_ANSWER` with `exchanged = 1` so an oversized reply after sending is never treated as a clean failure.
- No live requests or real tokens were used; all test fixtures are invented.

## Tests and fuzz target

- `viber_request_build_test`: text send, picture send, empty caption, `call_arg.ref` fallback, unsupported ops, wrong service.
- `viber_request_limits_test`: literal limits, Cyrillic at and over 768, fallback 7,000, URL 2,000, bad URL/format/count/size, JSON escaping, bad UTF-8.
- `viber_request_secret_test`: secret template check, fill with fake token, scan all emitted events for absence of credential bytes.
- `viber_request_stored_test`: missing reads, mismatched draft, bad member id, extreme lengths, budget clamp, descriptor service mismatch.
- `viber_parse_answer_test`: status 0 with 19-digit token above `INT64_MAX`, statuses 1/2/3/4/7/10/12, sanitized `status_message`, undocumented/13+ statuses, blob answer.
- `viber_parse_unknown_test`: HTTP 5xx, 429/401/403/unexpected statuses, driver failures, bad tokens, malformed/truncated JSON, missing blob/short tail.
- `viber_parse_fuzz`: arbitrary bytes as answer body never crash and never yield `OK` without `status = 0`, `status_message = "ok"`, and a valid 1 to 19 digit token.
