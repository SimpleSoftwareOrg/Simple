# editorial.posting_ask

Handles the `posting` MCP tool family for `systems/posting` subsystem `editorial` (scope 1).
It checks caller class, role, approver rights, JSON arguments, hashes, cut fields, rules, and blob references,
then emits typed `editorial.*_wanted` requests, one `editorial.posting_answered` for `posting_view`, and one
metadata-only `editorial.posting_audited` entry per call.

Parts without state are in their own packages: the book of rights and audits in `../posting_rights`, hexadecimal ids and
picture names in `../posting_fields`, the arguments of every action in `../posting_request`,
reading and wording a time in `../posting_when`, the lines of `approve_period` in `../answer_words`, and the sentences of
`resolve` in `../resolve_words`, with its decisions and events in `../resolve_case` and the number a person names in `../resolve_number`,
what an edit takes over from the post in `../edit_fact`, and the answer and audit events in `../answer_fact`.

Tool family: `posting` (tools 0..8 in `editorial_posting_table.c`; tools 19, 20, 21 and 23 are `alerts`, `waiting_all`,
`clear` and `resolve`).

| Index | Tool | Action | Right required | Emits on accept |
|---:|---|---|---|---|
| 0 | `posting_waiting` | `waiting` | reader (1+) | `posting_answered`, `posting_audited` |
| 1 | `posting_show` | `show` | reader (1+) | `posting_answered`, `posting_audited` |
| 2 | `posting_edit` | `edit` | editor (2) | `post_stale` for a post that is online and approved, then `edit_wanted` (inline) or `posting_edit_blob` -> `edit_wanted`, `posting_answered`, `posting_audited` |
| 3 | `posting_approve` | `approve` | approver right | `approve_wanted`, `posting_answered`, `posting_audited` |
| 4 | `posting_approve_period` | `approve_period` | approver right | up to 64 `approve_wanted`, `posting_answered`, `posting_audited` |
| 5 | `posting_reject` | `reject` | editor (2) | `reject_wanted`, `posting_answered`, `posting_audited` |
| 6 | `posting_withdraw` | `withdraw` | editor (2) | `withdraw_wanted`, `pub_follow_op`, `pub_follow_alert` or `pub_follow_closed`, `posting_answered`, `posting_audited` |
| 7 | `posting_schedule` | `schedule` | editor (2) | `schedule_wanted`, `posting_answered`, `posting_audited` |
| 8 | `posting_where` | `where` | reader (1+) | `posting_answered`, `posting_audited` |
| 19 | `posting_alerts` | `alerts` | reader (1+) | `posting_answered`, `posting_audited` |
| 20 | `posting_waiting_all` | `waiting_all` | reader (1+) | `posting_answered`, `posting_audited` |
| 21 | `posting_clear` | `clear` | approver right | `desk_cleared`, `posting_answered`, `posting_audited` |
| 23 | `posting_resolve` | `resolve` | approver right | `pub_live_report`, `pub_due_wanted`, `pub_failed_report` or `pub_follow_closed`, `posting_answered`, `posting_audited` |

`unschedule` is not implemented because `editorial.schedule`, `editorial.posts`, and `docs/posting/records.md`
define no unschedule transition; use `withdraw` to stop a scheduled post or `schedule` to move its time.

## Access control (fail closed)

- Only `CALL_CALLER_PERSON` (1) with `person != 0` is admitted; service readers (2) and log mode (3) are refused.
- `editorial.posting_editor_set` sets `role` per person (`0` none, `1` reader, `2` editor; cap 128).
  Empty list means nobody may read or edit.
- `editorial.posting_approver_set` grants or revokes the separate approver right (`enabled` 0 or 1; cap 64).
  Empty list means nobody may approve. An editor without the approver right is refused on `approve`,
  `approve_period`, `clear`, and `resolve`.

## Text for `edit`

The caller gives exactly one of `text` and `text_blob`. Both together are refused with `35`, neither with `39`.
`images` works the same with both. `events` (the nights that a hand-written text names) needs inline `text`: a blob arrives later, and
the list would have to be judged a second time.

Inline `text` is a JSON string of 0..8,192 bytes of UTF-8 after decoding. Not a string is `35`, longer is `3`, invalid
UTF-8 (a lone surrogate escape included) is `47`. The call handler runs the post checks and emits `edit_wanted` with
the exact text as its tail; the answer carries the text's SHA-256 and size.

In both ways a tab is stored as a space and CR LF as a line break, and any other sign that nobody can see is refused with
`62` (`text_signs`). After such a change the answer carries, in place of the SHA-256, what changed and the text as stored; a
text too long for the 4,096 bytes of the answer is not cut: the words say to call `show`.

`text_blob` is `{"hash": "<64 hex>", "bytes": 0..8192}`. Because `ev_view_blob` only serves a hash present as 32 raw
bytes in the handler's payload, `call.asked` emits internal `editorial.posting_edit_blob` carrying the raw 32-byte
hash, and its handler reads and SHA-256 checks the blob bytes before emitting `editorial.edit_wanted`.

## Audit

Every completed call writes one `editorial.posting_audited` event (32 B): `post_id` (or zero for lists, period
approvals, and `where`), `call_conn`, `person`, `action`, `caller`, `outcome` (1 allowed, 2 refused, 3 not found,
4 invalid), and `reason`. `action` is the posting tool number, 21 for `clear`, 22 for an unknown tool number, and
23 for `resolve`.
Audit records written before `clear` with action 21 were unknown tools and stay read as `clear`. No post text,
note, or argument text is ever written to the audit record.

## Text is data

Post text and event text are never parsed as commands and never select an action, post, or channel.
Arguments are strict JSON objects with closed key lists; IDs and hashes require lowercase hexadecimal digits.

## Refusal reason codes and plain sentences

`posting_view_reason_text` maps every code below to one plain sentence (`1..7` come from `posts_reason_text`,
`8..29` from `publications_reason_text` offset by `+7`).

| Code | Source | Sentence |
|---:|---|---|
| 0 | ok | `` |
| 1 | `posts` `FULL` | `posts list is full` |
| 2 | `posts` `BAD_CHANNEL` | `channel must be between 1 and 16` |
| 3 | `posts` `TOO_LONG` | `text exceeds 8192 bytes` |
| 4 | `posts` `TOO_MANY_IMAGES` | `too many images (max 4)` |
| 5 | `posts` `CUT_FIELD` | `source event has a cut field and cannot be approved` |
| 6 | `posts` `BAD_TRANSITION` | `transition is not allowed for the current post state`; `approve` of a stale post names `edit`; `edit` of a post that is not online but approved, or online and not changeable, names the way to a new text (`editorial/correct_words`); `approve`, `reject` and `withdraw` of a post that somebody else has settled say what became of it |
| 7 | `posts` `BAD_RULE` | `request violates an editorial rule` |
| 8 | `publications` `PUB_REASON_BAD_ARG` | `invalid publication request` |
| 9 | `publications` `PUB_REASON_BAD_ACTOR` | `actor is not allowed to perform this transition` |
| 10 | `publications` `PUB_REASON_WORKER_FORBIDDEN` | `a worker cannot move a publication to due or waits for a person` |
| 11 | `publications` `PUB_REASON_BAD_TRANSITION` | `transition is not allowed from the current publication state` |
| 12 | `publications` `PUB_REASON_UNKNOWN_LOCKED` | `an unknown publication moves only by read-back, escalation, or a person` |
| 13 | `publications` `PUB_REASON_LIVE_TERMINAL` | `a live publication cannot leave the live state` |
| 14 | `publications` `PUB_REASON_NOT_RETRYABLE` | `a non-retryable failed publication cannot be retried by the system` |
| 15 | `publications` `PUB_REASON_NOT_CONFIRMED` | `the system can update a live publication only when confirmed` |
| 16 | `publications` `PUB_REASON_MANUAL_MODE` | `a manual channel publication cannot enter in-flight` |
| 17 | `publications` `PUB_REASON_NOT_MANUAL` | `only a manual channel publication moves directly from due to waits for a person` |
| 18 | `publications` `PUB_REASON_BAD_CHANNEL` | `channel is outside 1 to 16` |
| 19 | `publications` `PUB_REASON_CHANNEL_MISMATCH` | `channel does not match the stored publication` |
| 20 | `publications` `PUB_REASON_BAD_KEY` | `publication id does not match post, revision, and channel` |
| 21 | `publications` `PUB_REASON_NOT_FOUND` | `publication does not exist` |
| 22 | `publications` `PUB_REASON_FULL` | `publications list is full` |
| 23 | `publications` `PUB_REASON_BAD_FIELD` | `field value is outside catalog bounds` |
| 24 | `publications` `PUB_REASON_TOO_LONG` | `text tail exceeds catalog limit` |
| 25 | `publications` `PUB_REASON_DUPLICATE` | `publication already exists for this post revision and channel` |
| 26 | `publications` `PUB_REASON_BAD_MODE` | `publication mode is outside 1 to 3` |
| 27 | `publications` `PUB_REASON_BAD_ATTEMPT` | `attempt count is outside catalog bounds` |
| 28 | `publications` `PUB_REASON_BAD_POST` | `post id is empty` |
| 29 | `publications` `PUB_REASON_BAD_REVISION` | `post revision must be at least 1` |
| 30 | `POSTING_REASON_CALLER_CLASS` | `Refused: only an active person may use the posting tool.` |
| 31 | `POSTING_REASON_ROLE_DENIED` | `Refused: you do not have permission for this posting action.` |
| 32 | `POSTING_REASON_NOT_APPROVER` | `Refused: only a person with the approver right may approve posts.` |
| 33 | `POSTING_REASON_UNKNOWN_TOOL` | `Refused: this tool is not in the version of the server that runs now.` |
| 34 | `POSTING_REASON_UNAVAILABLE` | `Failed: the posting tool is not available; nothing was changed.` |
| 35 | `POSTING_REASON_BAD_ARGS` | `Refused: invalid argument.` |
| 36 | `POSTING_REASON_POST_NOT_FOUND` | `Not found: no post with that id.` |
| 37 | `POSTING_REASON_EVENT_NOT_FOUND` | `Not found: no posts for that event.` |
| 38 | `POSTING_REASON_STALE_HASH` | `Refused: content hash does not match the current text, somebody may have changed it. Call show, read it, and approve with the hash it gives.` |
| 39 | `POSTING_REASON_NO_TEXT` | `Refused: the text is missing or empty. Call edit again with text set to the whole text of the post.` |
| 40 | `POSTING_REASON_BAD_BLOB` | `Refused: invalid blob reference.` |
| 41 | `POSTING_REASON_BLOB_MISSING` | `Refused: text blob is not available or size does not match.` |
| 42 | `POSTING_REASON_BLOB_MISMATCH` | `Refused: text blob hash does not match.` |
| 43 | `POSTING_REASON_BAD_PERIOD` | `Refused: invalid period; give start and end UTC seconds with end not before start.` |
| 44 | `POSTING_REASON_TOO_MANY_PAIRS` | `Refused: at most 64 posts may be approved per call.` |
| 45 | `POSTING_REASON_RESTRICTED_TERM` | `Refused: post text contains a restricted term.` |
| 46 | `POSTING_REASON_FORBIDDEN_PRICE` | `Refused: post text contains a forbidden price.` |
| 47 | `POSTING_REASON_INVALID_UTF8` | `Refused: post text is not valid UTF-8.` |
| 48 | `POSTING_REASON_BLIND_APPROVAL` (not returned) | `Refused: every post in the period must be listed with its current content hash.` |
| 49 | `POSTING_REASON_OUT_OF_PERIOD` | `Refused: post event start is outside the requested period.` |
| 50 | `POSTING_REASON_DESK_UNTYPEABLE` | `Refused: desk cannot type this post.` (with count and first field name) |
| 51 | `POSTING_REASON_DESK_TOO_LONG` | `Refused: desk field object exceeds 8192 bytes.` |
| 52 | `POSTING_REASON_TIME_REFUSED` | `Refused: the post cannot go out at this time.` (the tail names the cause) |
| 53 | `POSTING_REASON_TOO_FEW_PICTURES` | `Refused: the post has fewer pictures than its channel needs.` (with both numbers) |
| 54 | `POSTING_REASON_APPROVAL_REFUSED` | `approve`, `schedule`: the event or the button is not what it was; the tail is the sentence of `editorial/approval_words` |
| 55 | `POSTING_REASON_DRAFT_BEHIND` | `approve`, `approve_period`: the event or a setting changed after the draft was written and the next tick writes it anew (`drafting_is_behind`) |
| 56 | `POSTING_REASON_UNCLEAR` | `edit`: the answer to an earlier send, to a change or to a deletion was lost; the tail names `resolve` and the `pub_id`, or `withdraw` |
| 57 | `POSTING_REASON_PLACE_CHANGED` | `Refused: the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show and approve with the new content_hash.` (after it the old place, if the hash proves it, the new one, and whether the words changed too) |
| 58 | `POSTING_REASON_RULE_CHANGED` | `Refused: the rule for this channel has changed since you looked. Call show, read it, and approve with the new content_hash.` |
| 59 | `POSTING_REASON_DAY_CHANGED` | `approve`: the post would leave on another day than its sheet said; the tail names both |
| 60 | `POSTING_REASON_NO_TIME_LATER` | `approve_period`: `Refused: no free time for this post after the day you saw.` |
| 61 | `POSTING_REASON_SOONER` | `approve_period`: `Refused: this post would now go out on an earlier day than its sheet said. Call show, read it, and approve with the new content_hash.` |
| 62 | `POSTING_REASON_UNSEEN_SIGN` | `edit`, `compose`: the text has a sign that nobody can see (`text_signs`); the words name the line, the characters before it and the kind of sign |

Code `48` is not returned by any tool. `approve_period` approves only listed pairs whose hashes still match; drafts in
the period that were not listed are never approved and are counted in `revision`.

`approve` of a post that lost its approval by a changed setting emits `edit_wanted` with the same text and pictures as the next
revision, then `approve_wanted` for that revision. One call does this for one post, so `approve_period` refuses it with `54`.

`approve` refuses a draft whose event is cancelled, removed, hidden, over or moved, unless an older revision is live: then the
approval is for the edit of that post, and `schedule` refuses to send it. `edit` writes the new revision for the event's present start.

When `posting.content` holds no row for a post that is online, `edit`, `approve` and `withdraw` refuse with `54` and the true reason
(`posting_ask_refuse_out_of_reach`): without the row nothing says where the message is, so an edit would go out as a second post.

## A post whose answer was lost (`resolve`)

`src/posting_ask_resolve.c` settles a publication in `waits_person` with the reason of a lost answer. Without `outcome` it
only says how to check. It emits a request that `publications` checks once more, so of two calls the first counts:

- `online`: `pub_live_report` by the person, with the number of the message. The number is taken from `message`, else from the end of
  `url`, and for a change from the message that was changed. A number that another live post of the channel has is refused.
  When the channel has another destination now than the one the message went to, the post is noted as online without a
  number: Simple never changes or deletes a message there, and the answer says to do it by hand.
- `send_again`: `pub_due_wanted` with the first `due_utc`. Refused for a change, a desk run, a withdrawn post, a newer text, an approval
  that does not hold, too few pictures, a time past the missed limit, after the event's start, and without a known time.
- `not_online`: `pub_failed_report` by the person. It raises no alert.

A change that the channel refused (`pub_follow_change_refused`) is `failed`, not unclear. While its revision is the approved one,
`online` says that the person corrected the message by hand: `pub_live_report` by the person makes the approved revision the one
online, the alert closes, a later change of the event is followed as usual, and nothing is sent. `send_again` and `not_online` are
refused, and without `outcome` both ways are named: correct it by hand, or `withdraw`. An approved change of a message whose number a
person typed is such a refused change from the start: no call goes out. For such a message `online` also takes another number, because the
first one may have been mistyped: it is read in the place of the known message (`../resolve_number`), and refused when a live
message of another post has it (the answer names that post). The number stays typed, so Simple neither changes nor deletes that message.

It also settles a live post whose number is not known, on a channel that can edit or delete: `online` with the number (Simple
then neither changes nor deletes the message: an approved new text is put there by hand), or, while a new text waits, `not_online` after the person deleted the message by hand
(`pub_follow_closed`; then `approve` and `schedule` make a new post, and until that an `approval_lost` alert stays open). The
answer says that this counts on the person's word.
When the system finds that old message after all and a newer one is out too, the same call settles it: `not_online` closes the old
one, everything else only says what to do. `send_again` is refused: the old message may be online.

A publication in `unknown` on an API channel is still being looked at and is refused until a person is needed.

`edit` of a post that is online makes a draft until the event is over: `src/posting_ask_on.c` emits `post_stale` (reason 6, a person
edits it, with the `seq` of the call) before `edit_wanted`, so the approval ends in the log before the new text comes.

A withdrawn post whose message has a typed number refuses `edit` (`src/posting_ask_edit.c`) until the second `withdraw` says that the
message was deleted by hand: a new text would go out as a second post.

`src/posting_ask_unclear.c` holds `edit` back while an answer is lost: to a send, to a change while the post waits for a person, and to
a deletion of a message that still counts as live (`pub_follow_open_loss`), until `withdraw` has closed it. A post with a newer text
online is not held back. `withdraw` closes such a deletion in the same call for a draft, a stale and a rejected post; for a rejected
post it also closes a message that was left to a person. `../../system/tests/posting_way_out_system_test.c` walks through the states of
a post and of its publication: each has an action that is accepted, and each action that `alerts` or `waiting` names is accepted.

## What approving does

`posting_ask_after_approve` is the only place that decides it. It goes through every gate of `approve` (a lost correction, a draft that is
behind, cut fields, text rules, too few pictures, what the desk can type) and asks the functions that send later: `week_batch_outlook_of`,
`schedule_choice_make` and `pub_follow_next_change`, with the publish switch and the stops from `../posting_alerts`. The answer is an
`approval_words_will`: the kind, the reason, and what it waits for. `show` prints it, `approve` and `approve_period` act on it, and the
`content_hash` holds it, so a new reason is in all three by itself. The time is passed in. It is in no event and in no stored hash.
`approve` refuses a post that would leave on another day than its sheet said. `approve_period` checks each pair as `approve` does, except the
day: `week_batch_take_turns` gives the posts of one call their times, the earlier wanted time first and then the order listed. A post may get a later
day than its sheet said, never an earlier one: refused with `61`, or with `60` when no time is left. The approvals leave in that order, so the week's batch plans what the answer says.
`../../system/tests/posting_sheet_kinds_system_test.c` compares two sheets
line by line for every kind of event that `show` and `approve` read, and counts the calls that leave.

## Limits

- Approvers: 64; editors/readers: 128; audit ring: 64 (metadata only; `audit_total` saturates at `UINT32_MAX`).
- `approve_period`: at most 64 `(post_id, content_hash)` pairs per call; no duplicate `post_id`s. It approves each
  listed draft whose hash still matches and refuses each other listed pair with its reason (`49` when outside the
  period). Drafts in the period not listed in `items` are counted in `revision` (`unlisted_in_period`), never approved,
  and the call still answers OK when a listed pair is approved or no pairs are listed.
- `edit`: text, inline or as a blob, 0..8,192 bytes; optional `images` 0..4 variant names (1..32 bytes of `[a-z0-9-]`); optional `events` 0..8
  event ids: `named_nights` judges them, and a list that differs from the kept one is one `editorial.post_names_set` before the edit.
- `reject`: optional `reason_code` 1..4 (default 1); optional `note` 0..512 bytes. A draft may be rejected, and an
  approved text that is held back beside an older post or whose change was given up with nothing sent (`posting_out_may_drop_text`). Then
  only that text is given up: the older post stays, no call goes out, and the approval before counts again as what should be online, for
  judging only. Any other state is refused with reason `6`.
- `withdraw`: optional `reason_code` 1..4 (default 1); optional `note` 0..512 bytes. Draft, stale, approved, and
  scheduled posts emit `withdraw_wanted`; so does a rejected one while a message of it is online, may be online or is being sent
  (the rejected text was a correction). A message that arrives after that is deleted, or `alerts` asks a person to do it. Otherwise a
  rejected post is refused with reason `6` when no message of it is left to a person.
  A message whose deletion the channel refused gets `pub_follow_op` `DELETE` once more (`src/posting_ask_settle.c`; `pub_follow_step_of` decides). For a withdrawn
  or rejected post that happens once.
  When the route names another place since then, nothing is asked, also when the deletion still waits: `pub_follow_alert` reason
  `PLACE_MOVED`. The same for a number that a person typed (reason `PERSON`), and for a queued deletion of a channel that can no longer
  delete (reason `CANNOT_DELETE`); the answer names the link or the number of the message.
  A deletion that still runs is not asked again; the answer says to wait.
  **`withdraw` never closes a message.** As long as Simple cannot prove that it is gone, it counts as online, no new text of the post goes
  out, and one alert stays open until `resolve` with `not_online`, or until the channel itself proves it. A further `withdraw` that can do
  nothing is refused with reason `6`: its answer says that the message may still be online, to look, to delete it by hand, and names the
  `resolve` call with its `pub_id`. A withdrawn post without a message that may be online is refused with reason `6` as well.
  When a new text waits that was never handed over and Simple can neither change nor delete the message (its number not typed by hand), `resolve` `not_online` closes it without a `withdraw` before it,
  and the new text stays. For any other message that counts as online the answer names `withdraw`.
- `clear`: `site_id` (alias `site`) 1..65535 and `stop_reason` (alias `reason`) 1..11; emits one
  `editorial.desk_cleared` with the caller person, site id, and reason, and answers
  `Cleared stop site_id=<n> reason=<n>` with `revision` site id and `count` reason. The published schema names
  `site_id` and `stop_reason`.
- `approve` and `approve_period`: for a post routed to a desk-mode channel (`mode == 3`), check the field object via
  `publications_check_desk_post` (`posting_desk_json_build`). Untypeable posts are refused with reason `50`, the count
  in `revision` (clamped in `count`), and the static first field name in `tail`; oversized objects return reason `51`.
  `approve_period` appends `<count> <field>` on refused lines for code `50`. API channels are unaffected. Audit entries
  store the reason code only, never post text.
- `approve`, `approve_period` and every form of `schedule` refuse a post with fewer pictures than its channel
  descriptor's `image_min` with reason `53`. The tail says both numbers in words; a refused `approve_period` line carries
  them as `<pictures> <least>`. A channel without a descriptor has no minimum.
- `schedule` takes `post_id` and at most one of `at` and `due_utc`; the due time comes from `schedule/schedule_choice.h`:
  - `post_id` alone: the time of the channel's rhythm (`rules_schedule_post`), with the call's own time as "now"; a post
    that waits for the weekly batch (`week_batch_outlook_of`) stays held: no `schedule_wanted`, and the answer has outcome
    ok, `period_from_utc` 0 and the batch's latest time in `period_to_utc`;
  - `at` `"YYYY-MM-DD HH:MM"`: that local time of the venue;
  - `at` `"now"`: the call's own time;
  - `due_utc`: that UTC second, unchecked against quiet days and the daily limit. A time after the event's start is refused with
    reason `52` and the sentence of `at`; a post without an event has no such limit. A time that passed longer
    ago than the missed limit is refused with reason `52`, because the post would never go out, and with reason `6` when the
    schedule already handed the post over.
  The first three are refused with reason `52` and a sentence that names the cause and the nearest time that works. They
  are also refused with reason `6` when the schedule already handed the post over; a post that missed its
  time is planned again. `at` together with
  `due_utc` is refused with reason `35`. An accepted answer carries the planned time in words in the tail.
- State size: `posting_ask_state` is 3,616 bytes.

## Tests

- `tests/posting_ask_access_test.c`, `tests/posting_ask_actions_test.c`: public access and tool flow tests.
- `tests/posting_ask_audit_kit.c`: shared audit bench helpers and reason sentence table.
- `tests/posting_ask_audit_access_test.c`: access refusals for every tool.
- `tests/posting_ask_audit_read_args_test.c`: waiting, show, where, alerts and waiting_all argument refusals.
- `tests/posting_ask_audit_edit_args_test.c`: edit argument, blob and image refusals.
- `tests/posting_ask_audit_inline_test.c`: inline edit text: sizes, exact bytes, refusals and audit.
- `tests/posting_ask_audit_write_args_test.c`: approve, approve_period, reject, withdraw and schedule argument
  refusals.
- `tests/posting_ask_schedule_test.c`, `tests/posting_ask_pictures_test.c`: the forms of `schedule`, late approval and the
  least number of pictures.
- `tests/posting_ask_audit_clear_args_test.c`: clear argument and alias refusals.
- `tests/posting_ask_audit_state_test.c`: stored state, rule, cut, period and finding tests.
- `tests/posting_ask_audit_fold_test.c`: stored access and audit fold refusals.
- `tests/posting_ask_audit_direct_test.c`: unavailable and defensive handler refusals.
- `tests/posting_ask_audit_audit_test.c`: accepted and refused audit records and README reason sentences.
- `tests/posting_ask_fuzz.c`, `tests/posting_ask_audit_fuzz.c`: raw and structured input fuzz target.
