# Desk system

The desk system drives a guest machine from outside over the hypervisor monitor protocol.
It accepts only narrow posting intents and never runs code or agents inside the guest.

## Subsystems

- `guest` — guest input catalog, pure input pacing and refusal module, and later screen and console lock modules.
- `work` (planned) — playbook run state, closed verification replies, and evidence hashes.

## Present so far

- `systems/desk/guest/catalog` — `desk.guest` event catalog (scope 1, 13 entries) and `guest.lock`.
- `systems/desk/guest/input` — pure `guest.input` module for pointer paths, typing, refused chords, and caps.

No composition root or application wires `systems/desk` yet.

## Design notes

- [docs/posting/desk.md](../../docs/posting/desk.md) — boundary, kiosk rules, stop rules, and failure recovery.
- [docs/posting/playbooks.md](../../docs/posting/playbooks.md) — playbook format, step kinds, and closed model contract.
- [docs/architecture.md](../../docs/architecture.md) — pure modules, selectors, and append-only catalogs.
