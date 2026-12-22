# editorial.posting_compose

Serves the `posting` action `compose` (tool `posting_compose`, editorial tool number 22): a person gives a text, and it
becomes a draft post that is tied to no calendar event. Text only.

## Behavior

- Takes `call.asked` with tool 22 and the editorial address. `posting_ask` stays silent for this number.
- The caller is an active person with the editor right (role 2) or higher. Service and logged callers are refused.
- All arguments are required and unknown ones are refused: `key` (1 to 64 bytes of `a-z`, `0-9`, `-`), `channel` `1..16`,
  `lang` (two lowercase letters), `brand` `1..8`, `start_utc` `1..7258031999`, `text` (1 to 8,192 bytes of UTF-8).
- Accepted: one `editorial.draft_wanted` (revision 1, origin and actor person, kind 0, no images, `source_hash` the
  SHA-256 of the text), one `editorial.posting_audited`, one `call.reply` with the post id and the next action.
- Refused: one audit record and one error reply, nothing else. The audit action is 2 (`edit`) in both cases.
- No text, key or argument name of the caller is in an audit record or a refusal.

## One key, one post

`event_id` is the mark "no event" of `posting_approval` (8 bytes) and bytes 8 to 15 of the SHA-256 over `COMPOSE`, the byte 1,
the brand byte and the key. No calendar id has the mark, so the check before sending knows that there is no event to look at,
and a post whose event is unknown is never taken for one of these. A caller gives a key, never an id. `post_id` follows from
it, the channel and the language by `drafting_post_id`. So the same key, brand, channel and language always name the same post.
A post with that id, in any state, refuses the call and names the post id. `editorial.posts` refuses a second one as well.

## Order of the checks

1. Caller, then right. 2. Arguments. 3. The key is new. 4. The channel has a descriptor and is enabled.
5. `rules_check_post_text`, as `approve` checks. 6. `text_max_chars` of the descriptor when it is not 0, in UTF-16 units: an
emoji is 2. 7. `posts_create`, which also refuses when the list of posts is full.

## What happens to the draft later

- Calendar events and a route or channel that is switched on leave it as it is.
- A route or channel that is switched off makes an unapproved draft stale when no enabled route fits it (the rule of
  `drafting`). `waiting` shows `state=stale action=edit`, `show` shows `state: stale`, and `edit` makes it a draft again.
- `approve` refuses a stale post and names `edit` in its answer.
- `start_utc` is the post's event time: automatic scheduling, `approve_period` and the weekly batch use it.

## Tests

- `posting_compose_test.c`: the accepted call, the used key, rights, channel, rules, UTF-16 limit, a full list.
- `posting_compose_args_test.c`: each argument missing, wrong and out of range; key of 64 and 65 bytes; text of 8,192 and 8,193.
- `posting_compose_fuzz.c`: any argument bytes give one audit and one reply, at most one draft, and never a second one.
- `systems/posting/system/tests/posting_compose_system_test.c`: from `compose` to one send request.

No state, no clock, no I/O, no allocation. The JSON arena and the text are in the module's scratch.
