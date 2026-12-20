# Posting design notes

The posting work lets Simple announce a venue's calendar events on outside channels without changing calendar state.
Every draft is built from mirrored calendar content and public image references, never from stored image bytes.
Nothing is published until a person approves the exact draft revision and its content hash.
Channels with an official API publish through outgoing calls, while manual channels produce operator packs and sites
without an API run through a separate workstation desk driven only over QMP.
All six notes below are design notes only; no posting code exists yet.

## Reading order

1. [records.md](records.md) — vocabulary, catalog sketches, post and publication states, routing, identity, layout, and capacities.
2. [content.md](content.md) — calendar event content fields, public image references, cut-field rules, and selectors.
3. [channels.md](channels.md) — channel descriptors, limits, outcome classes, manual packs, and adding a channel.
4. [desk.md](desk.md) — workstation desk boundary, kiosk, guest network, stop rules, and failure recovery.
5. [playbooks.md](playbooks.md) — playbook format, screen checks, closed model contract, run states, and loader refusals.
6. [reading.md](reading.md) — inbound message data classes, retention, reader/actor split, and system placement.
7. [publish.md](publish.md) — publish effect, unknown outcomes, rate limits, edits/deletes, and cutover rule.

## Glossary

| Term | Where defined |
|---|---|
| Post | [records.md](records.md) §1 |
| Publication | [records.md](records.md) §1 |
| Channel | [records.md](records.md) §1, [channels.md](channels.md) §1 |
| Descriptor | [channels.md](channels.md) §1 |
| Outcome class | [channels.md](channels.md) §3 |
| Desk | [desk.md](desk.md) (intro, §1) |
| Playbook | [playbooks.md](playbooks.md) §1 |
| Job | [records.md](records.md) §3, [desk.md](desk.md) §7 |
| Evidence | [desk.md](desk.md) §1, §7 |
| Inbound message | [reading.md](reading.md) §1, §2 |
