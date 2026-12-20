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
- `editorial` (slot 1) — built: catalog (45 entries), `posts`, `publications`, `schedule`, `editorial_rules`,
  `drafting`.
- `channels` (slot 2) — planned: API channel codecs, sync reactors, and `outcall.queue`.
- `watch` (slot 3) — planned: read-back checks for listing channels.
- `assist` (slot 4) — planned: manual operator packs and desk jobs.

## Built so far

- `systems/posting/foreign` — 7-entry `posting.foreign` catalog referencing Venue `calendar` event facts, lock
  file, and tests.
- `systems/posting/editorial/catalog` — 45-entry `posting.editorial` catalog (16 original facts, 23 external
  request/report/rule/missed entries, 2 internal handoff entries, `clock.tick`, `clock.wake`,
  `editorial.planning_window_set`, `editorial.pub_attention_needed`), lock file, and tests.
- `systems/posting/editorial/posts`, `publications`, `schedule`, `editorial_rules`, `drafting` — event-driven modules
  with selectors, handlers, folds, tests, and fuzz targets.
- `systems/posting/system` — composition root declaring `posting_system` with subsystem `editorial` and
  `posting.foreign`, plus system-level wiring, state-table, clock, restart, rule, and drafting flow tests.

Not yet built: `channels`, `watch`, `assist`, wiring into `apps/club`, and MCP tool.
