# lib/ds/noticesend

Whether a message goes to a person's phone now, with or without sound, or when to ask again. Pure, whole numbers only, no
state, no clock, no time zone, no text. `noticesend_usual` gives the start habits: night 23:00 to 08:00, silent messages at
08:00, 13:00 and 18:00, sounds on.

Times: `..._s` are seconds of UTC, 0 means never. `..._local_min` are minutes on the person's own clock, day x 1440 + minute of
the day. Each open entry is in one group (*news* that is not "at once by day" is in none):

| Group | Entries |
|---|---|
| `loud` | *now*, in no message yet |
| `again` | *now*, sounded at most once, nobody looked. `again_s`: when the **oldest** was in its first message |
| `quick` | in no message yet, of a kind "at once by day" |
| `calm` | the other *for you*, in no message yet. `calm_local_min`: when the **oldest** came |
| `told` | was in a message and needs nothing more |

| Answer | Meaning |
|---|---|
| `NOTICESEND_SEND` | send `count` (all open entries), with `sound` or without. `too_many`: a third sound in 12 hours, report it |
| `NOTICESEND_WAIT` | ask again at `until_s` or `until_local_min`, whichever comes first (0: none), and when an entry changes |
| `NOTICESEND_REFUSED` | a minute in the habits is above 1439 |

| Rule | Test |
|---|---|
| At night nothing goes out (R9); it is in the first message of the morning. Equal ends: no night | `nothing_sounds_at_night`, `a_night_of_forty_entries_is_one_message` |
| `loud` goes at once with sound; `again` sounds once more after 15 minutes | `the_same_cause_sounds_once_more_after_fifteen_minutes`, `the_oldest_cause_decides_when_it_sounds_again` |
| After two sounds in 12 hours a cause joins the second one, silent, when that is under 10 minutes old; else it sounds as `too_many` | `a_third_cause_joins_a_message_under_ten_minutes_old`, `a_third_sound_is_told_as_too_many_and_still_sent` |
| `quick` goes at once, silent, at the earliest 2 minutes after the last message | `more_mockups_are_joined_for_two_minutes` |
| `calm` goes at the next of the three times, or earlier with another message. What came in that very minute waits for the next time | `a_calm_entry_waits_for_the_next_time` |
| A time in the night counts as the end of the night | `a_time_in_the_night_moves_to_its_end` |
| With sounds off all is silent, and `again` waits for nothing | `with_sounds_off_it_is_sent_once_and_silent` |
| When the seconds of UTC were set back, `loud`, `again` and `quick` do not wait for hours | `a_clock_set_back_silences_nothing` |
| A time that the clock shows twice sends no entry twice, one that it skips loses nothing | `the_hour_that_comes_twice_sends_once`, `the_missing_hour_loses_no_message` |

`calm` is measured on the person's own clock: when that was set back, it waits for the first sending time after `calm_local_min`.

## What the caller does

After each `NOTICESEND_SEND`, in this order:

1. `calm` and `quick` go to `told`.
2. Only with `sound`: what is in `again` goes to `told`, it has sounded twice.
3. `loud` goes to `again`. `again_s` becomes now when `again` was empty at this moment, else it stays.
4. `message_s` = now; with `sound` also `sound_before_s` = the old `sound_s`, then `sound_s` = now.

Step 3 before step 2 would lose the second sound. Who looks at an entry moves it to `told`, who closes it takes it out; when the
oldest one leaves `again` or `calm`, the caller gives the time of the next oldest.

`until_local_min` becomes UTC so that it is never late by a minute: `at = now_s - now_s % 60 + (until_local_min - local_min) * 60`, 3,600
less when `eutime_offset_s` at `at` is larger than now, and at least `now_s + 60`. On the day of a clock change that can be too
early: the answer is `NOTICESEND_WAIT` again. Not with `eutime_local_to_utc`, which gives the first of two equal times, and that
one can be over.

`noticesend_day_test` also asks for each minute of a day, once each minute and once only at the named times, and compares with a
plain model. `noticesend_fuzz` takes any numbers and checks the answer against the night, the groups and the two times.
