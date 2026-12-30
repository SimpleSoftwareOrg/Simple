# editorial.posting_compose

Serves the `posting` action `compose` (tool `posting_compose`, editorial tool number 22): a person gives a text, and it
becomes a draft post that is tied to no calendar event, with one finished picture or none.

## Behavior

- Takes `call.asked` with tool 22 and the editorial address. `posting_ask` stays silent for this number.
- The caller is an active person with the editor right (role 2) or higher. Service and logged callers are refused.
- All arguments but `image_url` and `events` are required and unknown ones are refused: `key` (1 to 64 bytes of `a-z`, `0-9`, `-`), `channel` `1..16`,
  `lang` (two lowercase letters), `brand` `1..8`, `start_utc` `1..7258031999`, `text` (1 to 8,192 bytes of UTF-8, with
  something to see in it).
- Accepted: one `editorial.draft_wanted` (revision 1, origin and actor person, kind 0, `source_hash` the SHA-256 of the
  text), one `editorial.posting_audited`, one `call.reply` with the post id and the next action.
- With `events` (0 to 8 ids of 32 hex digits): `named_nights` judges them; one `editorial.post_names_set` before the draft when the list
  is not empty.
- With `image_url`: one `editorial.post_images_set` (one row, `poster`, order 0) before the draft, whose image list is `poster`.
- Refused: one audit record and one error reply, nothing else. The audit action is 2 (`edit`) in both cases.
- No text, key or argument name of the caller is in an audit record or a refusal, but for one: a sign that nobody can see is
  refused (62) with the last characters before it, at most 24, so that the caller finds the place.
- A tab in `text` is stored as a space and CR LF as a line break (`text_signs`), after the length is measured and before the
  rules, the channel's limit and the hash. The answer then says what changed, and shows the text as stored at its end.

## The picture

- `image_url`: `https://`, 9 to 256 bytes 0x21..0x7E, inside `editorial.image_base`, no `?`, `#`, `%`, backslash, `.` or `..` part.
- The file name ends in `.jpg`, `.jpeg` or `.png` in any letter case (the Viber adapter and Telegram take either case).
- A channel whose `media_formats` leave out PNG refuses `.png`; `media_formats` 0 refuses neither.
- With a picture the text limit is `caption_max_chars` (when 0, `text_max_chars`). A channel with `image_min` above 0 refuses a
  call without a picture.
- Nothing fetches the picture: neither its existence nor its size is known. The answer prints the address and says to look at it.
  An address is content-named: another picture is always another address.

## A new picture: `post_id` and `image_url` only

| Post | What happens |
|---|---|
| draft | stored; a new content hash |
| approved, scheduled, due | stored; the post turns stale and is not sent until `edit` and a new approval |
| stale | stored; still stale |
| being sent, outcome unknown, waiting for a person, live | nothing changes, and the answer says so |
| rejected, withdrawn | nothing changes; `edit` first |
| same address as before | nothing changes |
| of a calendar event, or not naming exactly `poster` | refused |

The same address rules apply, with the post's channel. The audit action is 2 (`edit`).

## One picture per key

Posts with the same key and brand (other channel or language) share one stored picture.

- `compose` with a used key and another picture than a post of that key uses is refused and names that post. The same picture is fine.
- A new picture through one post reaches all of them. The answer names each (channel, language, what it needs now; up to 16).
- Nothing changes when any of them is live, being sent, waiting for a person or of unknown outcome, or (still open) does not name exactly
  `poster`, or its channel refuses the address. Rejected and withdrawn ones are listed only.

## One key, one post

`event_id` is the mark "no event" of `posting_approval` (8 bytes) and bytes 8 to 15 of the SHA-256 over `COMPOSE`, the byte 1,
the brand byte and the key. No calendar id has the mark, so the check before sending knows that there is no event to look at,
and a post whose event is unknown is never taken for one of these. A caller gives a key, never an id. `post_id` follows from
it, the channel and the language by `drafting_post_id`. So the same key, brand, channel and language always name the same post.
A post with that id, in any state, refuses the call and names the post id. `editorial.posts` refuses a second one as well.

## Order of the checks

1. Caller, then right. 2. Arguments. 3. The key is new. 4. The channel has a descriptor and is enabled. 5. The picture's
address. 6. `rules_check_post_text`, as `approve` checks. 7. The text limit of the descriptor when it is not 0, with a picture
the caption limit, counted as the channel counts (`posting_length`; on Telegram an emoji is 2). 8. A required picture. 9. `posts_create`, which also refuses when the list of posts is full.
10. Both books of pictures (`posting.content`, `editorial.posts`) take the row. Nothing is emitted before all pass.

## What happens to the draft later

- Calendar events and a route or channel that is switched on leave it as it is.
- A route or channel that is switched off makes an unapproved draft stale when no enabled route fits it (the rule of
  `drafting`). `waiting` shows `state=stale action=edit`, `show` shows `state: stale`, and `edit` makes it a draft again.
- `approve` refuses a stale post and names `edit` in its answer.
- `start_utc` is the post's event time: automatic scheduling, `approve_period` and the weekly batch use it.

## Tests

- `posting_compose_test.c`: the accepted call, the used key, rights, channel, rules, the text limit, a full list.
- `posting_compose_picture_test.c`: each picture rule, the two limits, and each state of a new picture.
- `posting_compose_args_test.c`: each argument missing, wrong and out of range; key of 64 and 65 bytes; text of 8,192 and 8,193.
- `posting_compose_fuzz.c`: any argument bytes give one audit and one reply, at most one draft and picture, and never a second draft.
- `systems/posting/system/tests/posting_compose_system_test.c`: from `compose` to one send request.
- `systems/posting/system/tests/posting_week_compose_test.c`: proposing a weekly round-up text without storing anything.

## Proposing a week (`week`)

Calling `compose` with `week` (`YYYY-MM-DD`), `channel`, `lang` (`en` or `bg`), and optional `brand`, `links`
(default `true`) and `with_picture` (default `false`) proposes a weekly round-up text via `week_text_build` without
emitting any draft or picture event. It reuses `posting_content_button_of` for event links, `posting_zone_local_date`
and `posting_when_put_day` for local dates, `posting_phase_of` for ended events, `posting_view_buf_plain` for skipped
event titles, and `rules_check_post_text` / `answer_words_text_refusal` for club rules. Loops scan at most
`DRAFTING_EVENTS_CAP` (128) events, insertion-sort at most 128 skipped rows (at most 8,128 comparisons), and print at
most `POSTING_COMPOSE_LISTED` (16) skipped lines.

No state, no clock, no I/O, no allocation. The JSON arena and the text are in the module's scratch.
