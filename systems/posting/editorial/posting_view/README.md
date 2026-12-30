# editorial.posting_view

Pure view module for the `posting` MCP tool family in `systems/posting` subsystem `editorial` (scope 1).
It holds no state, performs no I/O, reads no clock, and renders every `editorial.posting_answered` into one
`call.reply` using `lib/view/rows`.

| Part | Content |
|---|---|
| module name | `editorial.posting_view`; descriptor `posting_view_module` |
| handles | `editorial.posting_answered` (96 B fixed + up to 4,096 B tail) except when `posting_reply_pages_is_watch_answer` is true (accepted `alerts` and `where`, handled by `../posting_watch`) |
| emits | `call.reply` (most 1), `io.blob_part` (most 1), `io.blob_close` (most 1) |
| reads | `editorial.posts`, `editorial.publications`, `editorial.drafting`, `editorial.posting_alerts`,
  `editorial.pub_marks`, `posting.content`, `editorial.rules`, `editorial.week_batch`, `editorial.pub_follow`,
  `editorial.posting_view_messages`, `editorial.setup_owners`, `editorial.schedule` |
| folds | nothing; `editorial.posting_view_messages` belongs to `../posting_facts` |
| state | none |

## Names on rows

The words and rows that need only the read tables are in `../posting_facts`; this module keeps the answers, their order and paging.
The reply buffer and the picture lines are in `../posting_lines`, the words that need no state in `../answer_words`. Every `waiting`, `where` and `alerts` row that has a post ends with ` channel=<name> date=<YYYY-MM-DD HH:MM> title=<event name>`.
`title` is last because it may hold spaces. Fields that were there before keep their place.

- The channel name is the one in `editorial.drafting`. An unknown channel name leaves `channel=` out.
- A row that already has `channel=<n>` (publication attention and channel alerts) gets `channel_name=<name>` instead.
- The date is the event start as `posting.content` has it, else the start stored with the post. It is local time by the
  `editorial.rules` zone rule. Without a zone rule it is UTC and ends in `Z`.
- The title is the event name in `posting.content`. Without the calendar event it is `(event removed)` for a post
  withdrawn because its event was removed or cancelled, `(written by a person)` for a person's post, and
  `(event not known)` otherwise. An event without a name is `(no name)`.
- Control bytes in names become spaces.

## The same rows without an answer

`posting_view_visit_waiting` and `posting_view_visit_show` (`posting_view_visit.h`) gather the rows of `waiting` and `show` from the read tables and hand them to a
function of the caller; nothing is sent. The list begins behind the row `after`, or at the first row if that row is not in the list any more. The answers of this module go the same way, so both show the same. What the caller gets lives only
until its function returns: it points into the scratch. The room for a post is the memory of one `posting_view_scratch`. The time is the whole second in `facts->now_utc`.

## The question before a yes

`posting_view_question_of` (`posting_view_question.h`) is the one door for a caller outside posting that asks a person before an approval. It takes the 32 signs of a post, finds it, builds the sheet of `show` and hands out the sheet's rows, the text, the hash (bytes and signs, empty when the sheet has none), the channel's number and words, whether it can be approved and whether it was read whole. `false` means no such post, or signs in a wrong form. `rows`, `text` and `shown_hex` point into the scratch of the caller and live until its next use; `channel` may point into the answer itself, so a copy of the answer keeps reading the first one.

A sheet is read whole when it did not overflow and no part but the prices and the day is unread (`posting_view_question_is_whole`). `posting_view_question_hex` writes bytes as signs, two for each, without an end byte.

## The reads of the posts pages

`posting_view_sheets.h`, for the pages of the club and for nothing else; no tool of Claude calls it.

- `posting_view_collect_list`: up to `rows` rows of the waiting list, of the posts that go out by themselves, or of those that were not sent, behind the row `item`. If that number is unknown, broken or the last one, the list
  begins anew and `gone` says so. `before` is the number of rows above.
- On the waiting list of the club (`POSTING_VIEW_LIST_WAITING`), `NOT_SURE` and `NEEDS_HELP` rows stand before all others, then taken-back posts still online (`POSTING_PAGE_ROW_LEFT`), then the remaining waiting rows, each group in its existing order. Claude's `waiting` tool uses `order_waiting` and stays unchanged.
- `posting_view_count_waiting` (`posting_view_visit.h`): the number of rows of the waiting list for one viewer, without building a row or a page; `false` when a needed fact, the viewer or its content is missing, and `count` stays untouched. The right to read is the caller's, as for `posting_view_collect_list`. The list choice, order, merging of doubles and left posts go through the same `posting_view_prepare_waiting_list` as `posting_view_visit_waiting`.
- `posting_view_collect_post`: one post. An unknown or broken number gives no bytes and is no error.
- A post is planned when its state is scheduled, it is in no waiting group, and its publication is not on its way yet. Next first.
- A post was not sent when its current text is approved or scheduled, the publication of that text failed, neither is in a waiting group, and the event is
  ahead. That is so after a person says with `resolve` that a post is not online, or when the channel refuses a correction of a post that was scheduled once
  more. The row says why, and the step for Claude.
- No post is in two of these lists. In none: withdrawn, rejected, online, being sent, an approved correction on its way, and every post whose event has begun.
  `posting_lists_test` in `systems/posting/system` holds this over stories of real events.
- Both answer false only when the page has no room or the call is wrong. The cells are those of `posting_sheets`; the rights are the caller's business.

Cost: a page of `posting_view_visit_waiting` (and `posting_view_collect_list`) uses `posting_order_page_init` and
`posting_order_page_offer`, called by `../posting_pick`, in `posting_view_order`'s scratch buffers (`page_keys`, `first_keys`) so a page without `after`
or with an unknown `after` takes 1 pass over `POSTS_CAP + PUBLICATIONS_CAP` (6,144 places), and a page with a known
`after` (including the last item wrap) takes 2 passes (12,288 places). Every pass is bounded by `POSTS_CAP + PUBLICATIONS_CAP`
and counted in `looked_at`. Numeric `offset` in `render_waiting_page` and `collect_waiting_rows` skips in batches of up to
`POSTING_ORDER_PAGE_MAX` (41) keys per pass. `posting_view_sheets_cost_test` checks both exact `looked_at` counts.
`posting_view_page_cost_test` counts the instructions of the first page beside 1,000 posts online: at most 20 million with ten waiting posts, 40
million with twenty. It needs a release build and the counter of the machine; without them it says that the limit was not checked.
Deduplication of waiting rows by post (`posting_page_dedup_list` in `../posting_page/src/posting_page_dedup.c`) uses an 8,192-slot open-addressed table inside `scratch->list_buf`
(`POSTS_CAP + PUBLICATIONS_CAP < 8192`), probing at most 8,192 slots per row (1 probe when rows share a post).
What the page of the waiting list knows of every post stands in `scratch->list_buf` after that table; `../posting_left` fills it. A sending or a deletion in doubt, or one under way,
can stand on a draft: the rows that read "Not sure" or need help stand on top by this word. The posts that were taken back and are still online are rows of the list like all others,
looked at in the same pass (2,048 more places in `looked_at` when there is one). `posting_view_top_test` holds the order.

`posting_view_count_waiting` builds no proposal, no row and no page, but it makes the same choice as the list, and that has a price: about 0.8 M instructions for an empty book, 1.7 M with
140 drafts, and about half a million more for each post that was ever sent, because each of them is judged anew. It is not a read for a page that is drawn all the time.

## Small answers and blob references

- `show`: prints `post`, `event`, `channel`, `lang`, `revision`, `state`, `content_hash`, `unseen` (only when the text holds signs nobody can see), `button` (the address
  behind the button, or `none` with the cause), why the post cannot go out if so, `text_blob: <64-hex sha256>
  bytes=<len>`, `place`, `starts` and `ends`, image variant names, one `image:` line per picture, cut fields with reasons and publications (the newest 16, then `more_publications=` with the number of older ones), then the post's text
  as the last part of the answer. The text starts on the line after `text:` and nothing follows it, so a line in it
  that looks like a field is part of the text. Line feeds stay; any other byte below 0x20 and 0x7F becomes a space;
  all other bytes are as stored. An empty text prints `text: none`. When `text_bytes > 0` it also emits
  `io.blob_part` and `io.blob_close` for the text. The text is at most 8,192 bytes; a stored length above that
  prints as empty. The answer has its own buffer of `POSTING_VIEW_SHOW_MAX` (24,576 bytes).
  `posting_view_show_sheet` renders the same sheet bytes into a caller `posting_view_buf` without emitting events, recording
  `POSTING_PART_STATE`, `POSTING_PART_REASON`, `POSTING_PART_DO`, `POSTING_PART_PROPOSED`, `POSTING_PART_AFTER`,
  `POSTING_PART_HASH`, `POSTING_PART_BUTTON`, `POSTING_PART_PLACE`, `POSTING_PART_WRITTEN` and `POSTING_PART_ONLINE`
  (with every other label opening `POSTING_PART_OTHER` and line breaks outside the part spans) when `buf->parts` is set.
  All part lookups are O(1) over fixed arrays; no search scans the rendered text or user-typed fields.
  Covered by `posting_view_show_golden_test`, `posting_view_show_golden_more_test`, `posting_view_show_parts_test`,
  `posting_view_show_parts_more_test` and `posting_view_show_approve_test`.
  `where`, `waiting`, `alerts` and `waiting_all` never print post text.
  `title:`, `date:` and `channel_name:` come before `text_blob:`. A line `image: <variant> <https address>` is printed
  for each picture as `posting.content` resolves it (event picture of that variant, under the set image base), else
  `image: <variant> (no address)`.
  A post that a person edited and that went stale because the event, the form or the time zone changed also prints `kept:` with
  the facts of the event that changed since that text and the choices of the person; `online:` says that a live post stays. When the start
  moved, `edited_text_new_time` is the edited text with the new time and date (see `text_time`); `new_text` is the text Simple
  would write today. Each of their lines starts with `| `, so it cannot pass for a line of the answer. A text that does not fit
  beside the edited one is named as too long. `waiting` names `show` as the action of such a post, and `waiting_all` counts
  them as `edited_texts_kept`, or under `pictures_missing` or `plans_lost` when that is so too.
- `waiting`: ordered by event (see "Long lists"), then oldest first, across `draft` and `stale` posts plus `failed`, `unknown`, and `waits_person` publications,
  each with its resolving action (`approve`, `edit`, `show`, `resolve`, `manual_posted`,
  `complete_challenge`, `refresh_auth`, `fix_desk_content`). An approved post held by the weekly batch rule also
  appears as `pub <pub_id> post=<post_id> ... state=held action=<step> post_id=<missing> do=... reason=held for the week's batch: N of M
  approved`. The step is the one of the post it waits for, never of the approved post itself; when it is not `approve`, `do` leads to that post's own row; `held_batches` in `waiting_all` names the same post. Publications waiting with `EDITORIAL_WAIT_DESK_CONTENT` (5) also print `reason=desk_content` and the
  metadata-only note (counts and field name).
  A `due` or `in_flight` API publication of a stopped channel prints `state=waiting, the channel is stopped: <reason>
  action=switch_set channel=<n>`; `show` and `where` use the same words, and `never sent, the post was withdrawn or
  changed` when its post no longer wants it. The stop is read from the open `channel_halted` or `refresh_failed` alert.
  A `due` publication of a channel that is switched off prints `state=waits, the channel is switched off` the same way. When the channel is
  disabled the row reads `state=waits, the channel is disabled action=channel_set channel=<n>`. A planned post in a pause reads
  `state=waits, the channel asked for a pause`, or `the bot takes no call for this channel now` when its call has started and not left;
  both with `action=none`. A call that has started is looked at again when the bot takes calls again: past the missed limit, or with the channel
  disabled or switched off by then, it does not leave, and its row says so. Every row names the delay up to which the post still goes
  out (the missed limit). Past that limit, or when the event has begun, it promises nothing more: `action=withdraw post_id=<hex>`. A correction or
  a deletion whose call has started and not left has no row.
  A planned post whose day became quiet after it got its time has a row with `reason=its day became a quiet day after its time was set`
  and `action=withdraw post_id=<hex>`; it does not go out on that day, but it may be scheduled for a day that is not quiet.
  A post that was due already does not go out either. While it waits for another reason, its row says `do=today became a quiet day, ...` with `action=withdraw`, and `alerts` counts it as a post that does not go out;
  when its turn comes it ends as `failed`, with a `post_failed` alert.
  The message of a withdrawn post that Simple cannot delete now, because the channel is disabled, off, stopped or wants a pause, has its row too:
  `state=the message is still online, its deletion waits: <why> action=resolve pub_id=<hex> do=...`, or `action=none` during a pause. A
  correction during a pause reads `state=waits, the channel asked for a pause`. `alerts` has the same deletion as `kind=pub_attention`, unless
  another alert already names the message. Both rows are computed (`posting_view_alerts_more.c`): they end by themselves, and no staff notice goes out for them.
  A scheduled post with an open `post_missed` alert prints `state=missed, planned for <time>, not sent: <reason>` with
  `action=schedule` in `waiting` and the same state in `show`; `where` prints `post_state=missed`. A failed publication does
  not wait when its post missed its time, was planned again, changed or was withdrawn: the post's own row says what to do.
  From the start of the event on, the row says `action=none do=the event has begun, nothing to do`.
  While the answer to a send of the post is outstanding, nothing says so: `show` and `where` have
  `look whether this post is online and call resolve`, or, while Simple looks by itself, `nothing yet: Simple is still looking
  whether the post is online`. The alert `approval_lost` then points to the alert that asks for the answer, as before the start.
  From the same moment its drafts, stale, held and unplanned posts are in none of the lists. Once the event is over, its missed and refused posts leave too
  (`../posting_facts/src/posting_facts_rows.c`
  decides for rows and counts alike). `show` then has the line `do: the event is over, nothing to do` and `where` ends the states with
  `do=...`. `unknown`, `in_flight` and `waits_person` publications stay, because something may have left or a person began.
  In `show` and `where` a failed API publication with a stored refusal prints `state=failed, <the words>`; an `alerts` row of
  a stopped channel names the post that stopped it with `post_id=<hex>`.
  The post's state in `show` and `where` (`src/posting_view_state.c`): an approved or scheduled post whose revision has a
  publication shows that publication's state, or `gone, the message is no longer on the channel`; a withdrawn post shows
  `, the message is still on the channel` while a live publication of it has neither a follow mark nor a gone mark (when a person typed its
  number: `, as far as Simple knows the message is still on the channel`, the look whether that number is this post, and the steps; a
  gone mark only says that the typed number was not found, and the state says so for a live and for a withdrawn post), and
  `, it is not known whether the message is still on the channel` when the answer to its deletion was lost. The
  publication rows of `show` print `state=withdrawn` and `follow=<status>` like `where`.
  A publication whose answer was lost has `action=resolve` in its row of `show`, as in `waiting` and `alerts`.
  Until it is settled, every row and group of that post names `resolve` with the `pub_id` in place of `edit`, `approve` or `schedule`.
  Long lists are paged; see "Long lists".
  When `rows_looked(conn)` is true, `waiting` answers with `posting_columns_waiting_table` data rows (no `io.blob_part`,
  no `io.blob_close`, no header lines before rows, `limit` ignored, at most 40 rows from `offset`, remainder reported
  via `rows_rest`). It chooses items once using `posting_view_note_waiting`, ranks and `posting_order_consider`, calls
  `posting_view_fill_wait_row` once per row per pass (`rows_prepare` / `rows_fill_asked`) to extract `REASON`, `DO` and
  `PROPOSED` via `posting_parts`, and builds cells via `../posting_page`. A post gets a yes (`can_approve` 1) only when the real `approve` accepts it and every action advised in `step`, the list, `refused:`, or `online:` is `approve` (or `edit` when the writer marked `"approve this new text"`). Only `posting.show` decides and carries `can_approve`. `posting.waiting` only says what waits, using `"Needs a look"` instead of `"Needs a yes"`.
  `can_approve` calls `posting_view_after_approve`, `approval_words_sheet_hash` and `approval_words_sheet_why` (for drafts and posts with `approve_again != 0`).
  `posting.show` and `posting.waiting` read the same `pub_marks_pub_word_kind` / `pub_marks_gone_word_kind` verdicts as
  the text answers (a place whose message a look did not find is `gone` or `not_sure` too, although the line of the place
  in the text says `state=live` and only the line `state:` above it says it), and ask `posting_alerts_stop_of` / `posting_stops_pause_left_s` / `publications_channel_of` directly
  for the channel even when the post has no publication yet. Pure helpers moved unchanged from this module live in
  `../posting_lines/src/posting_lines_moved.c`, `../posting_page/src/posting_page_moved.c` and
  `../posting_answer_lines`. Undrafted-route formatting and soon-draft counting live in `../drafting/src/drafting_undrafted.c`
  (`drafting_put_undrafted`, `drafting_count_soon`); single-publication questions and the publication state word live in
  `../pub_marks/src/pub_marks_pub.c` (`pub_marks_books`, `pub_marks_pub_word`).
- `where`: lists channels, post states, publication states, and live addresses for one event, sorted by channel,
  language, and `post_id`. A live publication whose channel cannot be asked per `posting.content` prints
  `watch=unwatched (channel cannot be asked)`. `show` and `where` print `confirmed=` only for a channel that Simple can look at
  (`../posting_facts`); a live one with `confirmed=0` says `note=in review by Google, not yet seen online`
  or `note=not yet seen online, look there`. One that a look did not find and a person saw says who said so and when. A live publication with an `editorial.pub_marks` gone mark prints
  `gone=1 gone_utc=<seconds>` (`not_found=1 not_found_utc=<seconds>` when a person typed its number) and keeps its address.
  A publication with a `pub_follow` mark prints
  `state=withdrawn` or `superseded=1`, and a non-marked publication with a follow action prints `follow=<status>`
  (`edit_pending`, `edit_in_flight`, `edit_applied`, `edit_failed`, `edit_unknown`, `delete_pending`,
  `delete_in_flight`, `delete_applied`, `delete_failed`, `delete_unknown`, `withdrawn`, `manual_remove`).
  In `waiting` a `failed` publication that Simple did not send, or that was refused, prints `reason=<plain words>`.
  A `waits_person` publication prints `waits for a person`
  with `reason=<plain words>` and, when an open desk stop covers its post, `site=<site id>` using the stop's
  reason; a `failed` publication with an open desk stop prints the same wait line. An approved post held by the
  weekly batch rule prints `state=held reason=held for the week's batch: N of M approved`. More than 16 rows or
  4,096 bytes moves to `list_blob` (max 512 rows / 65,480 bytes), so the answer stays small with every table full.
  A route that matches the event and can give it no draft prints `ch=<n> lang=<xx> post=none, no draft: <reason>`: the
  venue's time zone is not set, or the name and date do not fit the text limit.
- `edit`: when it replaces a text a person wrote that is not online, the answer gives that text back whole, with its writer and, while it
  is still a draft, when it was written (`src/posting_view_written.c`). It reads the version before the new one: `answered` is handled
  before the new draft is folded. `show` names the writer of a waiting text in the line `written:`.
- What a post needs from a person comes from `../need_words` (`../posting_facts/src/posting_facts_need.c`), and the proposed time of a draft from
  `posting_view_plan_for`, which asks the functions behind `approve` and `schedule`. A correction that changes a live post has no proposed time.
- `alerts`: two or more drafts of a channel that are not near share one `drafts_wait` line; a near or single draft keeps its own row.
  Open alerts ordered by event (see "Long lists"), then newest first, with kind, subject, severity, plain reason words, first and last UTC seconds,
  count, and resolving action with its argument by name. A `desk_stopped` row prints `site=<n> event=<32 hex>` and
  `action=clear site_id=<n> reason=<n>`. Publication-attention rows include `channel=<n>` and, when the post is
  present, `event=<32 hex>`, and `address=<url>` when the publication has a public address; without one, an alert of a refused or left
  deletion or edit has `message=<number>`, without the chat it belongs to. When the
  event of a live post changed, the row names the start that is online and the new one, says that the old text is still online, and
  ends with `do=<the step that helps>` (`../live_words`): never a deletion where the channel can edit.
  Week batch alerts append `week=<YYYY-MM-DD> left_out=N total=M`, a `post_missed` row
  `planned=<date and time>`. Posts that were not sent because their channel was switched off have one line per channel,
  `alert kind=posts_not_sent channel=<n> severity=info count=<n>`, for 7 days after the last of them. A post that a person put online after that is counted no more. While such a channel is
  still switched off or disabled, `alert kind=posts_held channel=<n> severity=info count=<n>` counts the posts it holds that are too late by now. An `approval_lost` row gives the reason in words, the same `planned=`, `, the time has passed` once it
  has, and the action that is next for the post (`edit`, `approve` or `schedule`). A `post_failed` row gives the refusal in words,
  `planned=` and the next action (`withdraw`, then change and approve again). While it is open, `show` has the lines
  `not sent, it was planned for <time>: <words>` and `do: <next step>` with the same words. Paging uses
  `offset`/`limit` (1..16); long lists are paged (see "Long lists"), never including post or message text.
- `waiting` and `waiting_all` begin with `drafts_soon count=<n> action=none` while the next ticks still write drafts for a setting
  (`drafting_look_ahead`). Those drafts keep their state until then, so no row shows `stale` and vanishes a moment later.
- `waiting` and `waiting_all` then say `not_seen_online count=<n> in_review_by_google=<n> action=none` while live posts of a channel that
  Simple can look at have not been seen online yet. It asks nothing of a person; `alerts` has a `not_seen` row when it takes too long.
  After it comes one `seen_by_person` line for each message that a look did not find and a person saw (`../posting_facts`).
- `waiting_all`: one small inline answer. `posting_view_note_waiting` gives each row of `waiting` one of 20 groups, and both
  answers read that note, so the counts add up to the total of `waiting`: `pictures_missing`, `drafts`, `edited_texts_kept`, `stale`, `held_batches`, `publications_wait`,
  `unknown`, `manual_packs`, `posts_stopped`, `no_time`, `posts_missed`, `plans_lost`, `posts_failed`, `posts_not_sent`, `event_begun`, `no_destination`,
  `changes_paused`, `channels_disabled`, `held_back` and `quiet_days`; the last three have a line only when something waits there. `desk_runs` and
  `channels_halted` count alerts, not posts.
  Each group gives count, age of the oldest item, and resolving action (`desk_runs` uses
  `clear site_id=<n> reason=<n>`). For an active seeded owner (the posting setup owner rule), a `messages` group
  follows with `waiting_count` and age from the last `mail.waiting_for_posting` and action `inbox_waiting`; for any other
  caller the line is absent, not zero. Up to 16 open desk stops follow as `needs_person`
  lines with site, plain reason, `since_utc`, event id, `action=clear site_id=<n> reason=<n>`, and one plain action
  sentence, then `needs_person_more=<n>` when more are open. The `drafts` line names `approve`, or `edit` when its first draft has no text yet; `others_to_approve=<n>` or `others_to_edit=<n>` then
  counts the drafts of the group that need the other step. `drafts_later` follows the groups when published events
  wait for the planning window; it needs nobody. It never emits a blob whatever the counts are.
- `clear`: `Cleared stop site_id=<n> reason=<n>`.
- `approve_period`: shows `approved`, `refused`, and `unlisted_in_period` counts plus per-post results with plain
  refusal sentences; more than 16 pairs moves the per-post lines to `list_blob`.
- Control bytes (`< 0x20` or `0x7F`) in displayed strings (language, variant names, live addresses) become spaces.

## Rows that a person still needs

`../posting_facts/src/posting_facts_rows.c` decides it, and rows and counts ask the same functions.
- `posting_rows_ahead`: the event has not begun.
- `posting_rows_closed`: nothing of the post left, and the event has begun (a draft, a stale or an approved post) or is over (a missed
  post, a failed publication, or a due one past the limit). An unknown, running, live or waiting publication is never closed. The draft of a
  post that is online (`posting_facts_is_online`) stays open until the event is over, because its approval changes the message in place.
- `posting_rows_alert_shown`: hides alerts of an event that is over, and shows one record per channel for posts that were not
  sent because the channel was switched off. `posting_rows_put_not_sent` writes that line. When the event is over, alerts about the text
  online go too (`posting_facts_text_ends`); alerts about a message that should be deleted stay.
- `posting_facts_unsent_text`: the words for a correction that was not sent because the event is over.
- `posting_rows_too_late`: the text a person approved last was never sent, and the event has begun. Its row stays until the event is over.
- `posting_rows_no_step`: the words in place of a step once the event has begun.

It is a rule on the read side and not an event: replay stays as it was, old logs get it too, no clock tick has to ask for it, and an
event that is moved to a later day brings its rows back.

## Limits

- Inline row cap: `POSTING_VIEW_INLINE_MAX` (16).
- Inline reply buffer: `POSTING_VIEW_REPLY_MAX` (4,096 bytes).
- `waiting_all` is written in the buffer of `show` (`POSTING_VIEW_SHOW_MAX`, 24,576 bytes): every group and 16 needs always fit.
- A blob or an inline answer never ends in a cut row.

## Long lists

`waiting` and `alerts` always answer with the rows from `offset` that fit: at most `limit` (16) rows and 4,096 bytes.
When rows are left, the answer also has a `list_blob` line (up to 512 rows / 65,480 bytes from `offset`) under the
header, and ends with `more=<n> offset=<next>`. Asking with that offset gives the next rows; over an unchanged state no
row is lost or shown twice. An offset past the end answers `no rows at offset=<n>; the list has <total>`.

Order of `waiting` (posts held for the week's batch included) and `alerts`: events that have not ended, nearest start first; then rows without an event date; then
ended events, latest start first. "Now" is the time of the request's record. The end is the one `posting.content` holds
for the event; when it holds none, the start stands for the end.

When an event ends between two pages, its rows move to the ended group and the rows that were behind them move up: the
next page can skip as many rows as moved, and show a moved row a second time. Asking again from offset 0 shows all.

`where` and `approve_period` take no offset. Above 16 rows or 4,096 bytes they still answer with the `list_blob` line
alone.
- `show` reply buffer: `POSTING_VIEW_SHOW_MAX` (24,576 bytes).
- Blob row cap: `POSTING_VIEW_BLOB_ROWS_MAX` (512 rows) and `POSTING_VIEW_LIST_CAP` (65,480 bytes).
- Reason codes: `0..53` (`1..7` call `posts_reason_text`, `8..29` call `publications_reason_text`, `30..53` own
  plain sentences documented in `posting_ask/README.md`). Single `approve` and `approve_period` refusals for code `50`
  include the untypeable character count and first field name, never post text. A refusal with any other code and a tail
  prints the tail: `posting_ask` writes the whole sentence there (`schedule` times, missing pictures); without a tail the
  table's sentence is used. An accepted `schedule` prints the tail's words above its `Scheduled post`
  line. With the weekly batch on, `approve` and each approved line of `approve_period` end with what happens next (held with
  counts and latest time, planned time, or no free time), and `schedule` says that a post stays held or leaves the batch
  (`src/posting_view_week.c`). Code `6` on `approve` of a stale post is answered with `Refused: this draft is stale; use edit to make a new revision, then approve that one.`
- `mail.waiting_for_posting` fields: `waiting_count` above 1024 or `replies_pending_count` above 256 is ignored and the
  previous summary stays; `oldest_age_s` is 0 when the count is 0, when the oldest time is `INT64_MIN`, or when it is
  later than the answer's time.

## Posts that are online

`posting_view_note_waiting` asks `../posting_sent` first. A post or publication that is finished there is `POSTING_VIEW_GROUP_NONE`; every other one is judged by `posting_view_group_of_post` or `posting_view_group_of_pub`.
