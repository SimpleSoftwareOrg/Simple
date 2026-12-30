# editorial/posting_setup

Owner-only setup actions for the `editorial` subsystem of the `posting` system.

## Ownership and authorization

- Reads `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` from `systems/posting/foreign`.
- Each part of a person and the owner list keep the fact with the highest source number (`ev_source_seq`); a tie goes to
  the later delivery; time decides nothing.
- Allows a call only when `caller == 1` (`CALL_CALLER_PERSON`), `person` is 1..128, active, and email matches `people.owners_seeded` case-insensitively.
- Refuses unseeded owners, non-owners, removed people, desk callers, and service callers.
- Fails closed. Writes one `editorial.setup_audited` (56 B) per handled call.
- The answers of `channel_set`, `channel_desc_set`, `route_set`, `limits_set` (planning window) and the `zone` rule say how many drafts
  `drafting` writes in the next seconds, counted with `drafting_look_ahead`; at 0 they say nothing.
- The answers of `channel_set` and `channel_desc_set` name each post that goes out by itself when a channel worked by hand goes back to
  API: title, venue time (of a post that waits for its week the latest one), whether a day made quiet later holds it, and
  the call that stops it. Then they name each post that does not go out, because its time came before, with its next step. A post without a
  destination is named apart, also with the call that stops it, because it goes out once one is set; until then `editorial.schedule` keeps it
  back, and reports it as missed after the late limit. Both answers begin with the mode that counts (`shared/posting_channel_mode`); the words are in `editorial/channel_side`. When a channel leaves the API, they say how
  many posts that were due are now for a person.
- Stores SHA-256 of sensitive or free-text values (`route_ids`, `image_base`, `term`) in `value_hash` instead of raw text.

## Tool indices and actions (family `posting`)

This module handles tool indices 9..18 directly after `posting_ask`'s 0..8, with no empty retired slots so `apps/club` fits in 192 tools.

- 9 `setup_show` (`posting_setup_show`): `{section?: all|channels|routes|rules|limits|access}`. Uses `io.blob_part` + `io.blob_close` if over 1,500 B.
- 10 `channel_set` (`posting_channel_set`): `{channel: 1..16, mode: 1..3, enabled: bool, lang_count: 1..4, name: a-z0-9_- 1..32}`.
- 11 `channel_desc_set` (`posting_channel_desc_set`): descriptor with `channel`, `mode`, `outcome_class`, `service`,
  `enabled`, `langs`, `name`, and optional limits.
- 12 `route_set` (`posting_route_set`): `{route_id: 1..64, channel: 1..16, brand: 0..8, kind_mask: 0..15, enabled: bool, lang: [a-z]{2}, lead_s?, flags?}`.
- 13 `route_ids_set` (`posting_route_ids_set`): `{route_id: 0..64, channel: 1..16, destinations: 0..4 of {kind: 1..8, value: printable ASCII 1..64}}`.
  A page (kind 2) must be digits; an account, a location and a user (kinds 3, 4, 7) may hold only letters, digits, `-` and `_`.
  With a staff chat set (`editorial.notices_set`, folded as `staff_chat`) a chat destination that is this chat, or a name, is refused.
  The answer names each approved post that waited only for this place, with its time or `at once`, and the call that stops it
  (`posting_out_gets_its_place` decides, `channel_side_put_first` has the words). A channel that is off says `switch_set` instead of "by themselves".
  Service 6 belongs to the messages about alerts and is refused in a channel descriptor.
- 14 `image_base_set` (`posting_image_base_set`): `{base_url: "" or https:// printable 9..256}`.
- 15 `limits_set` (`posting_limits_set`): `{missed_limit_s?: 60..604800, planning_window_days?: 1..365}` (at least one required).
- 16 `editors_set` (`posting_editors_set`): `{person: 1..u32max, role: 0..2}` (cap 128 active).
- 17 `approvers_set` (`posting_approvers_set`): `{person: 1..u32max, enabled: bool}` (cap 64 active).
  When a person loses this right or gets a smaller role, their approvals stay valid. The answer names the posts they approved that are still to
  go out, each with `action=withdraw post_id=<hex>`.
- 18 `rule_set` (`posting_rule_set`): `kind` in `zone`, `cadence`, `quiet_date_add`, `quiet_date_remove`, `term_add`,
  `term_remove`, `slot_set`, `slot_remove`; `week_batch_add`, `week_batch_remove`, and `route_story` (`route_id`
  0..64, `channel` 1..16, `story` boolean) are dispatched by `week_rule_setup` with the same owner gate; `route_form`,
  `image_form` and `test_account` by `form_setup`. `setup_show` prints under each route the form of its drafts (`as before` without one) and, under
  the channels, the picture prefixes. When a day becomes quiet (`quiet_date_add`, or `quiet_weekdays` of a cadence), the answer names the
  posts that are due already and have not left, each with `action=withdraw post_id=<hex>`: on the quiet day they do not go out. A channel that posts with the test bot has `account=TEST` in its row, and `channel_desc_set`
  refuses to make it a channel of another service.

## Credentials

Credentials are never arguments to any action. Place API tokens and keys in the host secrets store loaded by `lib/drv/secrets`.

## Limits and failure cases

- Passes over tool indices outside 9..18 so `posting_ask` handles 0..8.
- Validates all bounds before emitting so no emitted event is dropped by its fold.
- Stateless value checks live in `systems/posting/editorial/posting_values`; `posting_setup` calls the helper.
- Uses internal `editorial.setup_show_wanted` handoff to emit `io.blob_part`, `io.blob_close`, and `call.reply` within `EV_MAX_EMITS = 20`.
- `posting_setup_state` is 15,144 B (128 people, 4 seeded owners, 64-entry audit ring).
