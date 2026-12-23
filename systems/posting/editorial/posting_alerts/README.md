# editorial.posting_alerts

Pure state module for the `posting` system's own list of open alerts in subsystem `editorial` (scope 1).
It folds the alert-raising and alert-closing entries of `editorial`, `channels`, and `assist` into one bounded
table, one record per `(kind, subject)`, and serves the `alerts` and `waiting_all` views. A desk stop is keyed
by its encoded `(site_id, reason)` subject, not by a desk job id, so one open alert covers every job for that site
and reason until a person clears it. It holds no writable data, does no I/O, reads no clock, allocates nothing, and
calls no other module.

The subsystem is `editorial` because `posting_ask` and `posting_view` live there and read this selector directly.
Every folded entry of `channels` and `assist` is external, so the composition root binds them on fold-only slots
with no route; no internal entry of another subsystem is folded.

## Why posting keeps its own list

The shared `notify.list` holds 2,048 notifications ever and cannot be reused. Arithmetic for one year:
- 3 events a week is 156 events a year; 6 channels and 2 languages give 12 posts per event, 1,872 posts a year.
- A 30-day planning window holds about 13 events, so at worst 156 draft alerts are open at once.
- At a 10% failure rate, 187 publication alerts occur a year; with 30% unresolved at once that is about 56 open.
- The other open items at once are bounded by 16 channels, 64 manual packs, and 64 desk jobs: about 32 channel
  alerts and 128 manual or desk alerts. The worst open total is about 372.
- The chosen cap is `POSTING_ALERTS_CAP = 512`, leaving about 140 records of margin. `waiting_all` never lists
  items and stays within the small-answer size whatever the counts are. Inbox messages belong to another system
  and are not in it.

## Alert kinds, severities, raising and closing

Severities are `1` informational (`info`) and `2` needing a person (`person`). A full table drops the oldest alert
of the lowest severity first and increments `dropped`; a `person` alert is never dropped while an `info` alert
exists.

| Kind | Value | Severity | Subject | Raised by | Closed by |
|---|---:|---|---|---|---|
| `draft_wait` | 1 | person | post id | `E.post_drafted` | `E.post_approved`, `E.post_stale`, `E.post_rejected`, `E.post_withdrawn` |
| `pub_wait` | 2 | person | publication id | `E.pub_waits_person` | `E.pub_live`, `E.pub_failed`, `E.pub_due`, `E.post_withdrawn`, `E.pub_follow_closed` (the message is gone) |
| `unknown_gave_up` | 3 | person | publication id | `C.alert` 4 | `E.pub_failed`, `E.pub_waits_person`, `E.post_withdrawn`, `E.pub_follow_closed` |
| `channel_halted` | 4 | person | channel id | `C.alert` 1, 2, 3 | `C.switch_set` on, `C.ended` 9 |
| `refresh_failed` | 5 | person | channel id | `C.ended` op 5 result 6 | `C.ended` 9, `C.switch_set` on |
| `post_gone` | 6 | person | publication id | `C.alert` 5 | `E.pub_live`, `E.pub_failed`, `E.post_withdrawn`, `E.pub_follow_closed` 1 (a newer version took its place) |
| `rejected_after` | 7 | person | publication id | `C.alert` 6 | `E.pub_live`, `E.pub_failed`, `E.post_withdrawn` |
| `manual_pack` | 8 | person | publication id | `A.manual_alerted` | `A.manual_link_recorded`,`A.manual_closed`,`E.pub_live`,`E.pub_failed`,`E.post_withdrawn` |
| `desk_job` | 9 | info | desk job id | `A.job_opened` | `A.job_reported`, `A.lease_expired` |
| `desk_stopped` | 10 | person | `(site_id, reason)` encoded | `A.job_reported` result 4, reason 1..11 | `E.desk_cleared` for that site and reason |
| `pub_attention` | 11 | person | publication id | `E.pub_attention_needed`, `E.pub_follow_alert`, `C.story_refused` |
  `E.pub_live` (only `C.story_refused`), `E.pub_failed`, `E.post_withdrawn`, `E.pub_follow_closed` |
| `week_batch_incomplete` | 12 | person | week and channel | `E.week_batch_released` with `left_out > 0` | none (stays until reviewed) |
| `post_missed` | 13 | person; info when the channel was switched off | post id | `E.post_missed` | `E.post_scheduled`, `E.pub_due`, `E.post_approved`, `E.post_stale`, `E.post_rejected`, `E.post_withdrawn` |
| `approval_lost` | 14 | person | post id | `E.post_stale` of a planned post; with reason 7 (event hidden or completed) of any approved post | `E.post_scheduled`, `E.post_approved` when it had no planned time, `E.post_rejected`, `E.post_withdrawn`, `E.pub_live` (the post turned out to be online) |
| `post_failed` | 15 | person | post id | `E.pub_failed` of a planned post, not when a person reported it | `E.post_scheduled`, `E.pub_due`, `E.pub_live`, `E.post_missed`, `E.post_stale` (then `approval_lost`), `E.post_rejected`, `E.post_withdrawn` |
| `look_failed` | 16 | person | channel id | `C.alert` 7, not while `channel_halted` or `refresh_failed` of the channel is open | `C.confirmed` on the channel, `C.switch_set` on |
| `not_seen` | 17 | person | publication id | `C.alert` 8 | `C.confirmed` of the publication, `C.alert` 5 or 6 (the stronger row takes its place), `E.pub_failed`, `E.post_withdrawn` |
| `staff_bot` | 18 | person | fixed | `C.notice_ended` with `stopped` 1: the messages into the staff group switched themselves off | `E.notices_set` |

`E.`, `C.`, and `A.` stand for the `editorial.`, `channels.`, and `assist.` catalogs. `on` means `enabled = 1`;
`C.ended` values are the `channels.ended.result` codes. `C.story_refused` reasons 1 and 2 raise `pub_attention`
reasons 7 ("story has no image") and 8 ("story has many images") with the publication link's `post_id` when known.
Follow alert reasons 1..6 keep the existing "old post remains live" texts in the one attention reason table: they are raised only
when Simple could not change or delete the message. The reasons of `E.pub_attention_needed` have numbers of their own, because 1 to
8 are taken: 5 (the button's address changed) is 9, and its row ends with the old and the new address; 1 (the event changed) is 10,
2 (removed) 11, 3 (cancelled) 12, 4 (hidden) 13. Entries already in the log read the same way. These records keep
the start the online text was written for in `due_utc`, also when the event changes again. `posting_view` writes the step (`../live_words`).

Follow alert reason 10 (a look found a message that may be this post) is 17. It closes when a person gives the number with `resolve`, and with
`E.pub_follow_closed`; reason 3 there (it is not this post) opens no `approval_lost` for a post that did not change, because the answer of
`resolve` has said what to do.

A look that finds a message sends `E.pub_live` once more. It answers whether the message is online and nothing else, so it closes a
`pub_wait`, but not an alert about a message that has to be changed or removed, nor a lost deletion
(`posting_alerts_stays_while_online`). When an edit replaced the message, `E.pub_follow_closed` closes the alert of the old one.
`E.pub_follow_closed` 4 (the text still fits) closes only a `pub_attention` about a changed event.
`E.pub_failed` closes it too: a live publication never fails, and a refused edit has a publication of its own, so this entry only ever
means that nothing is online. When a person says that a message without a number was deleted by hand, `E.pub_follow_closed` closes
`draft_wait` and opens `approval_lost`: the waiting text is not online anywhere until it is approved and scheduled. When a new text
replaced the live one, the same entry closes `approval_lost`: the plan is settled, because the text is online.

A `post_missed` record keeps the planned time (`due_utc`) and the limit at that moment (`E.missed_limit_set`, 21,600 s when
unset). Its reason is what held at the last second the post could still go (`posting_missed_last`), the first that is true:
3 the channel was switched off, 4 the channel had stopped after a failure, 1 Simple started (`started`) later than that second;
else 2, only late. `../../shared/posting_stops` keeps the switches and halts of each channel, so a key, a restart and a
switch-on after that second change nothing. `posting_alerts_put_reason` writes it in words (`../missed_words`). With reason 3
the severity is `info`, because a person switched the channel off. `posting_alerts_switched_off` answers from the last `C.switch_set` of a
channel; a channel that was never switched on is off.

An `approval_lost` record keeps the planned time (`due_utc`) and the reason of `E.post_stale`. The plans are in
`../posting_plans`, one row per post, folded here. A post that was approved but not planned opens none, except with reason 7. While one is open, a new
draft of the post opens no `draft_wait`, and an approval does not close it: only a new time does. A post of the week's batch had no time
(`due_utc` 0), so there the new approval closes it. `posting_view` writes its
words (`../lost_words`), because they need the post and the clock.

A `post_failed` record keeps the planned time (`due_utc`) and the channel. While a `post_missed` alert of the post is open it is
not raised, because that one says more. A new draft of the post opens no `draft_wait` while it is open. A refused edit of a
live message has no plan and stays with `pub_attention`. `posting_view` writes its words (`../failed_words`).

A later `C.confirmed` (present again) keeps a gone publication's `editorial.pub_marks` mark and its `post_gone` alert
open until a person acts.
A channel subject is 16 bytes with the channel number in byte 0 and zeros after. A desk-stop subject is 16 bytes
with the 16-bit `site_id` little-endian in bytes `0..1`, the stop reason in byte `2`, and zeros after. The site of a
stop is folded from `assist.desk_site_set` per channel, defaulting to the channel number when unset. A repeat of the
same cause updates `last_us` and increments `count` (saturating at `UINT32_MAX`); it never adds a second record.
Closing a desk stop records the clearing `person` on the inactive record. An alert carries no post text and no
message text. `E.channel_set` closes no channel alert, because it does not start a stopped channel.

`posting_alerts_ends_with_event` names the kinds that mean nothing once the event is over: 1, 13, 14 and 15. Which rows a person
sees is decided when they read (`../posting_facts/src/posting_facts_rows.c`), not by an event, so a moved event brings its rows back. A record of such a
kind is finished when its event started more than 7 days ago (`POSTING_ALERT_FINISHED_S`, start from `../posting_plans`). A full
table gives up the oldest finished record first and does not count it in `dropped`.

Posts that were not sent because the channel was switched off (`posting_alerts_not_sent`) are read as one line for each channel:
`posting_alerts_in_line` says whether a record belongs to it (7 days, `POSTING_ALERT_NOT_SENT_S`), and
`posting_alerts_leads_line` picks the one record that stands for the line.

## Actions and reasons

`refresh_failed` says which key is wrong and its `do=...` says what to put in place; both come from `shared/posting_renew`. It is
the only alert of a refused refresh: `channel_halted` without a post stays away while it is open.
An `alerts` row prints the step before the action as `do=...`: for `channel_halted` from `shared/posting_halt`, which chooses
the words by the alert's reason and the platform's HTTP status, for example `put the key in place, then switch the channel on
again`; for the other kinds from `posting_alerts_advice`. For a refused key it adds what to do when one post stops the
channel each time: withdraw it, or change it.

`alerts` lists open alerts newest first (`last_us`, then kind, then subject), with paging (`offset`, `limit` 1..16),
the inline cap of 16 rows or 4,096 bytes, and a blob of up to 512 rows. Each row gives kind, subject, severity,
reason in plain words, first and last UTC seconds, count, and the resolving action with its argument by name:
`approve post_id=...`, `edit post_id=...`, `manual_posted pub_id=...`, `resolve pub_id=...`,
`complete_challenge pub_id=...`, `refresh_auth pub_id=...`, `fix_desk_content pub_id=...`, `review pub_id=...`,
`schedule post_id=...`, `switch_set channel=...`, `refresh_auth channel=...`, `withdraw post_id=...`, `desk_claim job_id=...`, or
`clear site_id=... reason=...`. A `desk_stopped` row also prints `site=...` and the event id of its post.
`withdraw post_id=...` is also the action of `unknown_gave_up`, a deletion whose answer was lost. While the lost
answer belongs to a send or a change, `../posting_facts` gives this row other words: nothing yet, and `resolve` a minute later.
A withdrawal does not close a `pub_wait` alert whose reason is a lost answer: the message may still be online, so it stays until a person settles it.
A `week_batch_incomplete` row appends `week=<YYYY-MM-DD> left_out=N total=M`.

`waiting_all` is one small answer with ten groups: drafts to approve, publications waiting for a person, unknown
outcomes, manual packs, desk runs that need a person, channels halted, held batches, posts that missed their time, planned posts that
lost their approval, and planned posts that were refused. Each group gives its count, the age in
seconds of the oldest item, and the resolving action with its argument. Up to 16 open desk stops are then listed per
site as `needs_person site=... reason=... since_utc=... event=... action=clear site_id=... reason=... do=<sentence>`,
followed by `needs_person_more=N` when more are open. It always stays inline and never emits a blob.

## Limits and failure cases

- Alert records: 512 (`POSTING_ALERTS_CAP`); a full table drops the oldest finished record, else the oldest lowest-severity alert, which it counts.
- Publication and job link ring: 1,024 entries (`POSTING_ALERTS_LINKS`); the oldest link is overwritten.
- Record size: 88 bytes; link size: 56 bytes; state size: 235,336 bytes: the alerts and links, the 16-entry channel-to-site
  map, 2,048 plans of 64 bytes, then the stops of 16 channels (1,792 bytes).
  A record keeps `site_id` at 58, `person` at 60, `week_day` at 64, `left_out` at 68, `total` at 70 and
  `due_utc` at 72.
- Invalid stored fields (wrong length, zero subject, channel outside 1..16, reason or result outside range,
  site id zero or outside 1..65535, non-zero reserved byte) are ignored and increment `unapplied`.
- Unknown event kinds are ignored and increment `unapplied`.

## A new kind

1. Its number in `../alert_words/alert_words.h` and one row in `KINDS`.
2. One file `src/posting_alerts_<kind>.c` with the fold that raises it.
3. If the event is new here: one thunk and one row in `src/posting_alerts_glue.c`.

## Files

| File | Content |
|---|---|
| `posting_alerts.h` | the module descriptor and the public fold; includes the headers of the three helpers below |
| `../alert_book` | records, state, raise, close, link, drop policy, counts, readers |
| `src/posting_alerts_glue.c` | selector and fold table, slot list |
| `../alert_words` | one row per kind: name, reason, action, severity, what closes it, advice |
| `../alert_lines` | the times and the action of one alert as text, into a `posting_lines` buffer |
| `src/posting_alerts_on.c` | the public fold for tests, over the table of the glue |
| `src/posting_alerts_fold_editorial.c` | folds of posts and publications |
| `src/posting_alerts_attention.c` | a live post that needs attention |
| `src/posting_alerts_plan.c` | a planned post that lost its approval or was refused |
| `src/posting_alerts_week.c` | a weekly batch that went out incomplete, and its row text |
| `src/posting_alerts_missed.c` | posts that missed their time, the start of Simple, the limit |
| `src/posting_alerts_fold_channels.c` | channel event folds |
| `src/posting_alerts_fold_assist.c` | manual and desk job folds |
| `src/posting_alerts_staff.c` | the staff bot that switched itself off |
| `src/posting_alerts_site.c` | desk site map and clear fold |
| `tests/posting_alerts_raise_test.c` | layout, every raising event, repeat, invalid stored event |
| `tests/posting_alerts_missed_test.c` | posts that missed their time: reasons, limit, closing, switches |
| `tests/posting_alerts_stopped_test.c` | why a post missed its time: switch, halt, key, restart; a full table of finished drafts |
| `tests/posting_alerts_lost_test.c` | planned posts that lost their approval: opening, closing, a burst of 512 |
| `tests/posting_alerts_look_test.c` | live posts that could not be looked at: one row per channel, closing |
| `tests/posting_alerts_failed_test.c` | planned posts that were refused: opening, closing, a burst of 64 |
| `tests/posting_alerts_week_test.c` | weekly batch incomplete alert values, counts and repeats |
| `tests/posting_alerts_close_test.c` | every closing event of every kind |
| `tests/posting_alerts_capacity_test.c` | full table, severity drop order, dropped count, repeat on full table |
| `tests/posting_alerts_replay_test.c` | replay equality and old-log folding |
| `tests/posting_alerts_fuzz.c` | fuzz target over the fold |
