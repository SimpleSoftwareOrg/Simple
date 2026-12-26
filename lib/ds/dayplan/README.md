# lib/ds/dayplan

What will probably be ready today, and what holds up the rest. `dayplan_lay` lays the works one after the other into the
free places and gives at most ten rows. Pure, whole numbers only, no state and no clock: the caller gives the time and the
room to work in (`dayplan_table`, 6,168 bytes, never on the stack; it needs no content before and means nothing after).

| Field | Meaning |
|---|---|
| `works` | in the order of their importance; the caller has ordered them, for example with `lib/ds/levelrule` |
| `runs_left` | runs still needed, with the one that is going now. They follow each other |
| `run_ms`, `agent_ms` | time and agent time of one run, or `DAYPLAN_NO_FORECAST`. A build has `agent_ms` 0 |
| `ran_ms` | only for a running work: how long the present run goes already |
| `free_places` | places free now, all machines together. The place of a running work is not in it; it comes free at its end |
| `agent_left_ms`, `reset_ms` | what is left until the reset. `DAYPLAN_NO_TIME`: the reset is not known |
| `work` in a row | the place in `works`: the caller finds his item there |

- **How it lays.** Now, at each end and at the reset the works are asked in their order, and each that can start starts. A
  later work may pass one that waits.
- **Rather early than late.** The caller gives the careful value of the forecast, not the middle one. Without a forecast of
  time or agent time a row has neither start nor end (`DAYPLAN_NO_TIME`), and the work keeps its place for the whole plan.
  The same holds for a run that already takes as long as its careful value.
- **Holder:** the last thing that stopped the work: a machine (no free place), an account (its need is more than what is
  left, and the reset is ahead) or a person. The account is asked first. `DAYPLAN_NOTHING`: it runs, or can start now.
- **Works for a person** come last, without a time, and take nothing.
- **Agent time:** a work needs that of all its runs at its start. Running works take theirs first. An unknown one takes all
  that is left, and needs more than nothing. From the reset on nothing is limited: a second reset is not seen.
- **Limits.** With more than 256 works the answer is false and has no row. Any place is good for any work: marks, speed and
  room of a machine are not seen.
- It says nothing about "today": the caller compares the end with the end of his day.

## Tests

| Test | Covers |
|---|---|
| `dayplan_rows_test` | places, order and number of the rows, missing forecasts, running works, largest values |
| `dayplan_account_test` | agent time at its edges, the reset, unknown agent time |
| `dayplan_random_test` | 2,000 random days against a second plain computation that walks through each millisecond; 256 works twice |
| `dayplan_fuzz` | the same second computation on any small day; order and times of the rows on any values |
