# resilience.watch.outside

Pure event module over `systems/resilience/watch/catalog` that watches the copies outside the house and their restores (rule R12).

## What it does

- Watches up to 32 configured backup sets (`OUTSIDE_MAX_SETS = 32`).
- Each set has three limits in the start value: `copy_limit_s` (default 7200 s, 2 hours), `restore_limit_s` (default 691200 s, 8 days), and `oldest_limit_s` (0 disables history age checks).
- Handles `resilience.outside_seen`, `clock.tick`, and `rt.started`.
- Emits `resilience.warned`, `resilience.over`, and `clock.wake` (never handles its own `warned` or `over`).
- Emits once per cause and ends each warning when resolved:
  - 10 `outside_late`: newest good copy (or first `rt.started` if none) reached `copy_limit_s`.
  - 11 `outside_failed`: `outcome` is `failed`; ends when `outcome` is `ok`.
  - 12 `restore_late`: last equal restore (or first `rt.started` if none) reached `restore_limit_s`.
  - 13 `restore_differs`: `equal` is `differs`; ends when `equal` is `equal`.
  - 14 `set_smaller`: `bytes` is more than a tenth below the largest of the last 8 days (9 daily peak buckets keeping exact sample timestamps); ends when back to nine tenths or after 8 days.
  - 22 `history_short`: `oldest_us` moved forward while younger than `oldest_limit_s`, or `outcome` is `ok` with `oldest_us == 0` while `oldest_limit_s > 0`; ends when old enough again, an earlier `oldest_us` appears, or it has not moved for 8 days.
- An `open` set (`RESILIENCE_OUTSIDE_OPEN`) is shown as open (`outside_is_open`), raises no warning, ends any open warnings for that set, and is never good (`outside_is_good` returns false).
- A set that never spoke counts from the first `rt.started`, never from a later restart.
- A set that is no longer in the start value has its open warnings ended with `how = 2` on the next `clock.tick`.
- Caps warnings and ends at 6 per `outside_seen` and 64 per `clock.tick`; remaining work finishes on the next tick.

## Limits and what it refuses

- `OUTSIDE_MAX_SETS = 32` configured sets. `outside_state_init` refuses a 33rd set, invalid set names (checked with `resilience_set_sound`: `[a-z][a-z0-9-]*`, 1 to 16 bytes), and duplicate names.
- `OUTSIDE_MAX_ROWS = 64` total rows (32 configured plus up to 32 retired sets with open warnings).
- Unknown `outside_seen` sets (not in the start value) are ignored and never create state or warnings.
- Unknown `outcome` or `equal` codes are never treated as good.
- A `taken_us` or `restored_us` that lies after the head of its event counts as the head (when the time of the event is known), so a wrong time (milliseconds for seconds) cannot silence a warning. The row keeps what was told in `told_taken_us` and `told_restored_us`: whoever compares a line with the state compares with these, and the same line told again makes nothing younger. `oldest_us` stays as told: a later one never counts as old enough.
- Asks by `clock.wake` for the next limit, for the end of 14 and 22, and at once for the rest of a full tick.
- Unknown event time (`INT64_MIN`) skips time-based checks and avoids overflow.
- All time and size math is checked against signed and unsigned overflow.

## What it does NOT do

- Making backups, managing keys, choosing a provider, or deleting old states.
- Parsing status file lines (that is `tools/outsidemark`).
- Reading or writing files, clocks, or the network.
