# lib/view/landing

What the modules of `lib/mod/landing` read of each other: a module may read the state of another one, but may not depend on it. So the forms
of that state stand here, and the module that writes it takes them from here too. Pure: no clock, no files, no state, no allocation.

| Header | State | Written by | Read by |
|---|---|---|---|
| `landing_seats.h` | `landing.intake`: the changes on their way, their seats, their yeses and trials, and where each *latest* stands | `intake` | `order` |
| `landing_projects.h` | `landing.hands.projects` and `landing.order.projects`: the settings of each project | nobody, they come from the first state | `hands`, `order`, `builds` |

`intake_may_land(book, change)` is the one answer to "may this change land now": it has a seat, nothing holds it, no landing of its project is
open, its trial fits the *latest* of now, and all that have to agree do.

`intake_missing` says who has still to agree. A trial that does not know whether a file is protected counts as "an owner".

`intake_is_silent(book, project)`: three trials of a change brought no answer, and nothing of this project has answered since the first of them.
So nobody can say whether it is the change or the machine. A change that fitted once and only waits for a yes is not asked again, so it does
not count.

`tests/landing_seats_test.c`: each thing that is missing, alone, is enough for a no. The rest is tested in `lib/mod/landing/intake`.
