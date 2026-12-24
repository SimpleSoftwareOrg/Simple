# posting.content desk facts

What `assist.desk_ask` needs of one publication, read from the state of `posting.content`. A pure helper beside it, as
`posting_content_shape` is: no state, no I/O, no clock. `posting_content_desk_facts(state, pub_id, &facts)`:

- Resolves `pub_id` to the matching `(post, revision)` and optional mirrored calendar event for `assist.desk_ask`.
- Returns `post_text`, `use_bg` (`1` when `lang == "bg"`), `title`, language-selected `short_text`, `lineup` (`djs`),
  language-selected `dress_code`, `tickets`/`ticket_count`, and local `start_local`/`end_local` computed via
  `editorial.rule_zone_set` (UTC offset `0` when unset; `has_end_local = 0` when `end_utc <= start_utc`).
- Stored lengths exceeding catalog bounds yield empty slices (or zero tickets) without reading out of bounds.
- A null argument, an unknown publication, or a post of another revision returns false.

The tests are in `posting_content_test` and `posting_content_fuzz`.
