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
- [reading.md](../../docs/posting/reading.md) — inbound messages (separate later system).

## Numbering

System number 7 (1 `venue`, 2 `money`, 3 `outside`, 4 `front`, 5 `trade`, 6 `house`).
Subsystems:
- `editorial` (slot 1) — built: catalog (66 entries), `posts`, `publications`, `pub_marks`, `pub_follow`, `schedule`,
  `editorial_rules`, `drafting`, `posting_ask`, `posting_alerts`, `posting_view`, `posting_setup`, `declare.rows`,
  `call.unwrap_7`.
- `channels` (slot 2) — built: catalog (26 entries), `chan_sync`, `chan_watch`, `chan_setup`, `outcall.queue`,
  codecs, `declare.rows`, `call.unwrap_7`.
- `watch` (slot 3) — planned: read-back checks for listing channels.
- `assist` (slot 4) — built: catalog (21 entries), `desk_jobs`, `manual`, `desk_ask`, `desk_setup`,
  `declare.rows`, `call.unwrap_7`.

## Built so far

- `systems/posting/foreign` — 13-entry `posting.foreign` catalog (7 Venue `calendar` event facts,
  `call.request_7`, `endpoints.verdict`, and 4 Venue `people` facts for owner checks), lock file, and tests.
- `systems/posting/editorial/catalog` — 66-entry `posting.editorial` catalog (adds `editorial.setup_audited`,
  `editorial.setup_show_wanted`, `io.blob_stored`, `editorial.pub_follow_op`, `editorial.pub_follow_alert`, and
  `editorial.pub_follow_closed`), lock file, and tests.
- `systems/posting/channels/catalog` — 26-entry `posting.channels` catalog (adds `call.asked`, `call.reply`,
  `declare.row`, and `channels.setup_audited`), lock file, and tests.
- `systems/posting/assist/catalog` — 21-entry `posting.assist` catalog (adds `assist.setup_audited`), lock
  file, and tests.
- `editorial/posting_setup`, `channels/chan_setup`, `assist/desk_setup` — owner-only setup actions for every
  settings entry, with active-owner checks via `people.owners_seeded`, fold-bound validation, and audit logs.
- `systems/posting/system` — composition root declaring `posting_system` with subsystems `editorial`, `channels`,
  and `assist`, `posting.foreign`, and the `posting` MCP tool family, plus system tests.

- `systems/posting/editorial/pub_follow` — live-post follow state and reactions: approval of a later revision with a
  live old publication edits via `CAN_EDIT` and `remote_id` or alerts, withdrawal/removal/cancellation deletes live
  publications via `CAN_DELETE` and `remote_id` or alerts, and channel results update the follow table.
- `systems/posting/editorial/posting_alerts` — posting's own bounded open-alert list, severities, closing events,
  `alerts` and `waiting_all` answers, and its arithmetic and table in the module README.
- `apps/club` links `posting_system`, binds `channels.alert` and `assist.manual_alerted` to `posting_alerts`, and
  serves `posting` actions `alerts` and `waiting_all`.

Not yet built: `watch` (slot 3) and one shared alert list across systems (posting keeps its own list).
