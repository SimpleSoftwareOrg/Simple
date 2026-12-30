# systems/posting

`systems/posting` announces a venue's calendar events on outside channels without modifying calendar state.
Every draft is built from mirrored calendar content and public image references, and requires human approval before
publication.

Design notes live in [docs/posting/](../../docs/posting/README.md):
- [records.md](../../docs/posting/records.md) — vocabulary, records, states, routing, identity, and capacities.
- [content.md](../../docs/posting/content.md) — event content fields and public image references.
- [channels.md](../../docs/posting/channels.md) — channel descriptors, limits, and outcome classes.
- [desk.md](../../docs/posting/desk.md) — driven-browser workstation desk boundary.
- [playbooks.md](../../docs/posting/playbooks.md) — playbook format and loader rules.
- [reading.md](../../docs/posting/reading.md) — inbound messages (separate system).
- [publish.md](../../docs/posting/publish.md) — publish effect, unknown outcomes, retries, and cutover.
- [token-refresh.md](../../docs/posting/token-refresh.md) — token capture and passages in the HTTPS driver.

## Numbering

System number 7 (1 `venue`, 2 `money`, 3 `outside`, 4 `front`, 5 `trade`, 6 `house`).
Subsystems and shared instances in `posting_system`:
- shared (1 instance) — `posting.content` shared selector (editorial facts/settings and mirrored calendar facts).
- `editorial` (slot 1) — built: catalog (74 entries), 20 instances: `posts`, `publications`, `schedule`,
  `editorial_rules`, `drafting`, `posting_ask`, `posting_alerts`, `posting_view`, `declare.rows`, `call.unwrap_7`,
  `posting_setup`, `pub_marks`, `pub_follow`, `week_batch`, `week_rule_setup`, `form_setup`, `posting_facts`,
  `notices`, `notice_setup`; helpers `editorial_follow`,
  `editorial_inputs`, `held_words`, `posting_content_shape`, `posting_out`.
- `channels` (slot 2) — built: catalog (36 entries), 16 instances: `chan_sync`, `chan_sends`, `chan_watch`, `outcall.queue`,
  `telegram`, `viber_request`, `viber_parse`, `facebook`, `instagram_request`, `instagram_parse`, `gbp`, `chan_setup`,
  `declare.rows`, `call.unwrap_7`, `chan_keys`, `notice_send`; helper `chan_sync_base`.
- `assist` (slot 4) — built: catalog (26 entries), 7 instances: `desk_jobs`, `manual`, `desk_ask`, `declare.rows`,
  `call.unwrap_7`, `desk_setup`, `manual_ask`; helper `posting_content_desk`.
- `foreign` — 13-entry `posting.foreign` catalog: 7 Venue `calendar` facts, `call.request_7`, `endpoints.verdict`, and
  4 Venue `people` facts.
- shared packages — `posting_approval`, `posting_book`, `posting_calls`, `posting_channel_mode`, `posting_event_book`, `posting_content`, `posting_desk_json`, `posting_halt`, `posting_keys`,
  `keys_look`, `posting_media`, `posting_last_look`, `posting_missed`, `posting_phase`, `posting_picture_form`, `posting_renew`, `posting_pictures`, `posting_pub_derive`,
  `posting_pub_rules`, `posting_roles`, `posting_route`, `posting_stops`, `posting_utf8`, `posting_zone`.

## Built so far

- `systems/posting/foreign` — 13-entry `posting.foreign` catalog, lock file, and tests.
- `systems/posting/editorial/catalog` — 76-entry `posting.editorial` catalog (ends with
  `editorial.post_names_set`), lock file, and tests.
- `systems/posting/channels/catalog` — 35-entry `posting.channels` catalog (ends with `channels.key_page`),
  lock file, and tests.
- `systems/posting/assist/catalog` — 26-entry `posting.assist` catalog (ends with `assist.desk_blob_audited`), lock
  file, and tests.
- `editorial` modules — `posts`, `publications`, `pub_marks`, `pub_follow`, `schedule`, `editorial_rules`,
  `drafting`, `week_batch`, `week_rule_setup`, `form_setup`, `posting_ask`, `posting_view`, `posting_facts`, `posting_alerts`, `posting_setup`, and
  helpers `approval_watch`, `approval_words`, `editorial_follow`, `editorial_inputs`, `posting_content_shape`, `posts_book`,
  `alert_book`, `alert_lines`, `alert_words`, `answer_words`, `channel_side`, `correct_words`, `draft_event`, `drafting_book`, `failed_words`, `held_words`, `kept_words`, `live_words`,
  `lost_words`, `message_number`, `missed_words`, `named_nights`, `need_words`, `post_moves`, `posting_groups`, `posting_order`, `posting_out`, `posting_plans`, `posting_request`,
  `pub_fields`, `pub_follow_book`, `resolve_number`, `resolve_words`, `sent_place`,
  `sent_words`, `shown_state`.
- `channels` modules — `chan_sync`, `chan_sync_base`, `chan_sends`, `chan_whose`, `chan_watch`, `chan_setup`, `chan_keys`, `outcall.queue`, and codecs
  `telegram`, `viber`, `gbp`, `facebook`, and `instagram`, with the helper `gbp_common` of `gbp`.
- `assist` modules — `desk_jobs`, `manual`, `manual_ask`, `desk_ask`, `desk_setup`, and helper `posting_content_desk`.
- shared modules — `posting_approval`, `posting_book`, `posting_calls`, `posting_channel_mode`, `posting_event_book`, `posting_content`, `posting_desk_json`, `posting_halt`, `posting_media`, `post_nights`, `post_week`,
  `posting_last_look`, `posting_missed`, `posting_phase`, `posting_picture_form`, `posting_renew`, `posting_pictures`, `posting_pub_derive`, `posting_pub_rules`,
  `posting_roles`, `posting_route`, `posting_stops`, and `posting_utf8`.
- `editorial/posting_setup`, `channels/chan_setup`, and `assist/desk_setup` — owner-only setup actions for settings
  entries, with active-owner checks via `people.owners_seeded`, fold-bound validation, and audit logs.
- `editorial/pub_follow` — live-post follow state and reactions: approval of a later revision with a live old
  publication edits via `CAN_EDIT` and `remote_id` or alerts, withdrawal/removal/cancellation deletes live
  publications via `CAN_DELETE` and `remote_id` or alerts, and channel results update the follow table.
- `editorial/posting_alerts` — posting's own 512-entry open-alert list, severities, closing events, `alerts` and
  `waiting_all` answers.
- `systems/posting/system` — composition root declaring `posting_system` with shared `posting.content`, subsystems
  `editorial`, `channels`, and `assist`, `posting.foreign`, 3 tool tables (22 editorial, 4 channels, 13 assist = 39
  tools), and system tests.
- `apps/club` links `posting_system`, binds `channels.alert` and `assist.manual_alerted` to `posting_alerts`, and
  serves `posting` actions `alerts`, `waiting_all`, and `clear`.

## The life of a club

A new posting feature adds a row. The rows are in `apps/club/app/tests/club_life_*_test.c`: each one is a short story of
steps, such as `{QUIET_DAY, SIDE_SAYS_401, POST_NOW}`, and `club_life_play.h` lists the steps. The test sets the club up,
takes the steps, repairs the cause as `alerts` says, and then asks for the next event's draft and the next post. After
every step it looks at all posts: an approved post leaves once and within a minute of its time, or stands in `waiting`
with an alert; nothing leaves that was not approved or was taken back; the state is the same after a restart and a
replay. The row must give `""`; otherwise its message says what broke and at which step, such as
`post-01 did not leave (step 2, POST_NOW)`. The steps after the last one are the repair, the next post and draft, and the
last restart. To add a row, copy one, change its steps and add its name to the suite. A feature with a new kind of
trouble first adds one step to the table in `club_life_play.c`. Keep each test program under 10 seconds.

`club_life_update_test` starts the new version on a log that the version before it wrote; `apps/club/app/tests/before/README.md` says how
to renew that log. `club_life_setting_test` changes a setting after the approval. `club_life_week_test` compares a week of Google posts,
with one night moved, one cancelled and one renamed after the approval, with written-out text, time, picture and link.

## Not yet built

- The `posting.answered` MCP reply envelope; posting uses internal `editorial.posting_answered`.
- One alert list shared across systems (posting keeps its own `posting_alerts`), and `notify.raise` `0x0B01` alerts
  for posting are not emitted.
- Startup seeding of `editorial.channel_desc` rows; `posting_setup` and `chan_setup` set them on owner calls.
- The design's `editorial_channel_*` selector helpers are not present under those names; the data lives in
  `posting.content` and `editorial.rules`.
- A production verifier codec/service for the desk and a club-side image answer for `desk_blob`.
