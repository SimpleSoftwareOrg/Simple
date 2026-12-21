# channels/chan_setup

Owner-only setup actions for the `channels` subsystem of the `posting` system.

## Ownership and authorization

- Reads `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` from `systems/posting/foreign`.
- Allows only `caller == 1` (`CALL_CALLER_PERSON`), person 1..128, active, with case-insensitive email match in `people.owners_seeded`,
  except `status`, which also allows a posting reader or editor role.
- Refuses unseeded owners, non-owners, removed people, desk callers, and service callers.
- Fails closed. Writes one `channels.setup_audited` (56 B) per call.
- Stores SHA-256 of `pub_id` in `value_hash` for `watch_until_set`.

## Tool indices and actions (family `posting`)

- 0 `chan_setup_show` (`posting_chan_setup_show`): `{channel?: 1..16}`. Shows mode, enabled, desc, service, route, ids present, switch, halted, and watch policy.
- 1 `switch_set` (`posting_switch_set`): `{channel: 1..16, enabled: bool, old_publisher_stopped?: bool}`.
- 2 `watch_set` (`posting_watch_set`): `{first_delay_s?: 60..86400, repeat_s?: 300..604800, watch_days?: 1..90, channel?: 1..16, pub_id?: 32-hex, until_utc?: >0}`.
- 3 `status` (`posting_status`): `{channel?: 1..16}`. Read-only. Allowed for an active owner or a person with posting role
  `reader` (1) or higher. Shows per channel `ch`, `mode`, `switch`, `halted`, `why`, `ok_utc`, `ok_id`, `fail_utc`,
  `fail_class`, `fail_reason`, and `fail_status`, in plain words. Never prints post text, tokens or secret lengths.
  Reply buffer is 8,192 bytes, enough for 16 channels with a 128-byte far-side id each. It is a separate action
  because `show` is owner-only while `status` also admits a posting reader, the role that may call `waiting`.

## Switch rule (`docs/posting/publish.md` section 7)

Turning a channel switch ON is refused unless:
- channel descriptor exists,
- `mode == 1` (API) with `service` in 1..8,
- channel is enabled,
- at least one enabled route targets the channel,
- far-side destination ids are set on the channel or one of its enabled routes,
- `old_publisher_stopped` is `true`.

Turning a channel switch OFF is always allowed for an active owner and stops sends on the next tick.

## Credentials

Credentials are never arguments to any action. Place API tokens and keys in the host secrets store loaded by `lib/drv/secrets`.

## Limits and failure cases

- Refuses `watch_until_set` when `pub_id` is all zero or `chan_watch.links` is at its 1,024-entry cap.
- `chan_setup_state` is 15,144 B (128 people, 4 seeded owners, 64-entry audit ring).
- `status` reads `channels.sync` and `posting.content` roles; it never reads or prints post text, tokens or secret lengths.
