# posting.editorial catalog

The catalog of the `editorial` subsystem of `systems/posting` (system 7, scope 1, kinds from 4096).
It has 76 entries and lists the `clock`, `call`, `declare`, and `io` libraries.
Entries 0..15 are the original fact entries, unchanged in index, name, and bytes.
Entries 16..38 are external request, report, rule-setting, and missed-window entries.
Entries 39..40 are internal handoff entries inside `editorial` so `posts` checks post state before `schedule` and
`publications` act, keeping the module dependency graph acyclic.
Entries 41..42 are `clock.tick` and `clock.wake` from `lib/mod/clock/catalog`.
Entries 43..44 are `editorial.planning_window_set` and `editorial.pub_attention_needed` appended for `drafting`.
Entries 45..46 are `editorial.route_ids_set` and `editorial.image_base_set` appended for the shared content handoff.
Entries 47..56 declare the `call`, `declare`, and `io` library entries plus the `posting` tool access, audit, answer,
Entries 57..60 append `editorial.setup_audited` (external), `editorial.setup_show_wanted` (internal) for
`posting_setup`, `io.blob_stored`, and `editorial.desk_cleared` (external) for person-cleared desk stops.
Entries 61..62 append `editorial.rule_week_batch_set` (external) and `editorial.week_batch_released` (internal) for
`week_batch` and `week_rule_setup`. Entries 63..65 append `editorial.pub_follow_op`, `editorial.pub_follow_alert`, and
`editorial.pub_follow_closed` for `pub_follow` live-post follow actions, alerts, and closed marks.
Entry 66 appends `editorial.route_story_set` (external) for the owner route story setting and the
`posting_content`/`drafting` folds.
Entries 67..69 append `editorial.route_form_set`, `editorial.image_form_set` and `editorial.post_images_set` (all
external) for the form of a route's posts, a channel's picture prefix and the pictures of composed posts. `posts` and
`posting_content` fold `editorial.post_images_set`; no module folds the other two yet.
Entries 70..72 append `editorial.notices_set`, `editorial.notice_wanted` (both external) and `editorial.notices_told`
(internal) for `notices`, the messages that tell people about open alerts.
Entry 73 appends `editorial.channel_account` (external): whether a channel works with its test account (1) or its live account (2).
A channel without the entry works with its live account.
Entry 74 appends `editorial.switch_agreed` (external): a channel may be switched on, for the call and the person of
`channels.switch_asked`. `count` and `code` name the list that was agreed to; `count` 0 means that nothing would go out by itself.

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md) and
[docs/posting/channels.md](../../../../docs/posting/channels.md).

## Entries

| Index | Kind | Entry | Border | Fixed (B) | Tail (max B) | Head + max (B) |
|---:|---:|---|---|---:|---:|---:|
| 0 | 4096 | `editorial.post_drafted` | external | 224 | text 8,192 | 8,448 |
| 1 | 4097 | `editorial.post_stale` | external | 32 | none | 64 |
| 2 | 4098 | `editorial.post_approved` | external | 56 | none | 88 |
| 3 | 4099 | `editorial.post_scheduled` | external | 32 | none | 64 |
| 4 | 4100 | `editorial.post_rejected` | external | 32 | text 512 | 576 |
| 5 | 4101 | `editorial.post_withdrawn` | external | 32 | text 512 | 576 |
| 6 | 4102 | `editorial.pub_due` | external | 48 | none | 80 |
| 7 | 4103 | `editorial.pub_in_flight` | external | 40 | none | 72 |
| 8 | 4104 | `editorial.pub_live` | external | 40 | text 640 | 712 |
| 9 | 4105 | `editorial.pub_failed` | external | 32 | text 512 | 576 |
| 10 | 4106 | `editorial.pub_unknown` | external | 40 | none | 72 |
| 11 | 4107 | `editorial.pub_waits_person` | external | 32 | text 512 | 576 |
| 12 | 4108 | `editorial.channel_set` | external | 8 | text 32 | 72 |
| 13 | 4109 | `editorial.route_set` | external | 16 | none | 48 |
| 14 | 4110 | `editorial.channel_desc` | external | 72 | text 32 | 136 |
| 15 | 4111 | `editorial.rejected` | external | 24 | none | 56 |
| 16 | 4112 | `editorial.draft_wanted` | external | 232 | text 8,192 | 8,456 |
| 17 | 4113 | `editorial.edit_wanted` | external | 232 | text 8,192 | 8,456 |
| 18 | 4114 | `editorial.approve_wanted` | external | 64 | none | 96 |
| 19 | 4115 | `editorial.reject_wanted` | external | 32 | text 512 | 576 |
| 20 | 4116 | `editorial.withdraw_wanted` | external | 32 | text 512 | 576 |
| 21 | 4117 | `editorial.stale_wanted` | external | 32 | none | 64 |
| 22 | 4118 | `editorial.schedule_wanted` | external | 32 | none | 64 |
| 23 | 4119 | `editorial.pub_due_wanted` | external | 56 | none | 88 |
| 24 | 4120 | `editorial.pub_flight_report` | external | 48 | none | 80 |
| 25 | 4121 | `editorial.pub_live_report` | external | 40 | text 640 | 712 |
| 26 | 4122 | `editorial.pub_failed_report` | external | 32 | text 512 | 576 |
| 27 | 4123 | `editorial.pub_unknown_report` | external | 40 | none | 72 |
| 28 | 4124 | `editorial.pub_wait_report` | external | 32 | text 512 | 576 |
| 29 | 4125 | `editorial.rule_zone_set` | external | 16 | none | 48 |
| 30 | 4126 | `editorial.rule_cadence_set` | external | 16 | none | 48 |
| 31 | 4127 | `editorial.rule_quiet_date_set` | external | 4 | none | 36 |
| 32 | 4128 | `editorial.rule_quiet_date_removed` | external | 4 | none | 36 |
| 33 | 4129 | `editorial.rule_term_added` | external | 8 | text 64 | 104 |
| 34 | 4130 | `editorial.rule_term_removed` | external | 8 | text 64 | 104 |
| 35 | 4131 | `editorial.rule_slot_set` | external | 32 | none | 64 |
| 36 | 4132 | `editorial.rule_slot_removed` | external | 24 | none | 56 |
| 37 | 4133 | `editorial.post_missed` | external | 32 | none | 64 |
| 38 | 4134 | `editorial.missed_limit_set` | external | 8 | none | 40 |
| 39 | 4135 | `editorial.schedule_checked` | internal | 32 | none | 64 |
| 40 | 4136 | `editorial.pub_due_checked` | internal | 56 | none | 88 |
| 41 | 4137 | `clock.tick` | external | 16 | none | 64 |
| 42 | 4138 | `clock.wake` | external | 8 | none | 56 |
| 43 | 4139 | `editorial.planning_window_set` | external | 8 | none | 40 |
| 44 | 4140 | `editorial.pub_attention_needed` | external | 40 | none | 72 |
| 45 | 4141 | `editorial.route_ids_set` | external | 16 | text 256 | 304 |
| 46 | 4142 | `editorial.image_base_set` | external | 8 | text 256 | 296 |
| 47 | 4143 | `call.asked` | external | 32 | text 65,472 | 65,536 |
| 48 | 4144 | `call.reply` | external | 16 | text 65,488 | 65,536 |
| 49 | 4145 | `declare.row` | external | 48 | text 32,768 | 32,848 |
| 50 | 4146 | `io.blob_part` | external | 24 | text 65,480 | 65,536 |
| 51 | 4147 | `io.blob_close` | external | 32 | none | 64 |
| 52 | 4148 | `editorial.posting_approver_set` | external | 8 | none | 40 |
| 53 | 4149 | `editorial.posting_editor_set` | external | 8 | none | 40 |
| 54 | 4150 | `editorial.posting_audited` | external | 32 | none | 64 |
| 55 | 4151 | `editorial.posting_answered` | internal | 96 | text 4,096 | 4,224 |
| 56 | 4152 | `editorial.posting_edit_blob` | internal | 216 | none | 248 |
| 57 | 4153 | `editorial.setup_audited` | external | 56 | none | 88 |
| 58 | 4154 | `editorial.setup_show_wanted` | internal | 40 | none | 72 |
| 59 | 4155 | `io.blob_stored` | external | 56 | none | 88 |
| 60 | 4156 | `editorial.desk_cleared` | external | 8 | none | 40 |
| 61 | 4157 | `editorial.rule_week_batch_set` | external | 8 | none | 40 |
| 62 | 4158 | `editorial.week_batch_released` | internal | 12 | none | 48 |
| 63 | 4159 | `editorial.pub_follow_op` | external | 64 | `remote_id` 128 | 224 |
| 64 | 4160 | `editorial.pub_follow_alert` | external | 56 | none | 88 |
| 65 | 4161 | `editorial.pub_follow_closed` | external | 40 | none | 72 |
| 66 | 4162 | `editorial.route_story_set` | external | 8 | none | 40 |
| 67 | 4163 | `editorial.route_form_set` | external | 140 | none | 172 |
| 68 | 4164 | `editorial.image_form_set` | external | 8 | text 160 | 200 |
| 69 | 4165 | `editorial.post_images_set` | external | 24 | up to 4 rows of 296 (room for 16: 4,736) | 4,792 |
| 70 | 4166 | `editorial.notices_set` | external | 24 | none | 56 |
| 71 | 4167 | `editorial.notice_wanted` | external | 16 | text 1,200 | 1,248 |
| 72 | 4168 | `editorial.notices_told` | internal | 8 | up to 512 rows of 40: 20,480 | 20,520 |
| 73 | 4169 | `editorial.channel_account` | external | 8 | none | 40 |
| 74 | 4170 | `editorial.switch_agreed` | external | 40 | none | 72 |
| 75 | 4171 | `editorial.post_names_set` | external | 152 | none | 184 |

## Decisions

- New structs and entry declarations live in the `editorial_inputs` helper header, included by `editorial_catalog.h`,
  to keep every header under 500 lines and the catalog module under the code-line limit.
- Request and report entries leave business scalar fields unbounded so invalid requests reach handlers and emit
  `editorial.rejected` with the exact reason. Reserved bytes and tail lengths stay strictly checked.
- Fact, rule-setting, missed-window, and `missed_limit_set` entries bound their declared ranges.
- The outer requesting actor in `reject_wanted`, `withdraw_wanted`, and `pub_*_report` is named `sender` when the
  wrapped fact already carries an `actor` field, preserving actor-mismatch checks without renaming existing fields.
- `editorial.schedule_checked` and `editorial.pub_due_checked` are `EV_INTERNAL` handoff entries from `posts` to
  `schedule` and `publications` so state preconditions stay in `posts` without cross-reading `posts_state`.
- The field named `by` in `records.md` is named `actor` because two-letter identifiers are rejected by
  `tools/debtcheck.sh`.
- Distinct enums separate `origin` (1 system, 2 person), `flight_actor` (1 system, 2 worker), and `pub_actor`
  (1 system, 2 person, 3 worker).
- `editorial.rejected` is 24 B (`subject[16]`, `reason` 1..7, `reserved[7]`): 1 `FULL`, 2 `BAD_CHANNEL`, 3 `TOO_LONG`,
  4 `TOO_MANY_IMAGES`, 5 `CUT_FIELD`, 6 `BAD_TRANSITION`, 7 `BAD_RULE`.
- `editorial.planning_window_set` is 8 B (`days_before` 1..365, `reserved[6]`); default in `drafting` is 30 days.
- `editorial.pub_attention_needed` is 40 B (`pub_id[16]`, `post_id[16]`, `revision` 1..`UINT32_MAX`, `channel` 1..16,
  `reason` 1..5, `reserved[2]`): 1 event changed, 2 event removed, 3 event cancelled, 4 event hidden, 5 the button's address
  changed. A program from before reason 5 counts such an entry as unapplied and keeps the rest.
  Added because `editorial.pub_live` is terminal in `publications`, and `pub_waits_person` has no reason for a changed,
  cancelled, hidden, or removed event.
- `editorial.route_ids_set` is 16 B fixed (`route_id` 0..64, `channel` 1..16, `id_count` 0..4, `kinds[4]` 0..8,
  `len_0..len_3` 0..64 each, `reserved[4]`) plus up to 256 B text tail holding the far-side ids (configuration, not
  secrets). Kind values: 1 `CHAT`, 2 `PAGE`, 3 `ACCOUNT`, 4 `LOCATION`, 5 `MEMBER`, 6 `CHANNEL`, 7 `USER`, 8 `OTHER`.
- `editorial.image_base_set` is 8 B fixed (`base_bytes` 0..256, `reserved[6]`) plus up to 256 B text tail holding the
  public `https://` image base prefix. Length 0 clears it so no image addresses are handed out.
- `editorial.pub_waits_person.reason` accepts `1..5` (appended `EDITORIAL_WAIT_DESK_CONTENT = 5` for a due desk
  publication whose field object cannot be typed, exceeds 8,192 bytes, or carries images). Old logs with `1..4` fold
  unchanged.
- `editorial_posting.h` appends `POSTING_REASON_DESK_UNTYPEABLE = 50` and `POSTING_REASON_DESK_TOO_LONG = 51` inside
  the existing `0..63` range. `POSTING_REASON_TIME_REFUSED = 52` (`schedule` cannot use this time) and
  `POSTING_REASON_TOO_FEW_PICTURES = 53` follow them, then `POSTING_REASON_APPROVAL_REFUSED = 54` and `POSTING_REASON_DRAFT_BEHIND = 55`
  (the next tick writes this draft anew).
- A record may hold a reason `0..63` (`POSTING_REASON_MAX`): the runtime refuses to write a higher one. A reader takes a stored
  reason up to 127 (`POSTING_REASON_READ_MAX`), so that a program can read a file in which a later one wrote higher reasons.
  Before the range grows, the program one would go back to must read them, and every other program that folds this file.
- `editorial.desk_cleared` is 8 B (`person` u32 1..`UINT32_MAX`, `site_id` u16 1..65535, `reason` u8 1..11,
  `reserved` u8): a person with the approver right clears the open desk stop for that site and stop reason.
- `editorial.posting_audited` and `editorial.posting_answered` widen `action` from `0..21` to `0..22`: 21 is `clear`
  22 is an unknown tool number, and 23 is `resolve`. Old audit records with action 21 were unknown tools and stay read as `clear`.
- `editorial.rule_week_batch_set` is 8 B (`channel` 1..16, `enabled` 0..1, `reserved[6]`) and sets or clears the
  per-channel weekly batch rule.
- `editorial.week_batch_released` is 12 B (`week_day` 0..84,005 Monday local day, `total` 1..2,048,
  `left_out` 0..2,048 and not above total, `channel` 1..16, `reserved[3]`), emitted once when a week batch is
  released; non-zero `left_out` raises the incomplete alert.
- `editorial.pub_follow_op` is 64 B fixed (`pub_id[16]`, `old_pub_id[16]`, `post_id[16]`, `revision` 1..`UINT32_MAX`,
  `operation` 2..3, `channel` 1..16, `remote_id_bytes` 0..128, `reserved[8]`) with a tail up to 128 B carrying the
  remote id; `editorial.pub_follow_alert` is 56 B fixed (`pub_id[16]`, `post_id[16]`, `event_id[16]`, `revision`,
  `channel` 1..16, `reason` 1..6, `reserved[2]`); `editorial.pub_follow_closed` is 40 B fixed (`pub_id[16]`,
  `post_id[16]`, `channel` 1..16, `reason` 1..2, `reserved[6]`).
- `editorial.route_form_set` is 140 B: `route_id` 1..64, `channel` 1..16, `parts` 0..127 (1 title, 2 date line, 4 short
  description, 8 full description, 16 line-up, 32 dress code, 64 prices), `date_style` 0..1 (0 `D.MM | HH:MM`, 1 weekday,
  day, month, year, time), `image_max` 0..4, `variant_count` 0..4, `enabled` 0..1, `lang_two` (both bytes zero, or two
  lowercase letters), `text_max_chars` 0..8,192 (0 is the channel's own limit) and four 32 B `variants`, zero padded,
  letters `a-z0-9-`, the first preferred. It has no reserved bytes.
- `enabled` 0 removes a route's form. Every other setting of a removal is zero, and removing a form that is not there
  changes nothing. `parts` 0 with `enabled` 1 is a form with an empty text, which is not the same.
- `editorial.image_form_set` is 8 B fixed (`prefix_bytes` 0..160, `channel` 1..16, `reserved[5]`) plus the prefix as text:
  a path piece put between the image base and a picture's path. Bytes 0x21..0x7E without `?`, `#` and `..`, no leading `/`,
  a trailing `/`. Length 0 clears it. Or a folder, `*` for the path, and `.jpg` or `.jpeg` (`jpeg/*.jpeg`); an older build ignores
  that form and keeps the prefix before it.
- `editorial.post_images_set` has the bytes of `calendar.event_images_set`: 24 B fixed (`event_id[16]` of a composed post's
  event, `count` 0..4, `cut` 0..1, `reserved[6]`) and `count` rows of 296 B. A test compares both layouts. Count and tail
  length must agree exactly. Count 0 takes the pictures away.
- The tail of `editorial.post_images_set` has room for 16 rows, because the tail maximum is part of the entry's hash and a
  range is not. More pictures (ten, for example) then need a wider `count` range and no new entry. An older build refuses a
  list of more than 4 rows. So the wider range is folded and deployed first, and offered to people only in the deploy
  after that one.
- `editorial.notices_set` is 24 B: `chat_id` (0 is no chat), `person` who set it, `daily_min`, `quiet_from_min` and
  `quiet_to_min` as minutes 0..1,439 of the local day, `enabled` 0..1, `reserved[5]`. It is external because the module that
  sends stands in `channels`. It is no input of the system: only the owner's tool writes it.
- `editorial.notice_wanted` is 16 B (`number`, `local_day`, `alerts` 0..512, `text_bytes` 1..1,200, `is_daily`, `is_first`,
  `reserved[2]`) plus the finished text of one message. Nothing reads the alerts again to send it. `is_first` is the message
  without alerts to a chat that was just set or switched on. A message that only says that an earlier one may not have arrived
  has 0 alerts too.
- `editorial.notices_told` is 8 B (`number`, `count` 0..512, `reserved[2]`) plus the whole new book of told alerts, 40 B a
  row (`subject[16]`, `opened_us`, `told_us`, `kind`, `reason`, `reserved[6]`). It replaces the book before, so nothing is
  dropped by age or by a full table: there are as many rows as there can be open alerts. It has the number of the message
  that follows in the same step.
- A picture's hash and size are not in the rows. They become a separate fact by address, for calendar and composed posts.
- The value check knows ranges of single fields only. `editorial_route_form_valid` and `editorial_image_prefix_valid` in
  `editorial_inputs` check the rest (removal, language, variants, prefix text). Every writer and every fold of entries 67
  and 68 must call them.
- `editorial.lock` is generated by `python3 -I -B tools/evlock.py write systems/posting/editorial/catalog`.

## Limits and failure cases

- Every struct is fixed-width, naturally aligned, and zero-padded with explicit `reserved` bytes.
- Every `evcat_values` call checks declared scalar bounds, tail length sums, and zero reserved bytes.
- No allocation, no macros beyond include guards, no comments, and no dependencies outside `lib/rt/evdecl` and
  `lib/mod/clock/catalog`.
