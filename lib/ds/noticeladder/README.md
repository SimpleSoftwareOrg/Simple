# lib/ds/noticeladder

To whom an alarm goes next, and until when it waits there. Pure, whole numbers only, no state, no clock, no sending.

**A row** (`noticeladder_row`) names one to three steps, in any order, and the minutes at each: agent 1, lead 2, owners 3,
one named person 4. It is unused from its first 0 on. `noticeladder_row_ok` says no when it is empty or has a hole, a step
that is unknown or comes twice, 0 minutes before the last step, or a last step that is not the owners or a named person.
The minutes of the last step do not matter. Start values: agent 10, lead 30.

**An entry** says at which step it stands (0: nobody has it yet), since when, who can be reached now (a set of
`NOTICELADDER_TO_...`), whether its kind is `held` and whether real users are hurt. `noticeladder_next` answers:

| Move | When | `step` | `tell` | `until_s` |
|---|---|---|---|---|
| refused | the row is not good | 0 | nobody | 0 |
| stay | the time of this step is not over | as before | nobody | the end of the wait |
| go | else | the new step | who hears it now | the end of the new wait, 0 at the end of the ladder |
| end | the entry stands at the end of the ladder | as before | nobody | 0 |

- **R5, passing over.** Who cannot be reached is passed over at once, also in the middle of the wait. The last step is
  never passed over, so nothing ends without an addressee. Nobody goes back to who was passed over.
- **Users hurt.** All remaining steps are told at once, and the entry then stands at the last of them.
- **R14, held.** While the lead can be reached, a held kind ends there: owners and a named person do not hear of it, also
  when the row has them before the lead or does not name the lead. When no lead can be reached, `held` changes nothing.
  Held wins over users hurt.
- **A step taken stays taken.** Only a step that is not in the row begins at the first one. The lead of a held kind, in a
  row without a lead, goes on behind the agent.
- **Time.** A clock that went back counts as no time passed. Ends of a wait stop at the largest number.

**The caller**, after go, stores `step`, sets `since_s` to now and tells everyone in `tell`. It asks again at `until_s`, and
also when `reachable`, `held` or the facts change. A change of the entry changes neither `step` nor `since_s`. After a long
stop one call gives one step, and the next step gets its full time.

The numbers of the steps are for permanent events and never change. They are the same as in `lib/ds/noticerule`.

## Tests

| Rule | Carried by, in `noticeladder_test` |
|---|---|
| the waits, to the second | `nobody_solved_it_so_the_owner_hears_it_after_forty_minutes` |
| R5 | `an_ended_run_is_passed_over` |
| users hurt | `users_hurt_reaches_all_steps_at_once` |
| R14 | `a_held_kind_ends_at_the_lead`, `a_held_kind_without_a_lead_goes_on`, `a_kind_no_longer_held_goes_on` |
| a step taken stays taken | `a_change_does_not_start_the_ladder_again`, `nobody_is_told_again_at_the_last_step` |
| a good row | `a_row_without_a_person_at_the_end_is_refused`, `a_row_may_be_short_and_in_any_order` |
| time | `a_clock_that_goes_back_changes_nothing`, `the_largest_times_do_not_overflow` |

`noticeladder_fuzz` takes any bytes. It compares each answer with a second computation, a list of who can still hear of
the entry, and walks on: after at most three moves and one wait the ladder is at its end.
