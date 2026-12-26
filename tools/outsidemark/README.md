# tools/outsidemark

Pure C library with static memory that parses one status file line into `resilience_outside_seen`.

## Line format

```text
outside1 SET OUTCOME TAKEN BYTES OLDEST RESTORED EQUAL
```

- Fields are separated by one ASCII space (` `). One trailing `\n` is allowed.
- Maximum line length: 256 bytes (`OUTSIDEMARK_MAX_LINE_BYTES`).
- `outside1`: exact header word.
- `SET`: 1 to 16 bytes, first byte `[a-z]`, rest `[a-z0-9-]` (matches `resilience_set_sound` in `lib/mod/resilience/catalog`).
- `OUTCOME`: the last try: `ok` (1), `failed` (2), or `open` (3, the set is known and not filled yet; it has neither a copy nor a restore).
- `TAKEN`: when the newest **good** copy was made. After a failed try it stays the time of the good copy before, never the time of the failed try: otherwise "too old" never comes. `0`: there is none.
- `BYTES`: size of what that copy holds, not of what was sent. `0`: empty, or not told.
- `OLDEST`: time of the oldest state that is still kept. `0`: not told.
- `RESTORED`: time of the last restore, good or not. `0`: never restored.
- `EQUAL`: result of that restore: `none` (0, never restored), `equal` (1), or `differs` (2).
- `TAKEN`, `OLDEST`, `RESTORED` are unsigned decimal Unix seconds (no sign, no leading zeros except `0`), converted to microseconds (`* 1000000`) after checking against `INT64_MAX / 1000000`.
- `BYTES` is an unsigned decimal byte count, range `0` to `INT64_MAX` (matches `watch.lock`).

Example: the last try failed; the newest good copy is from 1766678400 and holds 1048576 bytes, the oldest kept state is 30 days older, and the last restore was equal.

```text
outside1 factory failed 1766678400 1048576 1764086400 1766592000 equal
```

## Limits and what it refuses

- Up to 32 configured set names (`OUTSIDEMARK_MAX_SETS = 32`); adding a 33rd, duplicate, or invalid name fails.
- Empty lines, lines over 256 bytes, wrong header word, extra spaces/tabs, wrong field count, or trailing garbage.
- Invalid set names, unknown outcomes, unknown `EQUAL` words, negative/signed/leading-zero/overflowing numbers.
- Sets not in the configured list: returns `OUTSIDEMARK_UNKNOWN_SET` and copies the unknown set name into `result.bad_set` (`outsidemark_explain` prints it by name).
- Combinations rejected by `resilience_outside_seen_sound`: `open` with nonzero `taken_us` or `restored_us`, `ok` with zero `taken_us`, or `equal` mismatching `restored_us == 0`.

## Decisions

- Unix seconds are used in the text line because backup scripts commonly emit `date +%s`. This reader has no clock: it accepts milliseconds as a far future, and `systems/resilience/watch/outside` then counts from the arrival of the line.
- `EQUAL` uses words `none`, `equal`, and `differs` to match `OUTCOME`.
- Delivered as a pure library (no CLI binary, no file I/O) for safe reuse by the reporter and fuzzing.

## What it does NOT do

- Reading status files from disk, running timers, making backups, or sending events.
