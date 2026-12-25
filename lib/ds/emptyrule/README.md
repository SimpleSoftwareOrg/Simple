# lib/ds/emptyrule

Will an account be empty before its planned work is done? Pure, whole numbers only, no clock: the caller gives `now`. Each
limit window of an account (a week, five hours) is asked alone.

Shares are in parts per million of one whole window; 1,000 are one per mille. Times are in milliseconds.

## What is compared

The forecast says when the limit ends at the present pace. The planned work goes on at that pace too, so it is done too late
exactly when it needs more than what is left. Work that goes faster than today's pace is not seen.

`emptyrule_judge` is the answer of one look. The first match wins:

| Answer | When | `fits_ppm` |
|---|---|---|
| cannot tell | the forecast is stale; the used share is not known and the window not `empty`; the reset is not known or not after `now`; there is work, and no piece of it is known | 0 |
| enough | the work needs at most what is left, also without a pace | all of the work |
| cannot tell | the early end is not known, and the window is not empty | 0 |
| enough | the early end is at the reset or later: the limit comes back before it is missed | all of the work |
| will be empty | the late end is known and before the reset, and at most half of the pieces are guessed | what is left |
| may be empty | everything else | what is left |

- The two ends are in the answer only for *may* and *will*. They come from the forecast and may lie a little before `now`. For
  a window that is empty already both are `now`. `reset` is known whenever it is after `now`.
- **Work nobody knows** counts with the middle one of the known pieces, of two in the middle the lower. `guessed` says how
  many. More than half guessed is at most *may be empty*, also for a window that is empty already.
- `needed_ppm` is the whole work; a sum too large for 64 bits is `UINT64_MAX`. It is 0 when no piece is known.

## Two looks: `emptyrule_look`

The caller keeps one `emptyrule_state` for each window of each account; it begins as zeros. Another answer is shown when it
comes in two looks in a row; until then the last one stays whole, with its old figures. New figures of the same answer are shown
at once. **One exception:** *cannot tell* takes *enough* back at once, so doubt is never shown as *enough*. A new
account says *cannot tell* at its first look.

## What the caller copies

From `usage_forecast` (`tools/lake/usage/window`): `early_end`, `late_end`, `reset`, `used_known` and `used_ppm`; `stale` for the
state `USAGE_STALE`, `empty` for `USAGE_EMPTY`. Without `used_known` a share of 0 would look like an unused window. `needs` has
one row for each planned piece, for example from `sharesplit_expect`; without work `count` is 0 and `needs` may be NULL.

It measures nothing, does not judge the pace against a goal (`lib/ds/paceline`) and moves no work.

## Tests

`emptyrule_judge_test` has hand-computed cases for each row of the table, at its edge, and the largest numbers;
`emptyrule_look_test` has rows of looks. `emptyrule_fuzz` compares four looks at any numbers with a second computation, which
sorts the known pieces and adds in 128 bits.
