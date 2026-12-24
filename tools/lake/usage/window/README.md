# tools/lake/usage/window

One limit window: how much is used, when it resets, and when it will be empty at the present pace. Pure, whole numbers
only, no clock: `now` is an argument.

`usage_window_start` clears a window. `usage_window_add` takes the `usage_limit` records of **one** window in time order; an
earlier one than the last is refused. `usage_window_forecast` answers for a given `now`. A `usage_window` has about 2 KB and
belongs into static memory.

## Rules

- **Samples.** A record with a share is a sample; the last 128 are kept. Of two samples at one time the first counts.
- **Period.** A drop of at least 1 point between two samples starts a new period. It does not move the reset.
- **Refusal.** A refused record has no share. It is not 100%, starts no period and changes no rate.
- **Rate.** Rise over time in this period, at most 6 hours back. Less than 30 minutes between the first and the last sample
  give no rate. A meter that went down by less than a point counts as flat.
- **End.** Meters are coarse, so the end is a range: `rest x span / (rise + 1 point)` to `rest x span / (rise - 1 point)`,
  counted from the newest sample. With a rise of 1 point or less the late end is open.
- **Reset.** The one stated last. A record with a reset and no share is an anchor. If the reset has passed and the window is
  weekly (`seven_day`, `seven_day_...`, `seven_day:...`), whole weeks are added and it is marked inferred. Otherwise unknown.
- **After a reset.** When a reset, stated or inferred, lies after the newest sample and not after `now`, the share belongs to
  the period that has ended. The state is stale until the next sample.

## States, the first match wins

| State | When |
|---|---|
| `USAGE_EMPTY` | a refusal is newer than every sample, and the reset it names is still ahead |
| `USAGE_STALE` | the newest share is older than 60 minutes or than the last reset; no forecast |
| `USAGE_EMPTY` | the share is 100% or more |
| `USAGE_NO_RATE` | too little time between the samples, or no sample at all |
| `USAGE_UNKNOWN_RESET` | a range, but no reset to compare it with |
| `USAGE_LASTS` | the range begins at the reset or later |
| `USAGE_MAY_EMPTY` | the reset lies inside the range, or the late end is open |
| `USAGE_EMPTIES` | the range ends before the reset |

## Tests

`usage_window_rate_test` has the hand-computed ranges, `usage_window_state_test` the states, the resets and the extremes.
