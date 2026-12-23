# posting.channels viber

Pure request codec and answer parser for the Viber Channels Post API in `systems/posting/channels/viber`.
Both modules live in one package so `tools/evborders.py` validates them as a single 4-segment subsystem module.

| Part | Target | Descriptor | Handles | Emits |
|---|---|---|---|---|
| Request codec | `:viber_request` | `viber_module` (`"channels.viber_request"`) | `outcall.go` | `outcall.request_headers`, `outcall.result` |
| Answer parser | `:viber_parse` | `viber_2_module` (`"channels.viber_parse"`) | `outcall.answered_headers` | `channels.refusal_text`, `outcall.result` |

Both modules are pure: no allocation, no writable static data, no I/O, no recursion, and no calls into other modules.
The channel slot is `2` (`CHANNELS_SLOT_BROADCAST`), service is `2` (`CHANNELS_SERVICE_BROADCAST`), and outcome class is `record_only` (`2`).

## Request codec

`viber_on_go` checks `posting.content`, limits, routes, and operations, then emits `outcall.request_headers`
for an accepted send and `outcall.result` with `OUTCALL_OUTCOME_REFUSED` (`1`), `exchanged = 0`, `http_status = 0`,
`CHANNELS_DONE_FLAG_NOT_SENT` (`2`) for a refused one.

The internal request builder (`src/viber_request_body.c`) targets `POST /pa/post` on `chatapi.viber.com` with
`Content-Type: application/json`, `to_blob = 0`, and an empty auth part. Its single extra header slot is named
`X-Viber-Auth-Token` with the value template `SECRET("VIBER_AUTH_TOKEN")`.
No credential byte ever enters an event, state, scratch buffer, or test expectation; the HTTPS driver fills the
template for the request host.

- `CHANNELS_OP_SEND` (`1`) with no media builds `{"from":"<member>","type":"text","text":"<escaped>"}`.
- `CHANNELS_OP_SEND` (`1`) with one JPEG media item builds `{"from":"<member>","type":"picture","text":"<caption>","media":"<url>"}`.
- A picture address must end in `.jpg` or `.jpeg` in any letter case before any query string; any other address
  is refused with `CONTENT_MISSING` (`2`) before any call (`VIBER_IMAGE_NOT_JPEG`). The rule is `shared/posting_picture_form`,
  and `approve` asks the same one.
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
| Picture address suffix | `.jpg` or `.jpeg` before `?` | same | `CONTENT_MISSING` (2) |
| Descriptor media formats | `JPEG` bit required | `JPEG` | `CONTENT_MISSING` (2) |

`viber_request_check_image` reports its own `viber_image_reason`: `MISSING`, `NOT_JPEG` and `FORMAT_NOT_ACCEPTED`
map to `CONTENT_MISSING` (`2`), while `COUNT_OVER_LIMIT` and `REFERENCE_OVER_LIMIT` map to `OVER_LIMIT` (`3`).
The handler emits the same `OUTCALL_OUTCOME_REFUSED`, `exchanged = 0`, `NOT_SENT` result before any call as the other
channel codecs, so the shared failure and alert path sees the refusal.

Viber accepts JPEG pictures only and caps an image file at 1 MB (`1048576` bytes).
The calendar image facts hold only `variant`, `order` and a public `https://` URL (up to 256 bytes), with no media type
and no image file byte size, so the codec can prove the type only from a `.jpg` or `.jpeg` address suffix and can check
only the byte length of the reference URL (2,000 bytes; the calendar cap is tighter at 256 bytes).
The image file byte size over the 1 MB limit cannot be checked here and is not checked; rejection of an oversized file
is left to the far side or to media ingestion, which this repository does not have.
`docs/posting/channels.md` sets text limit to `768` characters; without a descriptor, `7,000` applies.

## Answer parser

`viber_parse_body` (taking caller-supplied `viber_parse_scratch`) parses HTTP 200 JSON bodies with `lib/fmt/jpull` (`skip_overlong = true`, max depth 64).
`message_token` is validated as 1 to 19 ASCII decimal digits with no sign, decimal point, exponent, or leading zero, and kept verbatim as text.
It is never converted through a floating-point type or signed 64-bit integer.

| Input | Outcome | `exchanged` | `done_arg` |
|---|---|---:|---|
| HTTP 200, `status = 0`, `status_message = "ok"`, valid token | `OK` (`0`) | 1 | `EXCHANGED`, `remote_id = token` |
| HTTP 200, `status` in `{1, 3, 4, 5, 6, 7, 9, 10}` | `REFUSED` (`1`) | 1 | `EXCHANGED`, `error_code = status` |
| HTTP 200, `status` in `{2, 8}` | `UNAUTHORIZED` (`6`) | 1 | `EXCHANGED`, `error_code = status` |
| HTTP 200, `status = 12` | `LIMITED` (`7`) | 1 | `EXCHANGED`, `error_code = 12`, `retry_after_s = 360` |
| HTTP 200, `status` unknown (`11`, `>= 13`) | `BAD_ANSWER` (`4`) | 1 | `EXCHANGED`, `error_code = status` |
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

On `REFUSED`, `viber_on_answered` emits `channels.refusal_text` before `outcall.result`. The text is the sentence of the status
table below, not Viber's `status_message`, which is a code name such as `webhookNotSet`.

### Status numbers

| Status | Viber's name | What is known | What the person reads |
|---:|---|---|---|
| 0 | ok | published | nothing |
| 1 | invalidUrl | not published | an address is not valid; check that the picture address opens |
| 2 | invalidAuthToken | not published | channel stops: put the right key in place |
| 3 | badData | not published | could not read the post; make the text simpler, report a repeat |
| 4 | missingData | not published | data is missing; check text, picture and member id |
| 5 | receiverNotRegistered | not published | sender unknown; set a super admin's member id |
| 6 | receiverNotSubscribed | not published | sender does not follow; set a super admin's member id |
| 7 | publicAccountBlocked | not published | channel blocked; ask Viber support |
| 8 | publicAccountNotFound | not published | channel stops: put the channel's own key in place |
| 9 | publicAccountSuspended | not published | channel suspended; ask Viber support |
| 10 | webhookNotSet | not published | no webhook; register one with set_webhook |
| 12 | tooManyRequests | wait and repeat | nothing |
| other | general error | unclear, never sent again | the words of an unclear post |

The Channels Post API page documents 0 to 4, 7 to 10, 12 and "other"; 5 and 6 are taken from the bot API.
After a refused post: put the cause right, then withdraw, edit, approve and schedule it, as `show` says.

`viber_2_module` owns selector `"channels.viber_parse"` (last 4 Viber gos, cleared on `rt.started`) and ignores
`outcall.answered_headers` events whose `go_seq` is not in the table.
All rows of the answer table above apply to `outcall.answered_headers`.

## Address recording

Recorded Viber answers carry only `status`, `status_message` and `message_token`; no answer holds an address and
neither this README nor the posting notes states an address form. The parser emits no `channels.address`; a live Viber
post keeps an empty address.

## Webhook

Viber requires a webhook URL to be registered for the channel before it can post; Simple serves no webhook endpoint
and handles no Viber callbacks. The repository notes say nothing Simple needs arrives there, so the smallest way to
satisfy the requirement without serving anything in Simple is for the owner, once and by hand, to register any HTTPS
address outside Simple that the owner controls and that answers HTTP 200; no inbound route, tunnel or secret in Simple
is needed for posting. The repository notes do not say whether Viber checks the answer body or calls the address before
posting, and no live request was made, so that part is unverified.

## Assumed, to check against the live service

- `status = 0` always includes `"status_message":"ok"` and a positive 1 to 19 digit integer `message_token`.
- `status = 1..12` match the exact HTTP 200 JSON shape `{"status":N,"status_message":"..."}` and mean nothing was posted.
- `status = 10` means no webhook; it refuses the post and does not halt the channel.
- Picture posts accept an empty caption string `""`.
- Member ids are 1 to 64 printable ASCII bytes (`0x21..0x7E`).
- `HTTPS_TOO_LARGE` (`4`) is treated as `BAD_ANSWER` with `exchanged = 1` so an oversized reply after sending is never treated as a clean failure.
- No live requests or real tokens were used; all test fixtures are invented.

## Tests and fuzz target

- `viber_request_build_test`: exact text and picture bodies, header slot name and template, empty auth, empty caption,
  `call_arg.ref` fallback, unsupported ops, wrong service.
- `viber_request_limits_test`: literal limits, Cyrillic at and over 768, fallback 7,000, URL 2,000,
  bad URL/format/count, picture extension rule, JSON escaping, bad UTF-8.
- `viber_request_image_test`: non-JPEG and oversize references refused before any call, the 2,000-byte reference
  boundary, a second picture (the descriptor cannot raise the limit of 1), and a good JPEG still sent.
- `viber_request_secret_test`: header template names the secret, fills with a fake token, and no emitted event holds a credential byte.
- `viber_request_stored_test`: missing reads, mismatched draft, bad member id, extreme budget clamp, descriptor service mismatch.
- `viber_parse_answer_test`: status 0 with 19-digit token above `INT64_MAX`, statuses 1 to 10 and 12, the
  sentence of each refusal, sanitized `status_message`, unknown statuses, blob answer, all over `outcall.answered_headers`.
- `viber_parse_unknown_test`: HTTP 5xx, 429/401/403/unexpected statuses, driver failures including header and blob
  refusals, bad tokens, malformed/truncated JSON, missing blob/short tail.
- `viber_parse_refusal_test`: null scratch and body pointer, non-number status and non-string message, duplicate
  message/host keys, status digit length and overflow, nested container under a known key, root scalar, overlong
  status/token numbers, HTTP status above 599, refused status without message, null tail with body bytes.
- `viber_request_refusal_test`: non-single step, channel mismatch, oversize call reference fallback and the 31-byte
  limit, text escaping over the body cap, missing request scratch, count/escape failures, member/media/picture URL
  failures, missing image content and URL.
- `viber_parse_fuzz`: arbitrary bytes as answer body never crash and never yield `OK` without `status = 0`,
  `status_message = "ok"`, and a valid 1 to 19 digit token.
