# posting.channels viber

Pure request codec and answer parser for the Viber Channels Post API in `systems/posting/channels/viber`.
Both modules live in one package so `tools/evborders.py` validates them as a single 4-segment subsystem module.

| Part | Target | Descriptor | Handles | Emits |
|---|---|---|---|---|
| Request codec | `:viber_request` | `viber_module` (`"viber.request"`) | `outcall.go` | `outcall.request`, `outcall.result` |
| Answer parser | `:viber_parse` | `viber_2_module` (`"viber.parse"`) | `outcall.answered` | `outcall.result` |

Both modules are pure: no allocation, no writable static data, no I/O, no recursion, and no calls into other modules.
The channel slot is `2` (`CHANNELS_SLOT_BROADCAST`), service is `2` (`CHANNELS_SERVICE_BROADCAST`), and outcome class is `record_only` (`2`).

## Request codec

Requests use `POST /pa/post` on `chatapi.viber.com` with `Content-Type: application/json` and `to_blob = 0`.
The auth template names the secret reference only: `GROUP(LITERAL("X-Viber-Auth-Token: "), SECRET("VIBER_AUTH_TOKEN"))`.
No credential byte ever enters an event, state, scratch buffer, or test expectation.

- `CHANNELS_OP_SEND` (`1`) with no media builds `{"from":"<member>","type":"text","text":"<escaped>"}`.
- `CHANNELS_OP_SEND` (`1`) with one JPEG media item builds `{"from":"<member>","type":"picture","text":"<caption>","media":"<url>"}`.
- Text is JSON-escaped through `lib/fmt/jw` (`json_w_string`), keeping valid Cyrillic UTF-8 verbatim and escaping quotes, backslashes, and bytes below `0x20`.
- `CHANNELS_OP_EDIT` (`2`), `DELETE` (`3`), `CHECK` (`4`), `TOKEN_REFRESH` (`5`), and `PUBLISH_STEP` (`6`) are refused before any call.
- Refusals emit `outcall.result` with `outcome = OUTCALL_OUTCOME_REFUSED` (`1`), `exchanged = 0`, `http_status = 0`, and `CHANNELS_DONE_FLAG_NOT_SENT` (`2`).
- `done_arg.error_code` distinguishes unsupported operations (`9001`) from service, config, member, and content refusals (`9002..9016`).

Because `outcall.go` does not carry post text or media URLs, `viber.request` reads `viber.config` (slot 0) and `viber.draft` (slot 1).
`viber.config` carries the optional `editorial_channel_desc` and the route's super-admin `member_id` (up to 64 bytes).
When `viber.config.member_id_bytes` is 0, `resolve_member` falls back to `channels_call_arg.ref` (up to 31 bytes) for `SEND`.

## Limits

Limits come from `editorial_channel_desc` when `has_desc` is set, with fallbacks when a field is 0:

| Limit | Descriptor (`channels.md`) | Fallback | Error code |
|---|---:|---:|---:|
| Text characters (code points) | 768 | 7,000 | 9008 |
| Picture caption characters | 768 | 768 | 9009 |
| Picture URL bytes (`https://`) | unspecified | 2,000 | 9012 / 9013 |
| Image count | 1 | 1 | 9011 |
| Image format | `JPEG` (`1`) | `JPEG` (`1`) | 9014 |
| Image byte size | 1,048,576 | 1,048,576 | 9015 |

`docs/posting/channels.md` sets text limit to `768` characters, whereas the task fallback text limit is `7,000` characters.
When the descriptor is provided, `768` applies; without a descriptor, `7,000` applies.
Note that `editorial.post_drafted` caps text at `8,192` bytes, so 7,000 Cyrillic characters (14,000 bytes) cannot fit in `viber_draft.text`.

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

For `status = 3`, `viber_parse_body` keeps a sanitized copy of `status_message` (up to 128 bytes, control bytes replaced by spaces) in `viber_parsed.status_message`.

## Known gaps outside this package

- `lib/io/httpsx/src/request.c` unconditionally writes `Authorization: ` before `outcall_request.auth`, and `lib/mod/outcall/catalog/outcall_catalog.h` has no header-name field.
  Sending `X-Viber-Auth-Token: <token>` verbatim on the wire requires extending those files outside this task's allowed paths.
- `channels_done_arg` has `error_code` only and no text field for `status_message`; only `viber_parse_body` (with caller `viber_parse_scratch`) returns `status_message`.
- `editorial.route_set` has no super-admin `member_id` field, and `outcall.go` does not carry post text or media URLs.
  The composition root must populate `viber.config` and `viber.draft` (or place short member ids in `channels_call_arg.ref`).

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
