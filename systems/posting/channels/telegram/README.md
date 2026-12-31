# Telegram Bot API channel codec

Request codec and answer parser for the Telegram Bot API channel in `systems/posting` subsystem `channels` (scope 2).
Implements the codec contract of `systems/posting/channels/catalog/README.md` with service `CHANNELS_SERVICE_BOT` (1)
and outcome class `record_only` (2, known only from Simple's record).

| Target | Content |
|---|---|
| `telegram_request` | Pure request builder: `outcall.go` and `posting_content_view` to `outcall.request` or `REFUSED` |
| `telegram_parse` | Pure answer parser: `outcall.answered` and JSON body to `outcall.result` and `channels_done_arg` |
| `telegram` | Combined `ev_module` (`telegram_module`) wrapping both handlers and the `channels.telegram_parse` go table |

Because `tools/evborders.sh` requires four-part package paths under `systems/posting/channels/` and one
`src/telegram_glue.c` per module package, both libraries and `telegram_module` live in one `BUCK` file here.

## Operations

All calls use `POST` to host `api.telegram.org`, content type `application/json`, `to_blob = 0`, empty authorization,
no capture rules, and path template `/bot` + `CRED_SECRET(key)` + `/<method>`. `key` is `TELEGRAM_BOT_TOKEN`, or
`TELEGRAM_BOT_TOKEN_TEST` when the view says that the channel posts with the test bot (`account` 1). It is one name for send, edit
and delete, never the other one instead: without that key nothing leaves. An unknown account is refused as a bad route.
The bot token is named only by secret reference and never appears in any event, state, or test expectation.

| Operation | `has_photo` | Method | JSON body |
|---|---:|---|---|
| `CHANNELS_OP_SEND` (1) | 0 | `/sendMessage` | `{"chat_id":"...","text":"..."}` |
| `CHANNELS_OP_SEND` (1) | 1 | `/sendPhoto` | `{"chat_id":"...","photo":"https://...","caption":"..."}` (caption omitted if empty) |
| `CHANNELS_OP_EDIT` (2) | 0 | `/editMessageText` | `{"chat_id":"...","message_id":N,"text":"..."}` |
| `CHANNELS_OP_EDIT` (2) | 1 | `/editMessageCaption` | `{"chat_id":"...","message_id":N,"caption":"..."}` |
| `CHANNELS_OP_DELETE` (3) | any | `/deleteMessage` | `{"chat_id":"...","message_id":N}` |
| `CHANNELS_OP_CHECK` (4) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`CHANNELS_REFUSE_UNSUPPORTED_OP`) |
| `CHANNELS_OP_TOKEN_REFRESH` (5) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`CHANNELS_REFUSE_UNSUPPORTED_OP`) |
| `CHANNELS_OP_PUBLISH_STEP` (6) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`CHANNELS_REFUSE_UNSUPPORTED_OP`) |

`has_photo` of a `SEND` is 1 when the post has a picture. Of an `EDIT` it is `posting_content_view.live_picture`: what the live message has,
whatever the newest draft names, because an edit changes the words alone.

Text and caption are sent as plain text with no `parse_mode`. Strings are JSON-encoded with `lib/fmt/jw`
(quotes, backslashes, control bytes as `\u00xx`, valid UTF-8 including Cyrillic passed through verbatim).

## Character counting and limits

- Text limit (`sendMessage`, `editMessageText`): 1 to 4,096 characters (empty text refused).
- Caption limit (`sendPhoto`, `editMessageCaption`): 0 to 1,024 characters.
- Text byte buffer limit: 8,192 bytes (holds 4,096 Cyrillic characters or 2,048 4-byte emoji).
- Escaped JSON body limit: 16,384 bytes (`CRED_BODY_MAX`).
- When `posting_content_view.has_desc != 0` and `desc.text_max_chars > 0` (or `desc.caption_max_chars > 0` for photos)
  is lower than 4,096 (or 1,024 for captions), the descriptor limit applies.
- `SEND` needs `posting_content_view.approved`, `EDIT` needs `approved_edit`. `DELETE` ignores approval state.
- One picture at most in a `SEND`. A post with more is refused as over the limit; it never goes out with the first one only.
- Characters are counted in UTF-16 code units using `lib/fmt/jutf8`: 1..3-byte UTF-8 sequences count as 1,
  4-byte sequences count as 2. Invalid UTF-8 is refused before any call.
- `chat_id` comes from `EDITORIAL_ROUTE_ID_CHAT` (1) and is validated as a signed decimal integer within
  `INT64_MIN..INT64_MAX` or `@` followed by 1..32 ASCII `[A-Za-z0-9_]` bytes.
- `photo_url` comes from `posting_content_view.images[0]` (when `image_count > 0`) and is validated with lowercase
  `https://` prefix and `http_url_split` from `lib/fmt/url` (max 512 bytes).
- `EDIT` and `DELETE` are refused when `posting_content_view.message_moved` is set: the message stands in another chat than the route names.
- `message_id` comes from `channels_call_arg.ref` (fallback `posting_content_view.remote_id`) and accepts
  `<message_id>` or `<chat_id>:<message_id>` (matching `chat_id`). A route `@name` and a stored `-100...` count as one chat, because
  `message_moved` has already ruled out a changed route; two different numbers or two different names never do.

## Picture formats

JPEG and PNG. The Bot API page (read 2026-12-23, version 10.5 of 2026-11-22, core.telegram.org/bots/api) names no format for `sendPhoto`: a
photo by address needs the correct MIME type, at most 5 MB, sides of at most 10,000 together and a ratio of at most 20. WebP is named
for stickers only, so it is not taken here. That JPEG and PNG are taken is assumed.
Another picture is named before the approval (`show`, `waiting`, `approve`), not by the service after it. `shared/posting_picture_form`
holds the same formats, compared at build time. An address changed by the channel's picture prefix (`image_form`) is not judged.

## Refusal reason codes

Pre-call build refusals emit `OUTCALL_OUTCOME_REFUSED` with `http_status = 0`, `exchanged = 0`,
`flags = CHANNELS_DONE_FLAG_NOT_SENT`, and `channels_done_arg.error_code` set to a shared `CHANNELS_REFUSE_*` value:

| Code | Name | Meaning |
|---:|---|---|
| 1 | `CHANNELS_REFUSE_UNSUPPORTED_OP` | `CHECK`, `TOKEN_REFRESH`, `PUBLISH_STEP`, `NONE`, unknown op, or non-single step |
| 2 | `CHANNELS_REFUSE_CONTENT_MISSING` | Missing or unapproved content, mismatch, empty text, bad UTF-8, or missing/invalid photo URL |
| 3 | `CHANNELS_REFUSE_OVER_LIMIT` | Text, caption, escaped JSON body, or scratch buffer exceeds limits |
| 4 | `CHANNELS_REFUSE_BAD_ROUTE` | Wrong service (direct builder only), missing/invalid `chat_id`, bad `message_id`, or a message in another chat |

In `telegram_on_go`, an `outcall.go` for another `service` is ignored silently so multiple codecs can share
one `outcall.queue`.

## Answer parsing

`telegram_parse_answer` parses JSON strictly with `lib/fmt/jpull` (`skip_overlong = true`, 512-byte scratch).
Every driver failure, `5xx`, garbled body, and ambiguous response reports `exchanged = 1` with
`CHANNELS_DONE_FLAG_EXCHANGED` (except pre-send `NOT_CONFIGURED`, `UNREACHABLE`, and `TIMEOUT` with `exchanged = 0`).

| Input | Outcome | `flags` | Notes |
|---|---|---|---|
| Driver `UNREACHABLE` / `TLS` | `UNREACHABLE` (2) | `NOT_SENT` if `exchanged == 0`, else `EXCHANGED` | Retry only when not sent |
| Driver `TIMEOUT` | `TIMEOUT` (3) | `NOT_SENT` if `exchanged == 0`, else `EXCHANGED` | Unknown after send |
| Driver `TOO_LARGE` / `NO_ROOM` | by the HTTP status, as for a body that is not JSON; 200: `BAD_ANSWER` (4) | `EXCHANGED` | The answer cannot be read, so the post may be online: never repeated, a person looks |
| Driver `BAD_ANSWER` | `BAD_ANSWER` (4) | `EXCHANGED` | Unknown (includes echo hit) |
| Driver `NO_SECRET` | `NOT_CONFIGURED` (8) | `NOT_SENT` | Halts channel |
| Driver `BUSY` | `LIMITED` (7) | `EXCHANGED` | Wait applied |
| Driver `AGAIN` or `> 9` | `UNKNOWN` (9) | `EXCHANGED` | Unknown, never repeated |
| HTTP 200, `ok:true`, `result.message_id > 0` | `OK` (0) | `EXCHANGED` | `SEND` / `EDIT`; `remote_id` is `<chat>:<msg>` or `<msg>` |
| HTTP 200, `ok:true`, the answer names another chat, or for `EDIT` another message | `BAD_ANSWER` (4) | `EXCHANGED` | Unclear: never repeated, a person is told, the stored number stays |
| HTTP 200, `ok:true`, `result:true` | `OK` (0) | `EXCHANGED` | `DELETE`; preserves `call_ref` |
| HTTP 400, `ok:false`, edit not modified | `OK` (0) | `EXCHANGED` | `EDIT` only; preserves `call_ref` |
| HTTP 400, `ok:false`, `DELETE`, `message to delete not found` | `OK` (0) | `EXCHANGED` | Already gone; preserves `call_ref` |
| HTTP 400, `ok:false`, `SEND`, no such chat or no right there | `UNAUTHORIZED` (6) | `EXCHANGED` | Stops the channel; the post waits |
| HTTP 400/406/415/422, `ok:false` | `REFUSED` (1) | `EXCHANGED` | First 128 B sanitized description in `telegram_parsed` |
| HTTP 413 | `TOO_LARGE` (5) | `EXCHANGED` | Content refused |
| HTTP 403, `EDIT` / `DELETE` | `REFUSED` (1) | `EXCHANGED` | Only this message is refused; the channel goes on |
| HTTP 401 / 403 / 404, all others | `UNAUTHORIZED` (6) | `EXCHANGED` | Credential or permission refused; 404: no such bot |
| HTTP 429 | `LIMITED` (7) | `EXCHANGED` | `retry_after` from body or header, clamped to 3,600 s |
| HTTP 500..599 | `UNKNOWN` (9) | `EXCHANGED` | Whatever `error_code` the body names; never repeated |
| Any other status or bad JSON shape | `BAD_ANSWER` (4) | `EXCHANGED` | Treated as unknown |

On `REFUSED` or `TOO_LARGE` with a non-empty far-side `description`, `telegram_on_answered` emits
`channels.refusal_text` (sanitized via `channels_sanitize_refusal`, up to 128 bytes) directly before `outcall.result`.
Echoed secrets are blocked by `lib/drv/https` before `outcall.answered` (`HTTPS_BAD_ANSWER` with empty body).

### Whose message is it?

`src/telegram_parse_place.c` compares the answer with what was asked. `SEND`: `result.chat` against the `chat_id` of the route, a number by
`chat.id`, a name by `chat.username` without regard to letter case. `EDIT`: also `message_id`, and the chat of `call_ref` when it names one.
What the answer leaves out (`chat.id`, `username`) cannot contradict and is accepted. When the route changed while the call was running, a `SEND`
is not compared: the answer then rightly names the old chat. An `EDIT` answered without a chat keeps the stored number.

## State and selectors

`telegram_state` holds only `telegram_go_table` (selector `"channels.telegram_parse"`, last 4 Telegram gos with
`pub_id`, `call`, `channel`, and `ref`, cleared on `rt.started`). Content is read from the shared selector
`"posting.content"` (read slot 0). An `outcall.answered` not in the table is ignored.

## Address recording

Recorded Bot API answers carry only `message_id` and optional `chat.id`; no answer holds an address and neither this
README nor the posting notes states an address form. The codec therefore emits no `channels.address`; a live Telegram
post keeps an empty address.

## Assumed, to check against the live service

- `chat_id` is encoded as a JSON string in all five methods (Bot API accepts integer or string).
- The bot token path segment uses raw `CRED_SECRET` without percent-encoding so `:` stays literal.
- Bot API counts text and caption limits in UTF-16 code units; Cyrillic BMP letters count as 1 each.
- `deleteMessage` returns `{"ok":true,"result":true}` with no `message_id`.
- `editMessageText` / `editMessageCaption` return HTTP 400 with `"message is not modified"` when unchanged.
- `parameters.retry_after` is a positive integer in seconds on HTTP 429.
- HTTP 200 carrying `{"ok":false,"error_code":N,...}` from a proxy is classified by `error_code`.
- `sendPhoto` accepts public `https://` URLs directly in the `photo` JSON field, and JPEG and PNG pictures.
- Error `description` matching for `"message is not modified"` is ASCII case-insensitive substring match; so is the one
  for a missing right: `chat not found`, `administrator rights`, `not enough rights`, `have no rights`,
  `chat_write_forbidden`. An unknown wording stays a refused post with the platform's own words.
- A token of the wrong form gets HTTP 404 `Not Found`, a well-formed unknown one 401. A missing message or chat is 400, so a
  404 on `DELETE` never counts as deleted.
- Duplicate JSON keys (`ok`, `result`, `message_id`, `chat`, `id`, `error_code`, `parameters`, `retry_after`) fail safe
  to `BAD_ANSWER`.

## Tests and fuzz target

- `telegram_request_build_test`: exact request path, method, body, headers, escaping, and combined ref.
- `telegram_request_limit_test`: literal text, caption, byte, URL, UTF-8, route, and body limits.
- `telegram_request_secret_test`: secret template and absence of token bytes in emitted events.
- `telegram_request_refusal_test`: builder refusals for null arguments, content mismatch, bad media fields,
  descriptor limits, tail capacity, and validation helper boundaries.
- `telegram_parse_answer_test`: success shapes, not-modified edit, remote id formatting and fallback.
- `telegram_parse_place_test`: answers that name another chat or message, two names of one chat, and answers without a chat.
- `telegram_parse_error_test`: HTTP and driver failure classifications, clamp, descriptions, and malformed shapes.
- `telegram_parse_refusal_test`: refusal audit for null arguments, driver failures, HTTP statuses, fallback, duplicates,
  and current handling of duplicate `chat.id` or `retry_after` after an invalid first value.
- `telegram_module_test`: module requests, answers, refusals, go table, and missing body paths.
- `telegram_parse_fuzz`: arbitrary answer bytes never crash or yield `OK` without valid result fields.
