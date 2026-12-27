# editorial.posting_post_facts

Base per-post and per-publication facts shared by `../posting_facts`, `../posting_view`, and `../posting_watch`.
Does no I/O, reads no clock, holds no mutable static state, and emits nothing.

| File in `src/` | Content |
|---|---|
| `posting_facts_books.c` | `post_known_books` adapter, rule refusal lookup, typed message number, next change, own publication lookup, `leaves_again`, and name tail helper |
| `posting_facts_approve.c` | cached `posting_ask_refuses` verdict per post slot |
| `posting_facts_names.c` | channel name, event date and title at the end of a row, and row rank by event |
| `posting_facts_leaving.c` | whether a send, edit, or deletion is held by channel state, and the `waiting` notice for a leaving message |
| `posting_facts_seen.c` | whether a message was seen online (by a look, by a person, or not yet) |
| `posting_facts_share.c` | `posting_facts_all_present`, `posting_facts_proposal_of`, `posting_facts_is_near`, `posting_facts_put_follow` |
| `posting_facts_stopped.c` | publications waiting because their channel is disabled, stopped, switched off or paused, and API failure reason text |
| `posting_facts_quiet.c` | planned or approved posts waiting on a quiet day, and `stands_now` output |
| `posting_facts_online.c` | whether a post is online, gone, withdrawn for a reason, wanted since, or has unsent newer text |
| `posting_facts_rows.c` | event phase (`ahead`, `closed`, `too_late`), `posting_rows_no_step`, and the grouped `not_sent` summary line |
| `posting_facts_state.c` | whether the live message is an older version after a failed change, and post state wording |
| `posting_facts_missed.c` | lookup of the active missed alert and `posting_view_no_step` |

`posting_post_facts` never depends on `../posting_facts`; `../posting_facts` exports this header so existing callers keep working without changing unrelated packages.

Each scan is bounded by its fixed table cap: `publications_count` (`PUBLICATIONS_CAP`) in `posting_facts_seen.c`, `POSTING_ALERTS_CAP` in `posting_facts_rows.c`, and `RULES_QUIET_DATES_MAX + 7` (71 days) in `posting_facts_all_days_quiet` (`posting_facts_quiet.c`).
