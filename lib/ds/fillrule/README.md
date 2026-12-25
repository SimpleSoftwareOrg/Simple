# lib/ds/fillrule

Is a disk about to be full? It says so while there is still time to make room. Pure, whole numbers only, no clock: the time
is part of the reading. Sizes are bytes, times whole seconds.

The caller keeps one `fillrule` (3,120 bytes, begins as zeros) for each disk and calls `fillrule_look` with each reading:
time, free space, size and floor. `fillrule_usual_floor` gives the start value: a tenth of the size, at most 50 GB.

## The answer: the first match wins

| Answer | When |
|---|---|
| `FILLRULE_UNKNOWN` | the size is 0 or more is free than the size. Nothing is remembered |
| `FILLRULE_LOW` | free space is below the floor, or 0. It stays until free space is a tenth of the floor above it. It needs no forecast |
| `FILLRULE_FILLS` | the long look has reached the floor within 12 hours at every reading for ten minutes, or the short look has the disk full within 6 hours |
| `FILLRULE_FINE` | free space is a tenth of the floor above it, the long look is known and beyond 18 hours, and the short look was not near for 30 minutes |
| the last answer | otherwise. A new disk begins as *fine* |

`full_s` is the time when free space is 0, not when the floor is reached: at the pace of the short look while that one is
near, else of the long one. It is 0 without a loss or a forecast, and at most `UINT64_MAX`.

## The pace

A reading becomes a sample when the last one is at least 3 minutes old; the last 128 are kept. The pace is the **middle** of
the changes per second between samples, of an even number the lower one. The mean would raise an alarm for one large file.
A change to more free space counts as no loss.

The long look takes the last 6 hours, the short one the last 30 minutes. Each needs at least 3 changes, and both need samples
over at least 30 minutes. So the short look needs samples at most 10 minutes apart: read more often than that, because one
second more leaves it without an answer.

Another size, or a clock that went back, begins anew: all samples and the last answer are forgotten.

## What to expect

- After a calm time a loss counts when it holds for more than half of the window. With a sample every 3 minutes, one that
  fills the disk within 6 hours is reported after about 18 minutes, a slower one after about 3 hours; then hours are left.
- The same holds the other way. After somebody made room, *fills* or *low* can stay for up to about 3 hours, when the old pace
  would still reach the floor within 18 hours.
- A disk that stopped filling a little above its floor stays reported until somebody makes room.

## Tests

| Rule | Test |
|---|---|
| 12 hours, ten minutes | `a_steady_loss_warns_about_twelve_hours_before`, `one_good_look_begins_the_ten_minutes_anew` |
| the middle, not the mean | `one_big_file_is_no_warning`, `of_two_middle_changes_it_is_the_lower` |
| the short look | `a_sudden_loss_warns_at_the_sixth_look`, `the_short_look_ends_at_six_hours` |
| back to *fine* | `a_warning_does_not_flicker`, `thirty_quiet_minutes_end_the_word`, `a_disk_just_above_the_floor_stays_reported` |
| begins anew | `another_size_begins_anew`, `a_clock_set_back_begins_anew`, `a_clock_set_back_forgets_the_short_look` |
| *low* | `low_warns_without_any_forecast`, `low_goes_away_ten_percent_above_the_floor` |

`fillrule_fuzz` compares each answer with a second computation that keeps all readings and sorts the changes.
