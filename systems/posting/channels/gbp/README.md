# Google Business Profile channel (`systems/posting/channels/gbp`)

Pure request codec (`gbp_request`), pure answer parser (`gbp_parse`), shared helpers (`../gbp_common`),
and event module glue (`gbp`) for Google Business Profile local event posts (`service` 3, slot 3).
Targets live in one depth-4 package because `tools/evborders.py` requires `systems/<system>/<subsystem>/<module>/`.

## Module contract (`gbp_module`)

| Part | Content |
|---|---|
| module | `channels.gbp`; descriptor `gbp_module` |
| reads | slot 0 `posting.content` (`posting_content_state`); slot 1 `channels.gbp_calls` (`gbp_parse_state`); slot 2 `channels.sends` (`chan_sends_state`) |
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
| `CHECK`, no `arg.ref` | 4 | `GET mybusiness.googleapis.com/v4/accounts/<account>/locations/<location>/localPosts?pageSize=100` | `Bearer <TAKEN access_token>` |
| `CHECK`, with `arg.ref` | 4 | `GET mybusiness.googleapis.com/v4/<name>` | `Bearer <TAKEN access_token>` |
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
- A written post (`posting_content_view.is_written`: a person composed it, it has no calendar event) goes out as `topicType`
  `STANDARD` with `summary` and `media` only: no `event`, no `callToAction`; `EDIT` then has the mask `summary`. Every other
  post is an `EVENT`. The kind follows the post's id, which never changes, so a correction keeps the kind that was sent. A
  look after a lost answer of such a post names no match (it has no title or start to compare), so a person settles it.
  Google archives a `STANDARD` post after six months (support.google.com/business/answer/7342169, read 2026-12-23); the watch
  of a post ends after 90 days at the latest, so this never counts as gone.
- `event.title`: 1..58 Unicode code points (strict UTF-8), sourced from `posting.content` event title.
- `media`: at most 1 picture, `https://` URL; omitted when the post has none. A second picture is refused as over the limit, a
  picture without a usable address as missing content. `EDIT` never sends or checks a picture; the mask has no `media`.
- `callToAction`: `LEARN_MORE` to the address `posting_content_button_of` gives from the route id of kind 8 (`other`)
  and the event's slug. No kind 8 id: no button. An id with no slug, a bad slug or a bad address: `CONTENT_MISSING`.
  `EDIT` names `callToAction` in the mask only when a button is sent.
- `SEND` and `EDIT` of an event whose end is not after the step's time: `CONTENT_MISSING`.
- The approval covers the button's address: after a change of the kind 8 id or the slug the post needs a new approval.
- `SEND` needs `posting_content_view.approved`, `EDIT` needs `approved_edit`.
- `EDIT` and `DELETE` are refused with `BAD_ROUTE` when `posting_content_view.message_moved` is set: the message stands at another place
  than the route names. The same holds for a stored full name of another location.
- The account and the location of the route may hold only letters, digits, `-` and `_`; any other value is refused with `BAD_ROUTE` for every
  call. It is never replaced by the default account.
- Schedule: requires `has_event_time != 0` and `has_offsets != 0`, `0 < utc < 7258032000`, offset `-43200..50400`, `end_utc > start_utc`.
- `EDIT` and `DELETE` read `arg.ref` first and fall back to `posting.content.remote_id`. `arg.ref` holds 31 bytes; when it is
  the cut beginning of the stored id, the whole stored id is used. `CHECK` by name does the same.
- Pre-call refusals emit `OUTCALL_OUTCOME_REFUSED`, `exchanged = 0`, `http_status = 0`, `CHANNELS_DONE_FLAG_NOT_SENT`, and a
  shared `CHANNELS_REFUSE_*` code: `UNSUPPORTED_OP` (1), `CONTENT_MISSING` (2), `OVER_LIMIT` (3), or `BAD_ROUTE` (4).

## Picture formats

JPEG and PNG, 10 KB to 5 MB, at least 250 x 250 (support.google.com/business/answer/6103862, read 2026-12-23, no date on the page). The
API's own page for posts names no format.
Another picture is named before the approval (`show`, `waiting`, `approve`), not by the service after it. `shared/posting_picture_form`
holds the same formats, compared at build time. An address changed by the channel's picture prefix (`image_form`) is not judged.

## Answers (`gbp_parse`)

| Condition | `outcome` | `exchanged` / flags | Detail in `gbp_parsed` |
|---|---|---|---|
| `SEND`/`EDIT` 200/201, `LIVE` or `RECURRING` | `OK` (0) | `1` / `EXCHANGED` | full `name`, `searchUrl`, `GBP_POST_LIVE` |
| `SEND`/`EDIT` 200/201, `PROCESSING` or `SCHEDULED` | `OK` (0) | `1` / `EXCHANGED` | `check_later = 1`, `GBP_POST_PROCESSING` |
| `SEND`/`EDIT` 200/201, `REJECTED` | `REFUSED` (1) | `1` / `EXCHANGED` | `remote_id` kept, `GBP_POST_REJECTED` |
| `DELETE` 200, `{}` | `OK` (0) | `1` / `EXCHANGED` | empty object only |
| `CHECK` by name 200, a post with a name and a state | `OK` (0) | `1` / `EXCHANGED` | the verdict of its state, see below |
| `CHECK` by name 404 | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = ABSENT` (2) |
| `CHECK` 200, matched | `OK` (0) | `1` / `EXCHANGED` | the verdict of its state, see below |
| `CHECK` 200, clean no match | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = ABSENT` (2) |
| `CHECK` 200, more pages, a row that cannot be judged, or no `expect` | `OK` (0) | `1` / `EXCHANGED` | `check_verdict = UNSURE` (3) |
| `TOKEN_REFRESH` 200, captured | `OK` (0) | `1` / `EXCHANGED | CAPTURED` | `expires_in_s` 1..86,400 |
| 400 `INVALID_ARGUMENT`/`FAILED_PRECONDITION` | `REFUSED` (1) | `1` / `EXCHANGED` | first bytes of `error.message` |
| 401 `UNAUTHENTICATED` | `UNAUTHORIZED` (6) | `1` / `EXCHANGED | REFRESH` | `refresh_then_retry = 1`; `done_arg.flags` carries `CHANNELS_DONE_FLAG_REFRESH` |
| 403 on `EDIT`/`DELETE` | `REFUSED` (1) | `1` / `EXCHANGED` | only this post is refused; the channel goes on |
| 403 `PERMISSION_DENIED`, all others | `UNAUTHORIZED` (6) | `1` / `EXCHANGED` | `GBP_ERR_PERMISSION_DENIED` |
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

## An answer about something else

`src/gbp_parse_place.c` compares each answer with what was asked. The location decides, not the account, because one location can be
reached through several accounts. A route without a location is not compared.

| Answer | Outcome |
|---|---|
| `SEND` or `EDIT` names a post of another location | `BAD_ANSWER`, no number is taken |
| `EDIT` names another post than the stored number | `BAD_ANSWER`, the old number stays |
| `CHECK` finds or names another location or another post | `UNSURE` |
| any `CHECK` while the route has another destination than at the send | `UNSURE`: the new place says nothing about a post at the old one |

## The look after a lost answer

`localPosts.create` takes no key of the caller, so a post without an answer must be found in the list. A row is ours when all
of this holds:

- its name is not stored for another publication;
- `createTime` is not before the start of the send less 300 s (`channels.sends`);
- the title is the event's, and the start date and time are those the post was sent with, also when the event has moved since. Google leaves out a zero, so a missing
  hour or minute counts as 0.

`expect` is filled from `"posting.content"` (a post that was approved) and `channels.sends`. When the title, the time of the event or the start of
the send is not known, the verdict is `UNSURE`. It is also `UNSURE` when the list has a `nextPageToken` and ours was not found.

A list asked for a publication whose id is known (the second look after a 404 by name) is judged by the id alone: a row
with that id is `PRESENT`, or `REJECTED_AFTER` when its state says rejected; a whole list without it is `ABSENT`; a list
with a `nextPageToken` without it is `UNSURE`.
The state of our post decides the verdict:

| State | After a lost send | Post that is live for Simple |
|---|---|---|
| `LIVE`, `RECURRING` | `PRESENT` | `PRESENT` |
| `PROCESSING`, `SCHEDULED` | `PRESENT`: Google has the post, its name is known | `UNSURE`: not online yet |
| `REJECTED` | `REJECTED_AFTER`, with "Google has rejected this post" | `REJECTED_AFTER` |
| any other | `UNSURE` | `UNSURE` |

A row of ours without a name or a state gives `UNSURE`. Rows of other posts are read with patience: any state, a missing field or a wrong type in one of them never hides ours. When ours
is not there and a row cannot be read, the whole answer is `BAD_ANSWER`, not `ABSENT`.

When the approval no longer fits, because the event has another time or title than at the send, the verdict is never `ABSENT`:
`UNSURE` when no row or more than one row fits. A changed title is therefore `UNSURE`; the title that was sent is not kept.

`ABSENT` does not say that the post was not made: Google's pages do not say how soon a new post is listed. `chan_sync` looks again
and then asks a person; it never sends a second time.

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
- `state` may also be `SCHEDULED` or `RECURRING`: they are read as `PROCESSING` and `LIVE`. The answer to a `SEND` or `EDIT`
  with an unknown state is a bad answer, so the look follows.
- `localPosts.create` has no request id. How soon a new post is listed and in which order the list comes is not said.
- Google's pages do not name the HTTP status of `invalid_grant` and `invalid_client`; 400 and 401 are assumed.

## Assumed, to check against the live service

- `mediaFormat` is `"PHOTO"` and `callToAction.actionType` is `"LEARN_MORE"`.
- `SEND` accepts HTTP 200 or 201; `EDIT`, `DELETE`, `CHECK`, and `TOKEN_REFRESH` accept HTTP 200.
- Only HTTP 401 (or `UNAUTHENTICATED`) sets `CHANNELS_DONE_FLAG_REFRESH` in `done_arg.flags`; 403 permission
  refusal leaves it clear so `chan_sync` halts without a refresh. Refresh answers never carry the refresh flag.
- `TOKEN_REFRESH` answers use the driver-filled `captured`, `plain_count`, `plain_state`, and `plain_number`
  fields; a 200 without a captured `expires_in` in 1..86,400 is a bad answer.
- `DELETE` returns `{}` (optional JSON whitespace).
- `CHECK` by name answers 404 for a post that was deleted.
- Google's clock is at most 300 s behind ours; a new post is listed within 30 minutes. If not, a person is asked.
- Another program that posts the same event at the same location after our send began cannot be told from us.
- `oauth2.googleapis.com/token` accepts RFC 3986 percent-encoding (`%20` rather than `+`).
- When route ids are absent, `GBP_ACCOUNT_ID` and `GBP_LOCATION_ID` are supplied via `CRED_IDENTITY` by the host driver.
- `channels_done_arg` lacks fields for `searchUrl`, `PROCESSING`, full 128-byte `name`, 401-vs-403 distinction,
  and edit/delete 404 absence; those live in `gbp_parsed`.

## Tests and fuzz target

- `gbp_request_build_test`: request wire shapes for send, edit, delete, check and token refresh.
- `gbp_request_button_test`: the event button, the empty text, the edit mask, refused addresses and ended events.
- `gbp_request_limit_test`: summary, title, media, schedule, language, service and operation refusals.
- `gbp_request_secret_test`: no credential in any built request and refresh capture extraction.
- `gbp_request_module_test`: module request emission and pre-call refusals.
- `gbp_request_refusal_test`: null arguments and bad inputs for checks and builders, refusal code mapping, module refusals.
- `gbp_parse_post_test`: post answer shapes, states, remote id packing and delete answers.
- `gbp_parse_check_test`: check list matching, absent, unsure and malformed list answers.
- `gbp_parse_list_test`: the verdict of every state, before and after a post is live, a rejected post, broken and long foreign rows, same title on another day or hour, posts of other
  publications, more pages, unknown start, an event that moved or was renamed since the send and the look by name.
- `gbp_request_named_test`: the look by name, the list without a name, an unsafe name, a name of another location and an unusable route.
- `gbp_parse_place_test`: answers that name another location, another account or another post, a look after a move, and a redirect.
- `gbp_parse_error_test`: error statuses, messages, retry clamp and driver outcomes.
- `gbp_parse_module_test`: module answer folds, check verdicts, refusal text and address recording.
- `gbp_parse_refusal_test`: parser refusals, malformed shapes, duplicate event key, overlong message prefix, driver
  outcomes, module body limits and long fields.
- `gbp_parse_duplicate_test`: one duplicate test per read key in success objects, `event`, error objects and listing
  rows; unread keys may repeat; UTF-8 boundary cuts and overlong refusal text.
- `gbp_parse_fuzz`: arbitrary answer bytes never crash and never yield `OK` with an invalid id or post state.
