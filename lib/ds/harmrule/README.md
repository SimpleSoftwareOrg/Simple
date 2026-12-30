# lib/ds/harmrule

Is a processor or a disk too hot, and does a disk wear out or fail? Pure, whole numbers only, no clock: the time in seconds
comes with each look. It reads no sensor, chooses no limit for a machine and does not say how many days are left.

Each answer is a verdict and the value that caused it. **A number below 0 is not known; 0 is a value like any other.** An
unknown value never changes an answer, and something of which nothing is known is `HARMRULE_UNKNOWN`, never fine.

## Heat: `harmrule_heat_look`

| Answer | When, with `harmrule_processor_usual` (`harmrule_disk_usual`) |
|---|---|
| `HARMRULE_HOT` | above 90 (70) degrees C for 300 s |
| `HARMRULE_FINE` | at 85 (65) degrees or below for 300 s; also from the first known value until it is hot for the first time |
| the answer before | anything else, such as 86 to 90 degrees for any time |

Time counts only between two looks that follow each other, both known, on the same side (above the limit, cool, or in
between) and at most 120 s apart (`gap_s`). So missing values and missing looks are neither hot nor cool. They also do not
begin the count anew: the parts before and after a gap are added, however long the gap was. A look on another side begins
anew. A clock set back counts as no time.

## Wear: `harmrule_wear_look`

The first match wins:

| Answer | When, with `harmrule_wear_usual` |
|---|---|
| `HARMRULE_FAILING`, `HARMRULE_SPARE` | the spare is at its threshold or below |
| `HARMRULE_FAILING`, `HARMRULE_ERRORS` | the errors grew in two looks that are at most 7 days apart |
| `HARMRULE_WEARS_OUT` | the used life is 90% or more; back to fine when it is known to be below |
| `HARMRULE_FINE` | the used life is known and below |

- `HARMRULE_FAILING` stays, with its first cause, until the caller begins a new state for a new disk.
- **Grew** means one look with more errors than the last known number, however many more. The first known number is only the
  beginning, and so is a smaller one.

## What the caller keeps

One `harmrule_heat` for each sensor and one `harmrule_wear` for each disk, both begin as zeros, and the looks come in order.
Growth and `HARMRULE_FAILING` are remembered only in `harmrule_wear`: store it, also over a restart. Looks given again to a
state of zeros show only what is in them.

## Tests

| Rule | Carried by |
|---|---|
| Heat needs its whole time | `four_minutes_and_fifty_nine_seconds_is_no_heat`, `it_cools_for_five_minutes_five_degrees_below` |
| Not known is no time | `a_gap_in_the_samples_is_no_heat`, `missing_looks_are_no_time`, `the_parts_around_a_gap_are_added` |
| Failing stays | `a_failing_disk_stays_failing_after_a_good_sample` |
| Errors must grow, twice | `old_errors_that_do_not_grow_are_no_alarm`, `errors_that_grow_twice_in_seven_days_are_failing` |

`harmrule_fuzz` compares each answer with a second computation that keeps all looks and no state.
