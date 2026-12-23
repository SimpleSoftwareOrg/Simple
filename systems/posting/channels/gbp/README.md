# Google Business Profile channel (`systems/posting/channels/gbp`)

Pure request codec (`gbp_request`), pure answer parser (`gbp_parse`), shared helpers (`gbp_common`),
and event module glue (`gbp`) for Google Business Profile local event posts (`service` 3, slot 3).
Targets live in one depth-4 package because `tools/evborders.py` requires `systems/<system>/<subsystem>/<module>/`.

## Module contract (`gbp_module`)

| Part | Content |
|---|---|
| module | `channels.gbp`; descriptor `gbp_module` |
| reads | slot 0 `posting.content` (`posting_content_state`); slot 1 `channels.gbp_calls` (`gbp_parse_state`) |
| selector | `channels.gbp_calls` (`gbp_parse_state`, 160 bytes: last 4 `outcall.go` calls of service 3) |
| folds | `outcall.go`, `outcall.result`, `outcall.done`, `rt.started` |
| handles | `outcall.go` -> `outcall.request` or `outcall.result`; `outcall.answered` -> `channels.refusal_text` + `outcall.result` |
| scratch | `GBP_REQUEST_SCRATCH_BYTES` (34,816 bytes) |

No allocation, no writable static data, no I/O, no recursion, and no secrets stored in any event or state.
Events for services other than 3 are ignored silently.

## Requests (`gbp_request`)

| Operation | Code | Request | Auth |
|---|---:|---|---|
| `SEND` | 1 | `POST mybusiness.googleapis.com/v4/accounts/<account>/locations/<location>/localPosts` | `Bearer <TAKEN access_token>` |
| `EDIT` | 2 | `PATCH mybusiness.googleapis.com/v4/<name>?updateMask=summary,event.title,event.schedule[,callToAction]` | `Bearer <TAKEN access_token>` |
| `DELETE` | 3 | `DELETE mybusiness.googleapis.com/v4/<name>` | `Bearer <TAKEN access_token>` |
| `CHECK` | 4 | `GET mybusiness.googleapis.com/v4/accounts/<account>/locations/<location>/localPosts?pageSize=20` | `Bearer <TAKEN access_token>` |
| `TOKEN_REFRESH` | 5 | `POST oauth2.googleapis.com/token` (`application/x-www-form-urlencoded`) | none (secrets in body) |
| `PUBLISH_STEP` | 6 | unsupported; refused before any call | - |

`gbp_module` reads `EDITORIAL_ROUTE_ID_ACCOUNT` and `EDITORIAL_ROUTE_ID_LOCATION` from `posting.content` when present
and falls back to `CRED_IDENTITY("GBP_ACCOUNT_ID")` and `CRED_IDENTITY("GBP_LOCATION_ID")` otherwise.
`TOKEN_REFRESH` encodes `grant_type=refresh_token`, `client_id` (`PERCENT(SECRET GBP_CLIENT_ID)`),
`client_secret` (`PERCENT(SECRET GBP_CLIENT_SECRET)`), and `refresh_token` (`PERCENT(SECRET GBP_REFRESH_TOKEN)`).
Capture rules: `TAKEN access_token` and `PLAIN_NUMBER expires_in` (max 86,400, plain index 0).

## Limits and refusals

- `summary`: at most 1,500 Unicode code points (strict UTF-8), sourced from approved `posting.content` text.
  An empty text sends no `summary` key, in `SEND` and `EDIT`. `EDIT` keeps `summary` in the mask, so the old text goes.
- `event.title`: 1..58 Unicode code points (strict UTF-8), sourced from `posting.content` event title.
- `media`: at most 1 picture, `https://` URL; omitted when the post has none. A second picture is refused as over the limit, a
  picture without a usable address as missing content. `EDIT` never sends or checks a picture; the mask has no `media`.
- `callToAction`: `LEARN_MORE` to the address `posting_content_button_of` gives from the route id of kind 8 (`other`)
  and the event's slug. No kind 8 id: no button. An id with no slug, a bad slug or a bad address: `CONTENT_MISSING`.
  `EDIT` names `callToAction` in the mask only when a button is sent.
- `SEND` and `EDIT` of an event whose end is not after the step's time: `CONTENT_MISSING`.
- The approval covers the button's address: after a change of the kind 8 id or the slug the post needs a new approval.
- `SEND` needs `posting_content_view.approved`, `EDIT` needs `approved_edit`.
- Schedule: requires `has_event_time != 0` and `has_offsets != 0`, `0 < utc < 7258032000`, offset `-43200..50400`, `end_utc > start_utc`.
- `EDIT` and `DELETE` read `arg.ref` first and fall back to `posting.content.remote_id`.
- Pre-call refusals emit `OUTCALL_OUTCOME_REFUSED`, `exchanged = 0`, `http_status = 0`, `CHANNELS_DONE_FLAG_NOT_SENT`, and a
  shared `CHANNELS_REFUSE_*` code: `UNSUPPORTED_OP` (1), `CONTENT_MISSING` (2), `OVER_LIMIT` (3), or `BAD_ROUTE` (4).

## Answers (`gbp_parse`)

| Condition | `outcome` | `exchanged` / flags | Detail in `gbp_parsed` |
|---|---|---|---|
| `SEND`/`EDIT` 200/201, `LIVE` | `OK` (0) | `1` / `EXCHANGED` | full `name`, `searchUrl`, `GBP_POST_LIVE` |
| `SEND`/`EDIT` 200/201, `PROCESSING` | `OK` (0) | `1` / `EXCHANGED` | `check_later = 1`, `GBP_POST_PROCESSING` |
| `SEND`/`EDIT` 200/201, `REJECTED` | `REFUSED` (1) | `1` / `EXCHANGED` | `remote_id` kept, `GBP_POST_REJECTED` |
| `DELETE` 200, `{}` | `OK` (0) | `1` / `EXCHANGED` | empty object only |
| `CHECK` 200, matched | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = PRESENT` (1) |
| `CHECK` 200, clean no match | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = ABSENT` (2) |
| `CHECK` 200, ambiguous / no `expect` | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = UNSURE` (3) |
| `TOKEN_REFRESH` 200, captured | `OK` (0) | `1` / `EXCHANGED | CAPTURED` | `expires_in_s` 1..86,400 |
| 400 `INVALID_ARGUMENT`/`FAILED_PRECONDITION` | `REFUSED` (1) | `1` / `EXCHANGED` | first bytes of `error.message` |
| 401 `UNAUTHENTICATED` | `UNAUTHORIZED` (6) | `1` / `EXCHANGED | REFRESH` | `refresh_then_retry = 1`; `done_arg.flags` carries `CHANNELS_DONE_FLAG_REFRESH` |
| 403 `PERMISSION_DENIED` | `UNAUTHORIZED` (6) | `1` / `EXCHANGED` | `GBP_ERR_PERMISSION_DENIED` |
| 404 on `EDIT`/`DELETE` | `REFUSED` (1) | `1` / `EXCHANGED` | `gone_absent = 1`, `check_verdict = ABSENT` |
| 429 `RESOURCE_EXHAUSTED` | `LIMITED` (7) | `1` / `EXCHANGED` | `retry_after_s` capped to 3,600 |
| 5xx (500..599) | `UNKNOWN` (9) | `1` / `EXCHANGED` | post may exist |
| Pre-send unreachable/TLS/timeout | `UNREACHABLE`/`TIMEOUT` | `0` / `NOT_SENT` | retryable |
| Post-send cut/timeout/unreachable | `TIMEOUT`/`UNKNOWN` | `1` / `EXCHANGED` | post may exist |
| `NO_SECRET` / `BUSY` | `NOT_CONFIGURED` / `LIMITED` | `0` / `NOT_SENT` | nothing sent |
| Malformed body / wrong shape / echo hit | `BAD_ANSWER` (4) | `exchanged` | never yields `OK` |

Duplicate read keys in one object (`name`, `state`, `searchUrl`, `createTime`, `event`, `title`, `error`, `code`,
`status`, `message`, `localPosts`) are a bad answer: `BAD_ANSWER` (4) with `exchanged = 1`. Unread keys may repeat.
An over-long `error.message` keeps its first bytes up to 128, cut on a UTF-8 boundary.

On `REFUSED` with non-empty `error.message`, `gbp_module` emits sanitized `channels.refusal_text` (control bytes replaced with spaces,
at most 128 bytes) directly before `outcall.result`.
On `CHECK` answers, `gbp_on_outcall_answered` fills `expect.title` from approved `"posting.content"` `event_title` and
`expect.call_start_utc` from `gbp_parse_book.call_start_utc`, returning `CHECK_PRESENT` only on match, `CHECK_ABSENT` on
mismatch, and `CHECK_UNSURE` when approved content or title is missing.

`channels_done_arg.remote_id` holds 36 bytes while a GBP `name` holds up to 128 bytes. If `name` fits in 36 bytes it is
copied whole; otherwise the `<post-id>` after `/localPosts/` is copied if it fits. If neither fits, `SEND`/`EDIT`
emit `BAD_ANSWER` instead of `OK` with a truncated id.

## Address recording

On a successful `SEND`, `EDIT` or `CHECK` answer whose `searchUrl` passes `channels_address_valid`, `gbp_module` emits
`channels.address` (24 B fixed plus the URL tail) directly before `outcall.result`. A missing, non-`https://`,
credential-bearing, token-query or over-512-byte `searchUrl` is dropped and no address event is emitted; the answer
still classifies normally, so the post can be live with an empty address.

## Compared with Google's pages (December 2026)

Host, path, verb, content type and form fields of `TOKEN_REFRESH`, the four `localPosts` calls and the field names of the body
stand in Google's pages as built here. Different or open:

- Google recommends a `DPoP` header on the token call. It is optional and not sent.
- `state` may also be `SCHEDULED` or `RECURRING`. The parser refuses both, so one such post in the list makes a `CHECK` a bad
  answer. Nothing is sent twice; a person is asked.
- Google's pages do not name the HTTP status of `invalid_grant` and `invalid_client`; 400 and 401 are assumed.

## Assumed, to check against the live service

- `mediaFormat` is `"PHOTO"` and `callToAction.actionType` is `"LEARN_MORE"`.
- `SEND` accepts HTTP 200 or 201; `EDIT`, `DELETE`, `CHECK`, and `TOKEN_REFRESH` accept HTTP 200.
- Only HTTP 401 (or `UNAUTHENTICATED`) sets `CHANNELS_DONE_FLAG_REFRESH` in `done_arg.flags`; 403 permission
  refusal leaves it clear so `chan_sync` halts without a refresh. Refresh answers never carry the refresh flag.
- `TOKEN_REFRESH` answers use the driver-filled `captured`, `plain_count`, `plain_state`, and `plain_number`
  fields; a 200 without a captured `expires_in` in 1..86,400 is a bad answer.
- `DELETE` returns `{}` (optional JSON whitespace).
- `CHECK` matches decoded `event.title` exactly and requires `createTime >= call_start_utc`.
- `oauth2.googleapis.com/token` accepts RFC 3986 percent-encoding (`%20` rather than `+`).
- When route ids are absent, `GBP_ACCOUNT_ID` and `GBP_LOCATION_ID` are supplied via `CRED_IDENTITY` by the host driver.
- `channels_done_arg` lacks fields for `searchUrl`, `PROCESSING`, full 128-byte `name`, 401-vs-403 distinction,
  and edit/delete 404 absence; those live in `gbp_parsed`.

## Tests and fuzz target

- `gbp_common_test`: pinned limits, civil time and offset conversion, RFC 3339 parsing, UTF-8 count, post names and URLs.
- `gbp_common_refusal_test`: null arguments, boundary values, unsafe characters and overlong names and URLs refused.
- `gbp_request_build_test`: request wire shapes for send, edit, delete, check and token refresh.
- `gbp_request_button_test`: the event button, the empty text, the edit mask, refused addresses and ended events.
- `gbp_request_limit_test`: summary, title, media, schedule, language, service and operation refusals.
- `gbp_request_secret_test`: no credential in any built request and refresh capture extraction.
- `gbp_request_module_test`: module request emission and pre-call refusals.
- `gbp_request_refusal_test`: null arguments and bad inputs for checks and builders, refusal code mapping, module refusals.
- `gbp_parse_post_test`: post answer shapes, states, remote id packing and delete answers.
- `gbp_parse_check_test`: check list matching, absent, unsure and malformed list answers.
- `gbp_parse_error_test`: error statuses, messages, retry clamp and driver outcomes.
- `gbp_parse_module_test`: module answer folds, check verdicts, refusal text and address recording.
- `gbp_parse_refusal_test`: parser refusals, malformed shapes, duplicate event key, overlong message prefix, driver
  outcomes, module body limits and long fields.
- `gbp_parse_duplicate_test`: one duplicate test per read key in success objects, `event`, error objects and listing
  rows; unread keys may repeat; UTF-8 boundary cuts and overlong refusal text.
- `gbp_parse_fuzz`: arbitrary answer bytes never crash and never yield `OK` with an invalid id or post state.
