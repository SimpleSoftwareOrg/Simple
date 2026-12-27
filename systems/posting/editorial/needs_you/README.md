# needs_you

Pure helper that counts how many posts and alerts need a person, which ones are soon or missed, the earliest deadline, and formats one English sentence. It holds no state, emits no events, and reads no clock of its own.

## Public API
- `needs_you_count(facts, person, out)`: fills `total`, `soon` (strictly less than `NEEDS_YOU_SOON_S = 7200` seconds ahead and not past, without a yes), `missed` (time passed without going out), `first_utc`, `first_kind` (`POST` or `CHANNEL`), `first_channel`, `first_post`, `first_is_soon`, and step counters (`alert_steps`, `post_steps`, `pub_steps`).
- `needs_you_say(out, moment, text)`: writes one sentence using `posting_when_put_time`, or nothing when `total` is 0.

## Rights
Calls `posting_ask_authorize` for `POSTING_TOOL_ALERTS` first; a person without posting read access gets zeroes and no deadline. Each shown person-severity row is also checked against its settling right (`posting_ask_authorize` for editorial actions, `posting_setup_is_owner` for owner-only actions).

## Search bounds
- Alert pass: one linear scan bounded by `POSTING_ALERTS_CAP` (512); step count stored in `out->alert_steps`.
- Post pass: one linear scan bounded by `POSTS_CAP` (2048); step count stored in `out->post_steps`.
- Publication pass: one linear scan bounded by `PUBLICATIONS_CAP` (4096); step count stored in `out->pub_steps`.
- Per-post deduplication uses caller-provided `room->post_flags[POSTS_CAP]` in O(1) per post.
