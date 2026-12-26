# lib/ds/paceline

Is an account used too fast, too slowly or just right, and may one more run start? Pure, whole numbers only, no clock: `now`
is an argument. Shares are in parts per million (10,000 are one point), times in microseconds.

A `paceline_reading` is one sample of one limit window: used share, pace, reset and length. It is **fresh** when the share and
the reset are known, the reset is ahead, and the sample is at most 60 minutes old, not from the future and not older than the
window itself. A window is at most 100 days long.

## Forecast: `paceline_forecast_of`

Used + pace x time from the sample to the reset, not cut at 100%. So it stands still until the next sample. Without a pace or
a fresh reading it is not known, and never a guess. What 64 bits cannot multiply is `UINT64_MAX`.

## Pace: `paceline_follow` (rule agents-R12)

| Answer | When |
|---|---|
| `PACELINE_FAST`, `PACELINE_SLOW` | the forecast is more than 10 points above or below the goal, without a break for longer than one hour |
| `PACELINE_FITS` | otherwise; a fast or slow pace is taken back when the forecast is within 8 points of the goal or on its other side |
| `PACELINE_UNKNOWN` | the forecast is not known |

The caller keeps the `paceline_state` (24 bytes, begins as zeros), one for each window, and calls with each new sample and
also when none came. The hour begins with the call that first saw the forecast so far away. An unknown forecast, or more than
60 minutes between two samples, clears the state: the hour begins anew, and until it is over the pace fits.

## One more run: `paceline_may_start`

The first match wins:

| Answer | When |
|---|---|
| `PACELINE_START_STOPPED` | the owner's word is `stop` |
| `PACELINE_START_LIMITED` | the vendor gave a limit answer and its reset is still ahead, whatever the share says (rule agents-R14) |
| `PACELINE_START_UNKNOWN` | the reading is not fresh, or the word is `slow` and the pace is not known. Neither yes nor no: the caller decides |
| `PACELINE_START_TOO_FAST` | the word is `slow` and the forecast is above the goal |
| `PACELINE_START_NO_ROOM` | used + reserved + expected > allowed now |
| `PACELINE_START_NOW` | none of these |

- **Allowed now** = goal x elapsed part of the window + 10 points, at most the goal less a reserve of 5 points. Work that ends
  something `begun` may use the reserve; for `slow`, `stop` and the line it counts like any other run.
- **In the last 6 hours before the reset**, and with the word `run`, only the goal counts. A window shorter than 6 hours is
  always in its last hours: give it an `open_us` of its own if the line shall count there.
- `more` changes nothing but `more_wanted` in the answer. An unknown word counts as no word.
- **The caller keeps the newest limit answer.** One without a reset closes until the reset of the window it fell into, as the
  reading states it; an old reading is enough for that. If that is not known either, or the answer came at or after that
  reset, it closes for one length of the window, counted from the answer.

All numbers are fields of `paceline_rule`; `paceline_usual` gives the start values, with a goal of 100%. A goal above 100%
counts as 100%.

## Tests

`paceline_forecast_test`, `paceline_pace_test` and `paceline_start_test` cover each rule at its edge. `paceline_fuzz` takes any
numbers, compares forecast and start with a second computation in 128 bits, also at the last share that is allowed and the one
after it, and checks that a lower share never gets a no where a higher one gets a yes.
