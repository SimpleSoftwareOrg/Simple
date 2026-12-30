# desk app composition

`apps/desk/app` composes `desk_system` with its driver loop, internal bridge table, coordinate and key
maps, and external input gate.

## Limits

- One system (`desk_system`), `events.raw` group size 4 MiB, window size 72 KiB, block size 4 KiB.
- Bridge, host, and monitor queues: 64 entries each (`DESK_APP_QUEUE_CAP`), max payload 2,056 bytes.
- Secret names: exactly 2 (`club_secret_name`, `verifier_secret_name`), 1..64 bytes, distinct.
- Coordinate scaling and the key map: `apps/desk/maps`.
- Verifier bounded wait: `1..60` seconds (default `5`).
- Page reader: driver `4`, bound only when the config names a reader socket (`apps/desk/pages`).
- Framecheck driver: `1,116,624` bytes in `desk_app`; bound to `framecheck.wanted` at driver `3` and answers with
  one `framecheck.done` through the blob window. No module asks it yet.

## Failure rules

- **A report that ends a wait is not lost.** While the disk has no room the event host takes no input, and reports wait in the
  host queue. A console probe that repeats the newest waiting one is left out, and at most 32 probes wait
  (`DESK_APP_PROBES_WAIT_MOST`): the current state is asked for again every second. So reports of sent input, pictures and the
  monitor find room. If one ever finds none, or the host refuses it, `desk_app_turn` answers `DESK_APP_E_HOST` and the worker stops.
- Pictures that could not be removed at the end of a run are removed at the next second that allows it.
- `desk_app_start` checks all config fields and loads secrets before opening `evhost` or initializing drivers.
- Missing `club_secret_name` for `club_host`, or `verifier_secret_name` bound to `club_host`, refuses start.
- `desk_app_push_input` refuses every internal, bridge-target, and driver-reply kind with `DESK_APP_E_FORBIDDEN`.
- Unmapped desk keys and out-of-range coordinates fail before `guestmon` and push `guest.input_failed`.
- Console lock cancels queued monitor requests before reaching `guestmon` and sends zero input while locked.
- When a run ends or a page run wants everything released, `guest.input` is told first (`guest.input_end_wanted`). Until it has
  heard, no key, move or button goes out; then every waiting part of an ended act is dropped, pictures stay.
- **Every start lets go of everything.** The log does not say what the guest still holds. So the first input of each start is
  `guestmon.release`: the pointer to the neutral place, then every key and button up. It waits for the console and the gate like any
  input, and no other input goes out before it is done. Refused 3 times, it fails the request that waits, as a stuck key does.
- After text that a restart cut, the space bar may be down on a button. It is kept out of that release and comes up after a Tab.
  The log keeps that over any number of restarts, until the guest has taken the next act.
- A mouse button that went down is let go like a key: after a lock, a monitor that went down, a failed press or the end of a run.
  The pointer first goes to the neutral place (`GUESTMON_NEUTRAL_X`, `GUESTMON_NEUTRAL_Y`): let go on the spot, a stopped click
  would be a click. What a held button drags along on the way there is not measured yet with a real guest.
- Pressed monitor keys (`mon_keys_down`) are released (non-modifiers before modifiers) before any queued request
  after a run stop, driver failure, monitor reconnect, or console unlock.
- `guestmon` and `consolelock` push their result entries into the desk host inlet; the app translates them to
  the existing `guest.*` inputs in arrival order.
- `desk_app_replay` runs `evreplay` in `fold_only` mode with no drivers attached.
- The HTTPS row carries the blob and header request/answer pairs only when the desk catalog declares both entries
  of a pair; each new pair adds one loop binding to the HTTPS slot. Its blob store is `app->blobs_drv`.
