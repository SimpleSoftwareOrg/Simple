# editorial.posting_facts

What the `posting` answers say about one post, one publication or one alert, for `systems/posting` subsystem `editorial`
(scope 1). Base post and publication facts live in `../posting_post_facts` (exported by `posting_facts.h`).
This module does no I/O, reads no clock and emits nothing.

| Part | Content |
|---|---|
| module name | `editorial.posting_facts`; descriptor `posting_facts_module` |
| handles, emits, reads | nothing |
| folds | `mail.waiting_for_posting` (posting foreign entry) into `editorial.posting_view_messages` |
| state | `posting_facts_state` (16 B): last `mail.waiting_for_posting`; zero before the first summary |

A summary with `waiting_count` above 1024 or `replies_pending_count` above 256 is ignored; the previous one stays.
The selector keeps the name it had while it belonged to `posting_view`.

| File in `src/` | Content |
|---|---|
| `posting_facts_failed.c` | posts that were not sent, refused alert lookup, `failed_too_long`, `hand_step`, side note, and `put_not_changed` |
| `posting_facts_held.c` | posts held by the weekly batch and the missing neighbour post |
| `posting_facts_held_back.c` | posts held back behind an older message or rule refusal |
| `posting_facts_kept.c` | the step for a text that waits for the old message, deletion step, and `posting_facts_first` |
| `posting_facts_lost.c` | reason and next step of an alert, also after a refused or lost edit or deletion, and the plan a post lost |
| `posting_facts_missed_words.c` | reason words for a missed alert and `posting_view_append_missed` |
| `posting_facts_need.c` | what a post needs from a person: the missing picture, the message that is gone, the step |
| `posting_facts_nowhere.c` | posts that are approved and have no destination, and posts whose approval ended because it went away |
| `posting_facts_online_alerts.c` | alert-visibility checks for online messages, event news, moot alerts, and `posting_rows_alert_shown` |
| `posting_facts_settle.c` | what comes before any other step while a send or a change is unclear |
| `posting_facts_stand.c` | the facts of a post for `../post_step`, the step of an alert that comes from its row, and moved-place draft steps |
| `posting_facts_wait_row.c` | one row of `waiting`, the proposed time in a row, and `posting_facts_list_step` |
| `posting_facts_messages.c` | the fold |
| `posting_facts_glue.c` | descriptor `posting_facts_module` |

Each scan is bounded by its fixed table cap: `POSTING_ALERTS_CAP` in `posting_facts_stand.c`, `posting_facts_online_alerts.c`, and `posting_facts_held_back.c`, and `publications_count` (`PUBLICATIONS_CAP`) in `posting_facts_kept.c`.
