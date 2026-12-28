# channels/chan_setup

Owner-only setup actions for the `channels` subsystem of the `posting` system.

## Ownership and authorization

- Reads `people.added`, `people.email_set`, `people.removed`, and `people.owners_seeded` from `systems/posting/foreign`.
- Each part of a person and the owner list keep the fact with the highest source number (`ev_source_seq`); a tie goes to
  the later delivery; time decides nothing.
- Allows only `caller == 1` (`CALL_CALLER_PERSON`), person 1..128, active, with case-insensitive email match in `people.owners_seeded`,
  except `status`, which also allows a posting reader or editor role.
- Refuses unseeded owners, non-owners, removed people, desk callers, and service callers.
- Fails closed. Writes one `channels.setup_audited` (56 B) per handled call addressed to this subsystem; a call for
  another system or slot is dropped without a trace.
- Stores SHA-256 of `pub_id` in `value_hash` for `watch_until_set`.

## Tool indices and actions (family `posting`)

- 0 `chan_setup_show` (`posting_chan_setup_show`): `{channel?: 1..16}`. Shows mode, enabled, desc, service, route, ids present, switch, halted, and watch policy.
- 1 `switch_set` (`posting_switch_set`): `{channel: 1..16, enabled: bool, old_publisher_stopped?: bool, leaves?: code, from?: line}`.
- 2 `watch_set` (`posting_watch_set`): `{first_delay_s?: 60..86400, repeat_s?: 300..604800, watch_days?: 1..90, channel?: 1..16, pub_id?: 32-hex, until_utc?: >0}`.
- 3 `status` (`posting_status`): `{channel?: 1..16}`. Read-only. Allowed for an active owner or a person with posting role
  `reader` (1) or higher. Shows per channel `ch`, `mode`, `switch`, `halted`, `why`, `ok_utc`, `ok_id`, `fail_utc`,
  `fail_class`, `fail_reason`, and `fail_status`, in plain words; `fail_reason=never_sent` means that
  Simple refused the post itself and nothing left. Never prints post text, tokens or secret lengths.
  A stopped channel also shows `held=N (waiting, the channel is stopped: <why>)` when posts wait in it (`held=N or more`
  when the queue had no place for another one), and
  `do=<step>, then switch the channel on again`. A channel that is switched off by hand and has posts waiting shows
  `held=N (waits, the channel is switched off) do=switch the channel on, or withdraw the posts`. When the channel is disabled, that comes
  before both: `held=N (waits, the channel is disabled) do=enable the channel with channel_set, or withdraw the posts`. `missed=N` counts the
  channel's posts that missed their time and whose event is not over. `<why>` and `<step>` come from `shared/posting_halt`.
  An API channel without a destination of its own says ` no default destination: set it with route_ids_set, route_id 0` at the end, as
  `chan_setup_show` does.
  Reply buffer is 8,192 bytes, enough for 16 channels with a 128-byte far-side id each. It is a separate action
  because `show` is owner-only while `status` also admits a posting reader, the role that may call `waiting`.
- 4 `keys` (`posting_keys`): the row stands in this table; `chan_keys` answers it and this module stays silent.

## Switch rule (`docs/posting/publish.md` section 7)

Turning a channel switch ON is refused unless:
- channel descriptor exists,
- `mode == 1` (API) with `service` in 1..8,
- channel is enabled,
- at least one enabled route targets the channel,
- a destination (an id of kinds 1 to 7) is set on the channel, or on an enabled route that some post uses (`kind_mask` is not 0),
- `old_publisher_stopped` is `true`.

A call that may turn it ON writes only `channels.switch_asked` and does not answer. `editorial.notice_setup` answers it with the list of
what would then go out by itself and the code of that list, or writes `editorial.switch_agreed`. This module hears that, looks at the
owner and at every condition above once more, and writes `channels.switch_set`. `chan_setup_switch_on` takes the agreed event, and it is
the only place that writes `enabled` 1. A cascade that is cut in between leaves the switch as it was. The refusal with the list has no
audit row of its own; the asked event is its trace.

A channel that is on and not stopped answers `Channel N is on already` and nothing is written. A stopped channel starts again. The
answer is then `Channel N was stopped (<why>) and runs again now; it stops again with a new alert if the cause is still
there.`

Turning a channel switch OFF is always allowed for an active owner and stops sends on the next tick.
A `channel_set` or `channel_desc` that disables the channel, or sets another mode than API or another service, turns its switch OFF as
well, so enabling a channel never sends anything by itself. `channels.chan_sync` does that in the very fold of the setting; this module
writes the `channels.switch_set` (person `CHANNELS_SWITCH_BY_THE_SETTINGS`) from which everybody else hears it, also when a channel is
opened again that an older build or a cut cascade left on. A channel that the sender holds as disabled is not switched on, whichever of the
two calls said so last. Another destination does not turn the switch off: it takes the approval from every post that waits.

## Credentials

Credentials are never arguments to any action. Place API tokens and keys in the host secrets store loaded by `lib/drv/secrets`.

## Limits and failure cases

- Refuses `watch_until_set` when `pub_id` is all zero or `chan_watch.links` is at its 1,024-entry cap.
- `chan_setup_state` is 15,144 B (128 people, 4 seeded owners, 64-entry audit ring).
- `status` reads `channels.sync` and `posting.content` roles; it never reads or prints post text, tokens or secret lengths.

## Tests

- `tests/chan_setup_bench.c`, `tests/chan_setup_bench.h`: shared `evtest_kit` bench, owner and channel seeding.
- `tests/chan_setup_audit_kit.h`: refusal code, single audit, reply, no-tool-event and unchanged-state assertions.
- `tests/chan_setup_audit_envelope_test.c`: invalid envelopes, catalog rejection, action range, silent drops.
- `tests/chan_setup_audit_show_status_args_test.c`: show and status missing, wrong-type, duplicate, unknown, and bounds.
- `tests/chan_setup_audit_switch_args_test.c`: switch missing, wrong-type, duplicate, unknown, and bounds.
- `tests/chan_setup_audit_watch_args_test.c`: watch policy and until missing, wrong-type, duplicates, bounds, `pub_id` forms.
- `tests/chan_setup_audit_watch_behavior_test.c`: policy, until, hash, both groups, and 1,024-link cap.
- `tests/chan_setup_audit_switch_rules_test.c`: each switch-ready refusal alone, ids on channel or route, switch off allowed.
- `tests/chan_setup_audit_gate_test.c`: owner gate refusals for all tools, status roles, and single audit per handled call.
- `tests/chan_setup_audit_status_reply_test.c`: 8,192-byte reply with 16 channels and 128-byte far-side ids, safe words.
- `tests/chan_setup_unhalt_test.c`: switching a stopped channel on for each reason, and the status of stopped channels.
- `tests/chan_setup_audit_fold_test.c`, `tests/chan_setup_audit_fold_extra_test.c`: stored-event fold drops and owner checks.
- `tests/chan_setup_fuzz.c`: fuzz target over envelopes, identities, channel states, watch links and argument shapes.
