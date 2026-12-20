# Telegram Bot API channel codec

Request codec and answer parser for the Telegram Bot API channel in `systems/posting` subsystem `channels` (scope 2).
Implements the codec contract of `systems/posting/channels/catalog/README.md` with service `CHANNELS_SERVICE_BOT` (1)
and outcome class `record_only` (2, known only from Simple's record).

| Target | Content |
|---|---|
| `telegram_request` | Pure request builder: `outcall.go` and `telegram_content` to `outcall.request` or `REFUSED` |
| `telegram_parse` | Pure answer parser: `outcall.answered` and JSON body to `outcall.result` and `channels_done_arg` |
| `telegram` | Combined `ev_module` (`telegram_module`) wrapping both handlers and the `channels.telegram_parse` go table |

Because `tools/evborders.py` requires four-part package paths under `systems/posting/channels/` and one
`src/telegram_glue.c` per module package, both libraries and `telegram_module` live in one `BUCK` file here.

## Operations

All calls use `POST` to host `api.telegram.org`, content type `application/json`, `to_blob = 0`, empty authorization,
no capture rules, and path template `/bot` + `CRED_SECRET("TELEGRAM_BOT_TOKEN")` + `/<method>`.
The bot token is named only by secret reference and never appears in any event, state, or test expectation.

| Operation | `has_photo` | Method | JSON body |
|---|---:|---|---|
| `CHANNELS_OP_SEND` (1) | 0 | `/sendMessage` | `{"chat_id":"...","text":"..."}` |
| `CHANNELS_OP_SEND` (1) | 1 | `/sendPhoto` | `{"chat_id":"...","photo":"https://...","caption":"..."}` (caption omitted if empty) |
| `CHANNELS_OP_EDIT` (2) | 0 | `/editMessageText` | `{"chat_id":"...","message_id":N,"text":"..."}` |
| `CHANNELS_OP_EDIT` (2) | 1 | `/editMessageCaption` | `{"chat_id":"...","message_id":N,"caption":"..."}` |
| `CHANNELS_OP_DELETE` (3) | any | `/deleteMessage` | `{"chat_id":"...","message_id":N}` |
| `CHANNELS_OP_CHECK` (4) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`NOT_SUPPORTED`) |
| `CHANNELS_OP_TOKEN_REFRESH` (5) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`NOT_SUPPORTED`) |
| `CHANNELS_OP_PUBLISH_STEP` (6) | any | refused | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `error_code = 1` (`NOT_SUPPORTED`) |

Text and caption are sent as plain text with no `parse_mode`. Strings are JSON-encoded with `lib/fmt/jw`
(quotes, backslashes, control bytes as `\u00xx`, valid UTF-8 including Cyrillic passed through verbatim).

## Character counting and limits

- Text limit (`sendMessage`, `editMessageText`): 1 to 4,096 characters (empty text refused).
- Caption limit (`sendPhoto`, `editMessageCaption`): 0 to 1,024 characters.
- Text byte buffer (`telegram_content.text`): 8,192 bytes (holds 4,096 Cyrillic characters or 2,048 4-byte emoji).
- Escaped JSON body limit: 16,384 bytes (`CRED_BODY_MAX`).
- Characters are counted in UTF-16 code units using `lib/fmt/jutf8`: 1..3-byte UTF-8 sequences count as 1,
  4-byte sequences count as 2. Invalid UTF-8 is refused before any call.
- `chat_id` is validated as a signed decimal integer or `@` followed by 1..32 ASCII `[A-Za-z0-9_]` bytes.
- `photo_url` is validated with lowercase `https://` prefix and `http_url_split` from `lib/fmt/url` (max 512 bytes).
- `message_id` in `channels_call_arg.ref` accepts `<message_id>` or `<chat_id>:<message_id>` (matching `chat_id`).

## Refusal reason codes

`channels_catalog.h` does not define a contract-wide `NOT_SUPPORTED` code, so local build refusals emit
`OUTCALL_OUTCOME_REFUSED` with `http_status = 0`, `exchanged = 0`, `flags = CHANNELS_DONE_FLAG_NOT_SENT`, and
`channels_done_arg.error_code` set to:

| Code | Name | Meaning |
|---:|---|---|
| 1 | `TELEGRAM_REFUSE_NOT_SUPPORTED` | `CHECK`, `TOKEN_REFRESH`, `PUBLISH_STEP`, `NONE`, or unknown op |
| 2 | `TELEGRAM_REFUSE_BAD_SERVICE` | `service != CHANNELS_SERVICE_BOT` |
| 3 | `TELEGRAM_REFUSE_NO_CONTENT` | Missing `channels.telegram_content` read |
| 4 | `TELEGRAM_REFUSE_BAD_CHAT_ID` | Invalid or empty `chat_id` |
| 5 | `TELEGRAM_REFUSE_BAD_MESSAGE_ID` | Missing, mismatched, or non-positive `message_id` |
| 6 | `TELEGRAM_REFUSE_TEXT_EMPTY` | Empty text on `sendMessage` or `editMessageText` |
| 7 | `TELEGRAM_REFUSE_TEXT_TOO_LONG` | Text exceeds 4,096 UTF-16 units |
| 8 | `TELEGRAM_REFUSE_CAPTION_TOO_LONG` | Caption exceeds 1,024 UTF-16 units |
| 9 | `TELEGRAM_REFUSE_BAD_PHOTO_URL` | Missing or invalid `https://` photo URL |
| 10 | `TELEGRAM_REFUSE_BAD_UTF8` | Invalid UTF-8 in text or caption |
| 11 | `TELEGRAM_REFUSE_BODY_TOO_LONG` | Escaped JSON body exceeds 16,384 bytes |
| 12 | `TELEGRAM_REFUSE_NO_SCRATCH` | Missing or undersized scratch buffer |
| 13 | `TELEGRAM_REFUSE_CONTENT_MISMATCH` | `pub_id`, `revision`, or `channel` mismatch |
| 14 | `TELEGRAM_REFUSE_BAD_STEP` | `step != CHANNELS_STEP_SINGLE` |

## Answer parsing

`telegram_parse_answer` parses JSON strictly with `lib/fmt/jpull` (`skip_overlong = true`, 512-byte scratch).
Every driver failure, `5xx`, garbled body, and ambiguous response reports `exchanged = 1` with
`CHANNELS_DONE_FLAG_EXCHANGED` (except pre-send `NOT_CONFIGURED`, `UNREACHABLE`, and `TIMEOUT` with `exchanged = 0`).

| Input | Outcome | `flags` | Notes |
|---|---|---|---|
| Driver `UNREACHABLE` / `TLS` | `UNREACHABLE` (2) | `NOT_SENT` if `exchanged == 0`, else `EXCHANGED` | Retry only when not sent |
| Driver `TIMEOUT` | `TIMEOUT` (3) | `NOT_SENT` if `exchanged == 0`, else `EXCHANGED` | Unknown after send |
| Driver `TOO_LARGE` / `NO_ROOM` | `TOO_LARGE` (5) | `EXCHANGED` | Never repeated |
| Driver `BAD_ANSWER` | `BAD_ANSWER` (4) | `EXCHANGED` | Unknown (includes echo hit) |
| Driver `NO_SECRET` | `NOT_CONFIGURED` (8) | `NOT_SENT` | Halts channel |
| Driver `BUSY` | `LIMITED` (7) | `EXCHANGED` | Wait applied |
| Driver `AGAIN` or `> 9` | `UNKNOWN` (9) | `EXCHANGED` | Unknown, never repeated |
| HTTP 200, `ok:true`, `result.message_id > 0` | `OK` (0) | `EXCHANGED` | `SEND` / `EDIT`; `remote_id` is `<chat>:<msg>` or `<msg>` |
| HTTP 200, `ok:true`, `result:true` | `OK` (0) | `EXCHANGED` | `DELETE`; preserves `call_ref` |
| HTTP 400, `ok:false`, edit not modified | `OK` (0) | `EXCHANGED` | `EDIT` only; preserves `call_ref` |
| HTTP 400/404/406/415/422, `ok:false` | `REFUSED` (1) | `EXCHANGED` | First 128 B sanitized description in `telegram_parsed` |
| HTTP 413 | `TOO_LARGE` (5) | `EXCHANGED` | Content refused |
| HTTP 401 / 403 | `UNAUTHORIZED` (6) | `EXCHANGED` | Credential or permission refused |
| HTTP 429 | `LIMITED` (7) | `EXCHANGED` | `retry_after` from body or header, clamped to 3,600 s |
| HTTP 500..599 | `UNKNOWN` (9) | `EXCHANGED` | Treated as unknown, never repeated |
| Any other status or bad JSON shape | `BAD_ANSWER` (4) | `EXCHANGED` | Treated as unknown |

`channels_done_arg` has no description text field, so `telegram_parsed.description` holds up to 128 sanitized bytes
for a person (control bytes replaced with space, truncated at a UTF-8 boundary).

## State and selectors

`telegram_state` holds `telegram_content` (read-only selector `"channels.telegram_content"`, no folds; supplied by tests or a
future composition root because `editorial.route_set` carries no `chat_id` yet) and `telegram_go_table` (selector
`"channels.telegram_parse"`, last 4 Telegram gos, cleared on `rt.started`). An `outcall.answered` not in the table is ignored.

## Assumed, to check against the live service

- `chat_id` is encoded as a JSON string in all five methods (Bot API accepts integer or string).
- The bot token path segment uses raw `CRED_SECRET` without percent-encoding so `:` stays literal.
- Bot API counts text and caption limits in UTF-16 code units; Cyrillic BMP letters count as 1 each.
- `deleteMessage` returns `{"ok":true,"result":true}` with no `message_id`.
- `editMessageText` / `editMessageCaption` return HTTP 400 with `"message is not modified"` when unchanged.
- `parameters.retry_after` is a positive integer in seconds on HTTP 429.
- HTTP 200 carrying `{"ok":false,"error_code":N,...}` from a proxy is classified by `error_code`.
- `sendPhoto` accepts public `https://` URLs directly in the `photo` JSON field.
- Error `description` matching for `"message is not modified"` is ASCII case-insensitive substring match.
- Duplicate JSON keys (`ok`, `result`, `message_id`, `chat`, `id`, `error_code`, `parameters`, `retry_after`) fail safe
  to `BAD_ANSWER`.
