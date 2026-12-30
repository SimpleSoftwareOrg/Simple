# editorial.posting_watch

The `alerts` and `where` answers of the `posting` MCP tool for `systems/posting` subsystem `editorial` (scope 1), plus the pure `posting_watch_needs_you` count and `posting_watch_say_needs_you` sentence formatter.
Split from `../posting_view` so both modules stay below the 2,000-line limit. Reads the same twelve tables as
`posting_view`, holds no state of its own, and delegates routing, reply emission, blob emission, and paging to
`../posting_reply_pages` and shared fact helpers to `../posting_facts`.

| Part | Content |
|---|---|
| module name | `editorial.posting_watch`; descriptor `posting_watch_module` |
| handles | `EDITORIAL_POSTING_ANSWERED` when `posting_reply_pages_is_watch_answer` is true (`POSTING_OUTCOME_OK` and `POSTING_TOOL_ALERTS` or `POSTING_TOOL_WHERE`) |
| emits | `EDITORIAL_CALL_REPLY`, `EDITORIAL_IO_BLOB_PART`, `EDITORIAL_IO_BLOB_CLOSE` |
| reads | `editorial.posts`, `editorial.publications`, `editorial.drafting`, `editorial.posting_alerts`, `editorial.pub_marks`, `posting.content`, `editorial.rules`, `editorial.week_batch`, `editorial.pub_follow`, `editorial.posting_view_messages`, `editorial.setup_owners`, `editorial.schedule` |
| folds | nothing |
| state | none |
| scratch | `posting_watch_scratch` (`list_buf`, `reply_buf`, `pub_views`, `blob_hash`, `order`, `approve_ask`, `plan_room`, `planned`, `counts`) |

Refusals of `alerts` and `where`, and every other action, are ignored here and answered by `../posting_view`.
When tables, tail length, or scratch are missing or too small for an accepted `alerts`/`where` answer, this module
sends `"Failed: the posting tool is not available; nothing was changed.\n"`.

| Public API | Purpose |
|---|---|
| `posting_watch_needs_you(facts, person, out)` | walks the rows that `alerts` shows and counts person-severity rows the person may settle (`alert_words` step-to-tool table); viewers and strangers both get zeroes |
| `posting_watch_say_needs_you(out, moment, text)` | formats one English sentence with `posting_when_put_time`, or nothing when `total` is 0 |

| File in `src/` | Content |
|---|---|
| `posting_watch_glue.c` | descriptor, handler thunk, twelve read accessors, three emit functions |
| `posting_watch_on.c` | routing check, loading facts, dispatch to `alerts` or `where` |
| `posting_watch_facts.c` | alert-only helpers moved from `../posting_facts` (`held_back`, `leaving`, `nowhere`, `event_of`, `is_watched`) |
| `posting_watch_walk.c` | one row walk over stored alerts, computed posts, computed publications and planned rows, used by both `alerts` and `posting_watch_needs_you` |
| `posting_watch_alerts.c` | formatting and paged rendering of `alerts` over the walk |
| `posting_watch_alerts_more.c` | synthesized post and publication alert rows (`no_destination`, `held_back`, `leaving`, `posts_held`) |
| `posting_watch_planned.c` | synthesized planned-not-going and key-unknown rows grouped by channel and reason |
| `posting_watch_needs_you.c` | `posting_watch_needs_you` and `posting_watch_say_needs_you` over the walk |
| `posting_watch_where.c` | formatting and inline-or-blob rendering of `where` |

Search bounds:
- `where` lists every publication of a post: the first 16 from one pass over `PUBLICATIONS_CAP` (4096), each later one by a pass of its own (`publications_next_view`), at most 496 for one answer because the list ends at 512 rows; it then says `truncated=1`.
- `posting_watch_prepare` runs one linear pass each over `POSTS_CAP` (2048), `PUBLICATIONS_CAP` (4096), `POSTING_ALERTS_CAP` (512), and `POSTING_WATCH_PLANNED_GROUPS` (272), plus `draft_join` over at most `EDITORIAL_CHANNELS_MAX` (16) channels and a single-pass count fill over `POSTING_ALERTS_CAP` and `PUBLICATIONS_CAP`.
- `posting_watch_walk_next` steps linearly through `POSTING_ALERTS_CAP` (512), `POSTS_CAP` (2048), `PUBLICATIONS_CAP` (4096), and `POSTING_WATCH_PLANNED_GROUPS` (272), recorded in `alert_steps`, `post_steps`, `pub_steps`, and `planned_steps`.
- `posting_watch_offer_alerts` runs one walk pass over those 6,928 places and offers each candidate to `posting_order_page_offer`; every pass is counted in `order.looked_at`.
- `posting_watch_collect_alerts` and `posting_watch_scan_rights` fill pages of at most `POSTING_ORDER_PAGE_MAX` (41) keys with `posting_order_page_init` and the last key as the next cursor. Each page fill is one bounded `posting_watch_offer_alerts` pass of 6,928 places, and the number of pages is at most the rows divided by 41 plus one. Rows before `offset` are skipped while walking the keys of each page; no search restarts inside a page.
- The key room is `posting_view_order.pages.keys`; formatting a row or scanning one alert does not fill a page again, so the room is not used at the same time by another pass.
- Per-post deduplication in `posting_watch_needs_you` uses caller-provided `room->post_flags[POSTS_CAP]` in O(1) per post.
- Channel rows (`drafts_wait`, `planned_not_going`, `planned_key_unknown`) count `row.count` without deduplicating against a single leader post.

`posting_watch_alerts_page_test` compares 300 stores with its own sort at seven offsets: 0, 1, 40, 41, 42, the last and the one before it. The seven stores of 512 alerts cost the most under the sanitizers, so their offsets stand in `posting_watch_alerts_full_page_test`, a few to a case; bit n of `which` picks the n-th offset.
