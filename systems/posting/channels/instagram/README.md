# Instagram channel codec

Pure request builder and answer parser for the Instagram Graph API publishing flow in `systems/posting/channels`.
Host is `graph.instagram.com`, Graph API version lives in one constant (`/v26.0` in `src/instagram_common.c`), and
service number is `CHANNELS_SERVICE_PHOTO_NET` (`5`).

## Host, login type and version

- The account token comes from Instagram Login. That login type uses `graph.instagram.com`; `graph.facebook.com` takes a Page token.
- The host line of the token names that host: `IG_ACCESS_TOKEN_HOSTS=graph.instagram.com`. `IG_USER_ID_HOSTS` names it too.
- `sources.hooks_send` sends Instagram replies with the same secret name to `graph.facebook.com`. A host line may list both hosts,
  but an Instagram Login token is not expected to be accepted there.
- Version `v26.0` was chosen on 2026-12-22. Check it against the version table of the Graph API again each year.

## Layout note

The answer parsers moved to helper `systems/posting/channels/instagram_answer` (`instagram_parse.c`,
`instagram_parse_err.c`, `instagram_parse_list.c` and their shared types and support functions). `instagram_request`
stays as a separate `c_library` target in `systems/posting/channels/instagram/BUCK`, sharing `instagram_common` and using
a numbered glue family (`src/instagram_glue.c` for `instagram_module` / `instagram.request` and `src/instagram_glue_2.c`
for `instagram_2_module` / `instagram.parse`).

## Operations

| `operation` | `step` | Method and path template | Body template |
|---|---|---|---|
| `CHANNELS_OP_SEND` (1) | 0 or 1 | `POST /v26.0/<IDENTITY IG_USER_ID>/media` | `image_url` + caption/`is_carousel_item`, `media_type=STORIES` + `image_url` (no caption), or `media_type=CAROUSEL` ids |
| `CHANNELS_OP_CHECK` (4) | 1 | `GET /v26.0/<container-id>?fields=status_code` | empty |
| `CHANNELS_OP_CHECK` (4) | 0, ref `"quota"` | `GET /v26.0/<IDENTITY IG_USER_ID>/content_publishing_limit?fields=quota_usage,config` | empty |
| `CHANNELS_OP_PUBLISH_STEP` (6) | 2 | `POST /v26.0/<IDENTITY IG_USER_ID>/media_publish` | `creation_id=<pct>` |
| `CHANNELS_OP_CHECK` (4) | 0 or 2 | `GET /v26.0/<IDENTITY IG_USER_ID>/media?fields=id,caption,timestamp,permalink&limit=10` | empty |
| `EDIT`, `DELETE`, `TOKEN_REFRESH`, `NONE` | any | refused locally before any call | `OUTCALL_OUTCOME_REFUSED`, `error_code = CHANNELS_REFUSE_UNSUPPORTED_OP` |

Every request uses `Authorization: Bearer <SECRET IG_ACCESS_TOKEN>` via `lib/fmt/cred` templates. The token never
appears in any emitted event or state. The IG user id is taken from `EDITORIAL_ROUTE_ID_USER` (`7`) or
`EDITORIAL_ROUTE_ID_ACCOUNT` (`3`) in `"posting.content"` when present, falling back to `CRED_IDENTITY("IG_USER_ID")`.
Form fields are percent-encoded with an internal RFC 3986 encoder (`pct_append` in `src/instagram_common.c`).

## Limits and local refusals

- Defaults (overridden by non-zero `editorial_channel_desc` fields): 2,200 UTF-8 code points, 30 hashtags, 20 mentions.
- Hashtags and mentions count `#` and `@` at word starts followed by an ASCII word byte or non-ASCII UTF-8 lead byte.
- Text-only posts (empty `image_url`), non-`https://` image URLs, invalid UTF-8, invalid container ids (outside
  `[A-Za-z0-9_-]` or longer than 31 bytes), and encoded bodies above `CRED_BODY_MAX` (16,384 B) are refused before send.
- `instagram_module` reads `"posting.content"` (slot 0) for `SEND` and `PUBLISH_STEP` (requiring `approved == 1`, matching `pub_id`, `revision`,
  and `channel`, and the image URLs) and ignores `outcall.go` for other services.
- Carousel posts carry 2..4 images. The first item uses an empty ref or `"0"`, later items use `"0".."3"` (the item
  index), and the carousel container uses `"carousel"` with `children` in item order. One image keeps the single-image
  form. More than 4 images are refused as `bad content`. The calendar holds no alt text, so none is sent.
- Story posts (`content->story != 0`) require step 1 (`CHANNELS_STEP_CONTAINER`), an empty ref, and exactly one valid
  HTTPS image. They send
  `media_type=STORIES&image_url=<pct>` with no caption and use the ordinary `media_publish` step with the container id.
  Zero images refuse as `INSTAGRAM_REFUSE_STORY_NO_IMAGE` (`done_arg.error_code = 5`), more than one as
  `INSTAGRAM_REFUSE_STORY_MANY_IMAGES` (`6`), and an invalid URL as a bad image; caption limits do not apply.
- The carousel table (`instagram_carousel_table`, four publication slots) is filled from
  `channels.carousel_item_ready` entries: `pub_id`, `channel`, 1-based `slot`, `total` 2..4, and the container id as
  its 1..31-byte text tail. Container status `CHECK` answers that resolve an item also produce the same entry
  through `chan_sync`, so the table never relies on a length test of `channels.ended`.
- The publishing-limit `CHECK` parses `{"data":[{"quota_usage":N,"config":{"quota_total":M}}]}` (or the same fields at
  the root) into `done_arg.error_code = quota_usage` and `done_arg.expires_in_s = quota_total`, with a zero remote
  id; `chan_sync` turns the answer into `channels.quota_read` or `channels.quota_failed`. Both container `SEND` 2xx
  answers and container status `CHECK` 2xx answers copy the post image count (0..4) into `done_arg.expires_in_s`;
  `chan_sync` turns each item into `channels.carousel_item_ready`.
- All local refusals return `exchanged = 0`, `http_status = 0`, `done_arg.flags = CHANNELS_DONE_FLAG_NOT_SENT`, and
  `done_arg.error_code` set to a shared `CHANNELS_REFUSE_*` value (`1` unsupported op, `2` content missing, `3` over limit,
  `4` bad route (also a user id of the route with other letters than `A-Za-z0-9_-`, for every call), `5` story has no image, `6` story has many images).
- On `REFUSED` with a Graph error `"message"`, `instagram_on_answered` emits `channels.refusal_text` (sanitized via
  `channels_sanitize_refusal`, up to 128 bytes) directly before `outcall.result`.
- On `CHECK` listing answers without an explicit `calls->target`, `instagram_on_answered` fills the check prefix
  (up to 64 bytes) from approved `"posting.content"` and `start_utc` from `"channels.sends"` (start of the first send less 300 s),
  returning `CHECK_UNSURE` when one of them is missing. When the id of this publication is stored, only that id counts.

## Picture formats

JPEG only, at most 8 MB, 4:5 to 1.91:1, 320 to 1,440 wide (developers.facebook.com/docs/instagram-platform/content-publishing and its
reference page `ig-user/media`, read 2026-12-23, v27.0).
Another picture is named before the approval (`show`, `waiting`, `approve`), not by the service after it. `shared/posting_picture_form`
holds the same formats, compared at build time. An address changed by the channel's picture prefix (`image_form`) is not judged.

## Answer classification

- Step 1 / step 2 2xx: requires JSON object with valid `"id"` (1..31 B for step 1, 1..36 B for step 2).
- Container state 2xx: `FINISHED` and `PUBLISHED` -> `CHECK_PRESENT`; `IN_PROGRESS` -> `CHECK_UNSURE`; `ERROR` and
  `EXPIRED` -> `CHECK_ABSENT`; anything else -> `BAD_ANSWER`.
- Listing check 2xx: matches an item with valid UTC timestamp `>= start_utc` whose caption matches the target prefix
  (first 64 bytes when target length is 64, exact match when shorter). A row stored for another publication is
  skipped. Clean miss in fewer than 10 rows -> `CHECK_ABSENT`; 10 rows without ours, missing target,
  missing caption/id, or malformed timestamp -> `CHECK_UNSURE`; invalid envelope -> `BAD_ANSWER`.

A miss in the list is not certain: the service answered about the list and not about this one message, so Simple records the post as not found and never as taken down by the service.

- HTTP `5xx` -> `UNKNOWN`, whatever code the answer names: the post may be online, so no step goes again by itself.
- Graph API errors in any other answer: `190` -> `UNAUTHORIZED`; `4`, `17`, `32`, `613`, HTTP `429`, `9`/`2207042` -> `LIMITED`;
  `10`, `200..299` -> `UNAUTHORIZED`; `9007`/`2207027` on step 2 -> `LIMITED` (wait); `1`, `2` -> `UNKNOWN`;
  `100`, `36003` -> `REFUSED`; unknown code or malformed error object -> `BAD_ANSWER`.
- Driver errors preserve `exchanged` in `done_arg.flags`. An exchanged failure on step 2 never reports clean refusal.

## Address recording

On a successful listing `CHECK` match whose `permalink` passes `channels_address_valid`, `instagram_on_answered` emits
`channels.address` (24 B fixed plus the URL tail) directly before `outcall.result`. `SEND` and `PUBLISH_STEP` answers
carry only an id and no address. A missing, non-`https://`, credential-bearing, token-query or over-512-byte
`permalink` is dropped and no address event is emitted; the check still classifies normally.

## Assumed, to check against the live service

- Access token template uses `CRED_SECRET` `IG_ACCESS_TOKEN` (no refresh flow is specified for this task); switch to
  `CRED_TAKEN` if a token-refresh call is added later.
- Graph API path version `/v26.0` and `application/x-www-form-urlencoded` encoding with `%20` spaces.
- `channels_done_arg` (48 B) has no URL field, so `outcall.result` carries `remote_id` only; `instagram_parse_answer`
  also returns `permalink` in `instagram_parse_outcome`.
- Alt text is not sent: the calendar holds none. Stories are single-image containers sent as `media_type=STORIES`.
- `channels_catalog.h` has no distinct "not supported" or "wait" outcome code: unsupported ops use
  `OUTCALL_OUTCOME_REFUSED` with `error_code = CHANNELS_REFUSE_UNSUPPORTED_OP` (`1`), and container-not-ready
  (`9007` / `2207027`) uses `OUTCALL_OUTCOME_LIMITED`.
- `instagram_glue_2.c` lists `CHANNELS_OUTCALL_REQUEST` in `instagram_answered_emits` because `tools/evborders.sh`
  requires every kind reserved in the first glue file of a family to appear in sibling glue emit tables.
- Caption limit `2200` and hashtag limit `30` match `docs/posting/channels.md`; mention limit `20` is not a field
  in `editorial_channel_desc`, so it stays at 20.

## Tests and fuzz target

- `instagram_look_test`: start of the send, unknown start, the own id, ids of other publications and a full page.
- `instagram_audit_common_test`: direct refusal paths of form encoding, caption limits, URL checks, carousel helpers
  and request build arguments, tail capacity and tail pointer.
- `instagram_audit_module_refusal_test`: every local refusal through the request handler, checking the error code,
  `exchanged = 0`, `CHANNELS_DONE_FLAG_NOT_SENT`, no request emitted and unchanged state.
- `instagram_audit_answer_test`: step 1 and step 2 id bounds, container states, quota shapes, listing verdicts and
  address drops through the answer handler.
- `instagram_audit_answer_error_test`: Graph error classes, HTTP statuses, refusal text emission and malformed error
  bodies through the answer handler.
- `instagram_audit_answer_driver_test`: driver outcome mapping with and without `exchanged`, including publish step 2.
- `instagram_audit_state_test`: call slot clamping and wrap, result matching, restart rows and carousel item validation.
- `instagram_audit_module_drop_test`: silent answer drops for missing call state, bad sequence, short scratch and bad body windows.
- `instagram_audit_fuzz`: arbitrary answer bodies with operation, step, status, driver outcome and target controls.
