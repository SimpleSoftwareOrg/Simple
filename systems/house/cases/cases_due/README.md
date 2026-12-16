# cases.due

The clock module of the case files (house system 6, `cases` slot 2; feature plan R-10, F537). On each `clock.tick` of
the cases subsystem it counts, for the local days since the last tick (today only on the first), the open case actions
that fell due and, for the club nights since the last tick (tonight only on the first), the door bans whose first night
starts and the door bans whose last night is over, of kept cases and profiles. It raises at most one `notify.raise` of
each kind and asks for the next tick one minute after the next local midnight or local noon (`clock.wake`), whichever
comes first: actions fall due at midnight, bans start and end at noon, as the door list of `cases.ask` does.

| Kind (Front `notify`) | Title | Subject |
|---|---|---|
| `NOTIFY_KIND_CASE_DUE` 0x1101 | `A case action is due` | the local day |
| `NOTIFY_KIND_BAN_STARTS` 0x1102 | `A door ban starts` | the night that starts |
| `NOTIFY_KIND_BAN_ENDED` 0x1103 | `A door ban has ended` | the first night without it |

A raise carries no case content: no case, profile, alias or text, only the kind, the date and the title. Staff read the
details with the `cases` tools, which decide and audit each call. The raise is the slot entry `notify.raise`, resolved
to `house.foreign` index 17 and routed House to Front (`apps/club/app/club_house_routes.h`).

Selector `cases.due` (16 bytes): the last day and night ticked, the ticks and the raises folded. It reads `cases.book`,
`cases.people` and `cases.actions`. Local days and nights follow `eutime` (Sofia, with summer time; a night runs from local
noon to the next local noon). The dates and the wake come
from the step's wall time (`time_us` of the tick's head), not from the tick's `at_s`, which counts the host clock; a
tick of unknown time raises nothing and asks again in a minute.

## Tests

`cases_due_test` pins the dates and the wake around midnight and noon, also on both nights when summer time changes, a
one-night ban with an action due the next day through its three ticks, the counts (an undone action due in the window, ban starts and ends, erased
cases and profiles left out), a first tick, a tick after missed days, a second tick on the same day, a tick of unknown time and the fold. Its ticks
carry a host-clock `at_s` and a wall `time_us`, as the runtime's do.
