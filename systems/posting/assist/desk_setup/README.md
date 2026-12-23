# assist/desk_setup

Owner-only setup actions for the `assist` subsystem of the `posting` system.

## Ownership and authorization

- Reads `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` from `systems/posting/foreign`.
- Each part of a person and the owner list keep the fact with the highest source number (`ev_source_seq`); a tie goes to
  the later delivery; time decides nothing.
- Allows only `caller == 1` (`CALL_CALLER_PERSON`), person 1..128, active, with case-insensitive email match in `people.owners_seeded`.
- Refuses unseeded owners, non-owners, removed people, desk callers, and service callers.
- Fails closed. Writes one `assist.setup_audited` (56 B) per handled call.
- Logs the playbook SHA-256 hash in `value_hash` for `playbook_set`.

## Tool indices and actions (family `posting`)

This module handles tool indices 3..7 directly after `desk_ask`'s 0..2, with no empty retired slot so `apps/club` fits in 192 tools.

- 3 `desk_setup_show` (`posting_desk_setup_show`): `{channel?: 1..16}`. Shows lease minutes, callers, site ids, and playbooks.
- 4 `desk_caller_set` (`posting_desk_caller_set`): `{person: 1..u32max, enabled: bool}` (cap 16 active).
- 5 `desk_site_set` (`posting_desk_site_set`): `{channel: 1..16, site_id: 1..65535, flags: 0..3}`.
- 6 `desk_lease_set` (`posting_desk_lease_set`): `{lease_minutes: 1..120}`.
- 7 `playbook_set` (`posting_playbook_set`): `{channel: 1..16, name: [a-z][a-z0-9_]* 1..32, playbook_hash: 64 lowercase hex non-zero}`.

## Credentials

Credentials are never arguments to any action. Place tokens and keys in the host secrets store loaded by `lib/drv/secrets`.

## Limits and failure cases

- Passes over tool indices outside 3..7 so `desk_ask` handles 0..2.
- `desk_setup_state` is 15,144 B (128 people, 4 seeded owners, 64-entry audit ring).

## Tests

`tests/desk_setup_bench.c` runs the module under `evtest` with invented people (`owner@venue-example.test`) and the ask/jobs stubs.
`desk_setup_access_test` covers owner gating and pass-through tools; `desk_setup_actions_test` covers action changes.
`desk_setup_audit_show_caller_test`, `desk_setup_audit_site_lease_test` and `desk_setup_audit_playbook_test` pin each argument refusal.
`desk_setup_audit_access_test` pins owner-gate refusals, tool pass-through and audit hashes.
`desk_setup_audit_envelope_test` pins ticket, address, reader, unavailable and emit refusals.
`desk_setup_audit_events_test` and `desk_setup_audit_folds_test` pin stored-event fold refusals and stale drops.
`desk_setup_fuzz` sends structured and raw arguments, stored calls and stored events through the module.
