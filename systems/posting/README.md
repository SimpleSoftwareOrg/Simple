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

## Proposed numbering

System number 7 (1 `venue`, 2 `money`, 3 `outside`, 4 `front`, 5 `trade`, 6 `house`).
Planned subsystems:
- `editorial` (scope 1) — posts, publications, drafting, schedule, rules, and routing.
- `channels` (scope 2) — API channel codecs, sync reactors, and `outcall.queue`.
- `watch` (scope 3) — read-back checks for listing channels.
- `assist` (scope 4) — manual operator packs and desk jobs.

## Built so far

- `systems/posting/editorial/catalog` — the 16-entry `posting.editorial` catalog, value enums, lock file, and tests.

Not yet built: folding/emitting modules, composition root, wiring into `apps/club`, and MCP tool.
