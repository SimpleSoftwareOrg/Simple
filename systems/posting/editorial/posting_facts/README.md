# editorial.posting_facts

What the `posting` answers say about one post, one publication or one alert, for `systems/posting` subsystem `editorial`
(scope 1). `../posting_view` reads the tables, hands them over in one `posting_view_facts`, and keeps the answers themselves:
which rows, in which order, how many. This module does no I/O, reads no clock and emits nothing.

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
| `posting_facts_approve.c` | whether `approve` would take a post now, for the steps that name it |
| `posting_facts_books.c` | the `post_known_books` built from the facts, the check of a rule refusal, the typed number of a message, the next change and the name at the end of a row |
| `posting_facts_names.c` | channel name, event date and title at the end of a row |
| `posting_facts_failed.c` | posts that were not sent: the one line, the row, `show` and the step, and the step of a post a person sends by hand |
| `posting_facts_rows.c` | rows whose event has begun or is over and need nobody, rows with no step (a post again as it was when it went online, a deletion that needs nobody, `approval_lost` while the same post has the alert about its old message, a withdrawn post that a new text will correct in place), and whether a post can still be corrected |
| `posting_facts_lost.c` | reason and next step of an alert, also after a refused or lost edit or deletion, and the plan a post lost |
| `posting_facts_settle.c` | what comes before any other step while a send or a change is unclear: Simple still looks, until about when; or, for `approval_lost`, the `pub_id` of the alert to settle first; and the words of `unknown_gave_up` when the lost answer belongs to a send or a change |
| `posting_facts_leaving.c` | messages of withdrawn posts that are still online because the channel is off, stopped or wants a pause: the row of `waiting`, and whether a deletion goes by itself or needs a person |
| `posting_facts_online.c` | whether a post is online or its message is gone, and the text that was not sent |
| `posting_facts_online_alerts.c` | which alerts about a message that is online are shown, and when its text ends or is moot |
| `posting_facts_seen.c` | whether a message was seen online: by a look, by a person (who and when, after a look did not find it) or not yet; for one message and, in `waiting`, for all |
| `posting_facts_nowhere.c` | posts that are approved and have no destination, and posts whose approval ended because it went away: the row of `waiting`; posts that are out while only the destination changed: no row |
| `posting_facts_quiet.c` | planned posts whose day became quiet after they got their time, whether every day left is quiet, and where a post stands now |
| `posting_facts_held.c` | posts held by the weekly batch and the missing neighbour post |
| `posting_facts_held_back.c` | posts held back behind an older message or a refusal: their row, reason and step, in the words of `../held_words` |
| `posting_facts_need.c` | what a post needs from a person: the missing picture, the message that is gone, the step |
| `posting_facts_missed_words.c` | reason words for a post that missed its time |
| `posting_facts_kept.c` | the step for a text that waits for the old message: the same words for `alerts` and `waiting`; and the one row of a post that is being sent: wait, `approval_lost` is hidden until the answer |
| `posting_facts_stand.c` | the facts of a post for `../post_step`, the step of an alert that comes from its row, and whether an old message still has to go: that alert stays, whatever happens to the event. `held_back` keeps the words of `../held_words`, and its step is that of the row; `week_changed` takes the step from the row only when Simple cannot change the post |
| `posting_facts_wait_row.c` | one row of `waiting`, the proposed time in a row, and `posting_facts_list_step` (the one source for the action of the list) |
| `posting_facts_share.c` | shared helpers for `../posting_view` and `../posting_watch`: `posting_facts_all_present`, `posting_facts_proposal_of`, `posting_facts_is_near` |
| `posting_facts_state.c` | the state of a post in words and the note about an old version |
| `posting_facts_messages.c` | the fold |
| `posting_facts_glue.c` | descriptor `posting_facts_module` |

Each scan is bounded by the cap of its fixed table: `POSTING_ALERTS_CAP` for alerts, `PUBLICATIONS_CAP` (`publications_count`) for
publications. The kept step uses `publications_next_of` for one post; the seen and unseen rows and the person rows scan every publication,
at most `PUBLICATIONS_CAP` (4,096). The held quiet kind is one fixed `HELD_WORDS_ROWS` lookup.
Moved to `../post_known`: the questions the books alone answer (rows, held and stopped messages, failed sends, the message, alert rows).

A function belongs here when `posting_view_facts` is all it needs and `../post_known` cannot answer it from the books alone. One that needs the question, the reply or the scratch
belongs in `posting_view`; plain-value waiting-row formatting helpers live in `../posting_lines/src/posting_lines_wait.c` and
`../posting_answer_lines`.
Waiting-row labels (` reason=`, ` action=`, ` do=`, ` pub_id=`, ` proposed=`, ` channel=`) record spans via `posting_view_buf_part`
when the caller attaches `posting_parts` to `posting_view_buf`; other labels open `POSTING_PART_OTHER` and rows close with
`posting_lines_put_row_end`. `posting_facts_put_need_wait` records parts for `waiting`, and `posting_view_put_need` maps
`posting_view_labels` labels (` reason=`, `needs: `, ` do=`, `do: `, handling a leading `\n` before opening the next part)
to `POSTING_PART_REASON` / `POSTING_PART_DO` and closes before `labels->end` when non-empty. `posting_view_put_lost_plan`
and `posting_view_put_refused` open `POSTING_PART_OTHER` (and `POSTING_PART_DO` for `do: `) and end lines with
`posting_lines_put_row_end`. Every writer of `POSTING_PART_DO` calls `posting_view_buf_mark_step(buf, action)` with the step's action (never inspecting sentence words) so `posting_page` can withhold `can_approve` when any step's action is not `approve`. The answers are tested in `../posting_view/tests` (`posting_view_waiting_golden_test`,
`posting_view_waiting_parts_test`, `posting_view_show_golden_test`, `posting_view_show_parts_test`), the fold in `tests/`.
