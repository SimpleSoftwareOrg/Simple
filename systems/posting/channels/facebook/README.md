# Facebook Page channel codec

Request builder and answer parser for the Facebook Pages Graph API (`graph.facebook.com`, API version `v26.0`).
Pure C, static memory only, no allocation, no I/O, no writable static state.

## API version and credentials

- The Graph API version is kept in one constant: `FACEBOOK_GRAPH_VERSION` (`"v26.0"`) in `facebook_common.h`.
- Version `v26.0` was chosen on 2026-12-22. Check it against the version table of the Graph API again each year.
- Host: `FACEBOOK_GRAPH_HOST` (`"graph.facebook.com"`).
- Service number: `CHANNELS_SERVICE_SOCIAL_FEED` (`4`), slot `CHANNELS_SLOT_SOCIAL_FEED` (`4`).
- The Page access token is named in the authorization template as `CRED_SECRET("FACEBOOK_PAGE_TOKEN")` inside
  `GROUP(LITERAL("Bearer "), SECRET("FACEBOOK_PAGE_TOKEN"))`. No token byte ever appears in code, events, or state.
- When building from `outcall.go` (`facebook_module`), the page id is taken from `EDITORIAL_ROUTE_ID_PAGE` (`2`) in
  `"posting.content"` when present, falling back to `CRED_IDENTITY("FACEBOOK_PAGE_ID")`.

## Operations

| Operation | Contract code | Method | Path | Body |
|---|---|---|---|---|
| Send text | `CHANNELS_OP_SEND` (1) | `POST` | `/v26.0/<page-id>/feed` | `message=...` (optional `&link=...`) |
| Send photo | `CHANNELS_OP_SEND` (1, `is_photo`) | `POST` | `/v26.0/<page-id>/photos` | `url=...` (optional `&message=...`) |
| Edit text | `CHANNELS_OP_EDIT` (2) | `POST` | `/v26.0/<post-id>` | `message=...` |
| Delete | `CHANNELS_OP_DELETE` (3) | `DELETE` | `/v26.0/<post-id>` | empty |
| Check listing | `CHANNELS_OP_CHECK` (4) | `GET` | `/v26.0/<page-id>/feed?fields=id,message,created_time&limit=10` | empty |
| Token refresh / publish step / other | 0, 5, 6, >6 | refused | none | `OUTCALL_OUTCOME_REFUSED`, `NOT_SENT`, `http_status = 0` |

Form values are percent-encoded with a small RFC 3986 encoder in `src/facebook_request.c` (unreserved bytes kept;
space is `%20`; quotes, backslashes, control bytes, `&`, `%`, `+`, and Cyrillic UTF-8 bytes become `%XX`).
`lib/fmt/pct` is not imported because it transitively includes `lib/fmt/httpdef/httpdef.h`, whose plain `int`
struct members trigger `debtcheck`.

## Outcome mapping

| Answer / condition | `outcall_outcome` | `flags` | Notes |
|---|---|---|---|
| 2xx `SEND` text `{"id":"<page>_<post>"}` | `OK` (0) | `EXCHANGED` | `remote_id` is `id` (1..36 B) |
| 2xx `SEND` photo `{"id":"<photo>","post_id":"<page>_<post>"}` | `OK` (0) | `EXCHANGED` | `remote_id` is `post_id` (1..36 B) |
| 2xx `EDIT` / `DELETE` `{"success":true}` | `OK` (0) | `EXCHANGED` | `{"success":false}` or string is `BAD_ANSWER` |
| 2xx `CHECK` `{"data":[...]}` | `OK` (0) | `EXCHANGED` | `PRESENT`, `ABSENT` or `UNSURE`, see "The look at a post" |
| HTTP 429 | `LIMITED` (7) | `EXCHANGED` | `retry_after_s` defaults to 360 s (clamped to 360..3600 s) |
| Error codes `102`, `104`, `190` | `UNAUTHORIZED` (6) | `EXCHANGED` | Token expired or invalid |
| Error codes `4`, `17`, `32`, `613`, `80001` | `LIMITED` (7) | `EXCHANGED` | `retry_after_s` defaults to 360 s |
| Error codes `3`, `10`, `200..299`, `1` with subcode `2853006` on `EDIT` / `DELETE` | `REFUSED` (1) | `EXCHANGED` | Only this post is refused; the channel goes on |
| The same codes on other calls | `UNAUTHORIZED` (6) | `EXCHANGED` | Permission refused (credential class) |
| Error codes `100`, `324`, `368`, `1609005`, and `506` on `EDIT` / `DELETE` | `REFUSED` (1) | `EXCHANGED` | Content refused; keeps first 256 B sanitized message |
| Error code `506` on `SEND` | `UNKNOWN` (9) | `EXCHANGED` | The same post is there already: looks, then a person |
| Any other code in a 4xx answer, and every HTTP 5xx | `UNKNOWN` (9) | `EXCHANGED` | Post may exist; never reported as clean failure |
| Non-JSON or undocumented 2xx / 4xx body | `BAD_ANSWER` (4) | `EXCHANGED` | Treated as unknown by `chan_sync` |
| Driver `UNREACHABLE` / `TLS` (not exchanged) | `UNREACHABLE` (2) | `NOT_SENT` | Retryable |
| Driver `UNREACHABLE` / `TLS` / `TOO_LARGE` / `NO_ROOM` (exchanged) | `UNKNOWN` (9) | `EXCHANGED` | Ambiguous post state |
| Driver `NO_SECRET` | `NOT_CONFIGURED` (8) | `NOT_SENT` | Forces `exchanged = 0` |
| Driver `AGAIN` / unknown | `UNKNOWN` (9) | `EXCHANGED` | Fail closed |

Every key the parser reads in a success object, error object or listing row (`id`, `post_id`, `success`, `data`, `error`,
`code`, `error_subcode`, `message`, `created_time`) must not repeat in the same object; a duplicate is `BAD_ANSWER` (4) with `EXCHANGED`
and no refusal text, while unread keys may repeat.

## Which errors are a clear no

Only an error of this list says that nothing was made or changed. Every other code stays `UNKNOWN`: the post may be online, and it is not
sent again. The list comes from Facebook's pages, read on 2026-12-23; they name no version for the error codes themselves.

| Code | What Facebook means | Class | Page |
|---|---|---|---|
| `3` | the app lacks the capability or the permission | missing right | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `10`, `200..299` | a permission was not given or was taken back | missing right | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `1` with subcode `2853006` | no right on this Page | missing right | [Pages API errors](https://developers.facebook.com/documentation/pages-api/error-codes) |
| `102`, `190` | the session or the token is no longer good | token | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `104` | the call needs a valid signature | token | [Page post](https://developers.facebook.com/docs/graph-api/reference/pagepost/) |
| `100` | a parameter is wrong | refused | [Page photos](https://developers.facebook.com/docs/graph-api/reference/page/photos/) |
| `324` | the picture is missing or not usable | refused | [Page photos](https://developers.facebook.com/docs/graph-api/reference/page/photos/) |
| `368` | blocked for now because of the rules | refused | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `506` | the same post twice in a row | refused for a change, unclear for a send | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `1609005` | the link could not be read | refused | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `4`, `17` | too many calls | limited | [error handling](https://developers.facebook.com/docs/graph-api/guides/error-handling/) |
| `32`, `613`, `80001` | too many calls | limited | [rate limits](https://developers.facebook.com/docs/graph-api/overview/rate-limiting/) |

Not on the list on purpose: `1` and `2` (a fault at Facebook, the call may have worked), `341` (Facebook names downtime as one cause) and `459`
(listed only for reading). An HTTP 5xx is unclear whatever code it carries.

`506` on a send says that nothing new was made, and also that the same text is online: from an earlier send of ours whose answer was lost, or
because a person posted it there. So the page is looked at. The look reaches back to the first send of this publication and finds our own post.
An older one is not taken for ours; then a person decides.

## An answer about another page

- `SEND`: a post id that does not begin with the page of the route is `BAD_ANSWER`, and no number is taken.
- `CHECK`: a found row of another page is `UNSURE`. While the route has another page than at the send, every look is `UNSURE`: the new page
  says nothing about a post on the old one.
- `EDIT` and `DELETE`: a stored `<other page>_<post>` is refused with `BAD_ROUTE` before the call.
- A route without a page is not compared: the default page is known only where the token is.

## Limits and failure cases

- `FACEBOOK_TEXT_MAX_CHARS = 63206` and `FACEBOOK_CAPTION_MAX_CHARS = 63206` (Unicode code points, strict UTF-8).
- `FACEBOOK_V1_TEXT_MAX_BYTES = 8192` (per `docs/posting/channels.md` §2 v1 `editorial.post_drafted` cap).
- `FACEBOOK_BODY_MAX_BYTES = 16384` (matches `CRED_BODY_MAX` in `lib/fmt/cred/cred.h`; percent-encoded Cyrillic takes 6 B per char).
- `FACEBOOK_SCHED_MIN_S = 600`, `FACEBOOK_SCHED_MAX_S = 2592000`.
- `FACEBOOK_DONE_REMOTE_ID_MAX = 36` (matches `CHANNELS_DONE_REMOTE_ID_MAX`). Ids longer than 36 B yield `BAD_ANSWER` (`UNSURE` in `CHECK`).
- URLs for `link` and `image_url` must pass `http_url_split` (`https://`, max 2048 B).
- `page_id` is ASCII digits only (1..32 B). `post_id` is ASCII digits with at most one `_` separating non-empty digit runs (1..128 B).
- `channels_done_arg.error_code` uses the shared `CHANNELS_REFUSE_*` codes (`UNSUPPORTED_OP` = 1, `CONTENT_MISSING` = 2,
  `OVER_LIMIT` = 3, `BAD_ROUTE` = 4).
- `facebook_module` reads `"posting.content"` (slot 0) for `SEND` (requiring `approved == 1`, matching `pub_id`, `revision`,
  and `channel`; `0` images posts to `/feed`, `1` image posts to `/photos`, and `> 1` images is refused with
  `CHANNELS_REFUSE_OVER_LIMIT`) and `EDIT`, plus `EDITORIAL_ROUTE_ID_PAGE` (`2`) and `remote_id` fallback.
- `EDIT` and `DELETE` are refused with `CHANNELS_REFUSE_BAD_ROUTE` when the content is not known or `message_moved` is set: the message
  stands on another page than the route names.
- The answer to a `SEND` is read by its own shape, never by the pictures the post has when it comes: a person may have written another text
  while the call was out. An `id` of digits only is a photo, and then `post_id` must be there too; an `id` `<page>_<post>` is the post.
  `facebook_book_entry.is_photo` is kept for the stored format and not used.
- On `REFUSED` with a non-empty error message, `facebook_on_outcall_answered` emits `channels.refusal_text` (sanitized
  via `channels_sanitize_refusal`, up to 128 bytes) directly before `outcall.result`.

## Picture formats

JPEG, PNG, GIF, BMP and TIFF, at most 10 MB (developers.facebook.com/docs/graph-api/reference/page/photos, read 2026-12-23, v27.0). WebP is
not listed.
Another picture is named before the approval (`show`, `waiting`, `approve`), not by the service after it. `shared/posting_picture_form`
holds the same formats, compared at build time. An address changed by the channel's picture prefix (`image_form`) is not judged.

## The look at a post

The list holds the 10 newest posts. How a row is judged:

- When `"posting.content"` holds the id of this publication, only that id counts.
- A row whose id is stored for another publication is not ours.
- Else the first 64 bytes of the text must match and `created_time` must not be before the start of the first send less 300 s
  (`"channels.sends"`, read slot 2). When the start is not known, the verdict is `UNSURE`.
- When ours is not among 10 rows, the verdict is `UNSURE`: the list may go on.

A miss in the list is not certain: the service answered about the list and not about this one message, so Simple records the post as not found and never as taken down by the service.

## Package layout

`tools/evborders.py` classifies packages strictly by 4-segment paths (`systems/<system>/<subsystem>/<module>`) and
requires `src/<basename>_glue.c` defining `<basename>_module`. Therefore `facebook_common`, `facebook_request`,
`facebook_parse`, and `facebook` live as separate library targets inside `systems/posting/channels/facebook/BUCK`.

## Address recording

Recorded Graph answers carry only post or photo ids and listing rows (`id`, `message`, `created_time`); no answer
holds an address and neither this README nor the posting notes states an address form. The codec emits no
`channels.address`; a live Facebook post keeps an empty address.

## Assumed, to check against the live service

- API version `v26.0` is current and supports all five endpoints above.
- The Page access token is stored as `CRED_SECRET("FACEBOOK_PAGE_TOKEN")` rather than refreshed via `CRED_TAKEN`.
- The Page id is stored as `CRED_IDENTITY("FACEBOOK_PAGE_ID")`.
- Compound post ids match `<digits>_<digits>` and fit within 36 bytes (`CHANNELS_DONE_REMOTE_ID_MAX`).
- `POST /<version>/<page-id>/photos` returns numeric `id` and compound `post_id`.
- `GET /<version>/<page-id>/feed` returns `created_time` as ISO-8601 (`+HHMM`, `+HH:MM`, or `Z`) and `message` strings.
- Form encoding with `%20` for space is accepted identically to `+`.
- Unrecognized 4xx Graph error codes are classified as `UNKNOWN` to avoid falsely reporting a created post as failed.
- `outcall_catalog.h` has no separate `NOT_SUPPORTED` outcome, so unsupported operations return `OUTCALL_OUTCOME_REFUSED`.

## Tests and fuzz target

- `facebook_request_test`: built Graph requests, form encoding, credential references, unsupported operations and service.
- `facebook_limits_test`: literal text and body limits, scheduling bounds, bad URLs, page ids and post ids.
- `facebook_parse_test`: 2xx, 4xx, 5xx and driver outcomes, error-code classes, sanitized error text and duplicate keys.
- `facebook_check_test`: listing matches, absent verdicts, overlong messages, malformed rows, duplicate keys and bad JSON.
- `facebook_look_test`: start of the send, unknown start, the own id, ids of other publications and a full page.
- `facebook_module_test`: module wiring, posting content use, refusals, photo answers and restart state.
- `facebook_common_refusal_test`: every refusal of the digit, post id, URL, UTF-8 and ISO time checks.
- `facebook_request_refusal_test`: every build reason and code, null arguments, encoder overflow, bad fields and limits.
- `facebook_parse_refusal_test`: driver and status refusals, malformed error bodies, duplicate error keys, wait clamps and
  check verdicts.
- `facebook_module_refusal_test`: module refusals for step, content, image URL, edit, delete, answer guards and scratch.
- `facebook_place_test`: answers and stored numbers of another page, a look after a move, a redirect, and every error code of the list above
  with its neighbours.
- `facebook_parse_fuzz`: arbitrary answer bytes and driver values never crash or return `OK` outside 2xx answered.
