# editorial/posting_setup

Owner-only setup actions for the `editorial` subsystem of the `posting` system.

## Ownership and authorization

- Reads `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` from `systems/posting/foreign`.
- Allows a call only when `caller == 1` (`CALL_CALLER_PERSON`), `person` is 1..128, active, and email matches `people.owners_seeded` case-insensitively.
- Refuses unseeded owners, non-owners, removed people, desk callers, and service callers.
- Fails closed. Writes one `editorial.setup_audited` (56 B) per handled call.
- Stores SHA-256 of sensitive or free-text values (`route_ids`, `image_base`, `term`) in `value_hash` instead of raw text.

## Tool indices and actions (family `posting`)

Tool slot 9 stays retired empty for compatibility with `posting_ask`. This module handles tool indices 10..21 (20..21 are spare retired slots).

- 10 `setup_show` (`posting_setup_show`): `{section?: all|channels|routes|rules|limits|access}`. Uses `io.blob_part` + `io.blob_close` if over 1,500 B.
- 11 `channel_set` (`posting_channel_set`): `{channel: 1..16, mode: 1..3, enabled: bool, lang_count: 1..4, name: a-z0-9_- 1..32}`.
- 12 `channel_desc_set` (`posting_channel_desc_set`): descriptor with `channel`, `mode`, `outcome_class`, `service`, `enabled`, `langs`, `name`, and optional limits.
- 13 `route_set` (`posting_route_set`): `{route_id: 1..64, channel: 1..16, brand: 0..8, kind_mask: 0..15, enabled: bool, lang: [a-z]{2}, lead_s?, flags?}`.
- 14 `route_ids_set` (`posting_route_ids_set`): `{route_id: 0..64, channel: 1..16, items: 0..4 of {kind: 1..8, value: printable ASCII 1..64}}`.
- 15 `image_base_set` (`posting_image_base_set`): `{base_url: "" or https:// printable 9..256}`.
- 16 `limits_set` (`posting_limits_set`): `{missed_limit_s?: 60..604800, planning_window_days?: 1..365}` (at least one required).
- 17 `editors_set` (`posting_editors_set`): `{person: 1..u32max, role: 0..2}` (cap 128 active).
- 18 `approvers_set` (`posting_approvers_set`): `{person: 1..u32max, enabled: bool}` (cap 64 active).
- 19 `rule_set` (`posting_rule_set`): `kind` in `zone`, `cadence`, `quiet_date_add`, `quiet_date_remove`, `term_add`, `term_remove`, `slot_set`, `slot_remove`.

## Credentials

Credentials are never arguments to any action. Place API tokens and keys in the host secrets store loaded by `lib/drv/secrets`.

## Limits and failure cases

- Passes over tool indices outside 10..21 so `posting_ask` handles 0..9.
- Validates all bounds before emitting so no emitted event is dropped by its fold.
- Uses internal `editorial.setup_show_wanted` handoff to emit `io.blob_part`, `io.blob_close`, and `call.reply` within `EV_MAX_EMITS = 20`.
- `posting_setup_state` is 15,144 B (128 people, 4 seeded owners, 64-entry audit ring).
