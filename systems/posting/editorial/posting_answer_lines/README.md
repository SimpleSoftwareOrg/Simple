# posting_answer_lines

Pure helper holding line formatting and small scans moved unchanged from `editorial.posting_view` and
`editorial.posting_facts`. It holds no state, depends on no event module, and never allocates.

| File | Content |
|---|---|
| `src/posting_answer_lines_show.c` | `show` header, `written:`/`replaced:`, `wanted_again`, publication row prefix, `gone`/`not_found`, and `what_differs` |
| `src/posting_answer_lines_alerts.c` | `needs_person` list, draft-wait leader/joining, alert identity/address/header, leaving alert body, settle/answer-step helpers |
| `src/posting_answer_lines_where.c` | `where` rank/prefix/alert/gone/blob lines, `approve_period` moved-place and shown-day lines, waiting count/head, and `need` label/part output |
| `src/posting_answer_lines_steps.c` | the step, the proposed time and the right event of a row, and what a record or the content alone decides |

## Bounds

Every loop runs at most the fixed caller-passed capacity or table size:
- `posting_answer_lines_append_needs`: at most `max_shown` iterations (each calls `posting_alerts_next_need`, bounded by `POSTING_ALERTS_CAP`).
- `posting_answer_lines_draft_leader` and `posting_answer_lines_join_drafts`: bounded by `join->cap` (`POSTING_ALERTS_CAP`).
- `posting_answer_lines_has_own_alert`: bounded by `POSTING_ALERTS_CAP`.
- `posting_answer_lines_count_ranked`: the rows of a list, those whose rank is not `POSTING_ORDER_HIDDEN`; bounded by `post_cap` and `pub_cap`.
- `posting_answer_lines_offer_of_event`: one pass over `POSTS_CAP` (2,048) per call, each candidate offered to one page; `posting_order_page_offer` is a binary search bounded by `POSTING_ORDER_PAGE_MAX` (41, at most 6 steps).
- `posting_watch_collect_where` calls `posting_answer_lines_offer_of_event` once per page of at most 41 keys and stops on the first page with fewer keys than its room: 1 pass for 0 posts, 2 for 41, 3 for 100; each pass adds `POSTS_CAP` to `looked_at` and no page restarts an earlier scan.
- No search scans row text.

Covered by `posting_answer_lines_test` and the existing golden and parts tests in `../posting_view/tests`.
