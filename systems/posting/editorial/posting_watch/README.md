# editorial.posting_watch

The `alerts` and `where` answers of the `posting` MCP tool for `systems/posting` subsystem `editorial` (scope 1).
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
| scratch | `posting_watch_scratch` (`list_buf`, `reply_buf`, `pub_views`, `blob_hash`, `order`, `approve_ask`, `plan_room`) |

Refusals of `alerts` and `where`, and every other action, are ignored here and answered by `../posting_view`.
When tables, tail length, or scratch are missing or too small for an accepted `alerts`/`where` answer, this module
sends `"Failed: the posting tool is not available; nothing was changed.\n"`.

| File in `src/` | Content |
|---|---|
| `posting_watch_glue.c` | descriptor, handler thunk, twelve read accessors, three emit functions |
| `posting_watch_on.c` | routing check, loading facts, dispatch to `alerts` or `where` |
| `posting_watch_facts.c` | alert-only helpers moved from `../posting_facts` (`held_back`, `leaving`, `nowhere`, `event_of`, `is_watched`) |
| `posting_watch_alerts.c` | ranking, draft joining, formatting, and paged rendering of `alerts` |
| `posting_watch_alerts_more.c` | synthesized post and publication alert rows (`no_destination`, `held_back`, `leaving`, `posts_held`) |
| `posting_watch_where.c` | formatting and inline-or-blob rendering of `where` |

Bounded loops: every scan is bounded by `POSTING_ALERTS_CAP`, `POSTS_CAP`, `PUBLICATIONS_CAP`, `EDITORIAL_CHANNELS_MAX`,
or `POSTING_WATCH_INLINE_MAX` / `POSTING_WATCH_BLOB_ROWS_MAX`.
