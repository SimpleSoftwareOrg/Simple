# `system`: the club's own program as facts

Six tables of facts and the functions that write them, for the page "System" of the owners. Pure: the caller hands in `system_card_facts`.

| Read | Row and lists |
|---|---|
| `system.now` | running since and last stop (only when every day of request times could be read), when the day of the figures began; `alarms` that are open, the `last` one that is over |
| `system.requests` | today: count, failed, usual answer, slow ones; `days` (the 7 before today), `parts` of the time in percent |
| `system.slowest` | a row for each of the 10 slowest |
| `system.outside` | waits for other services: this hour, today, the longest, each only when the program was awake for over 100 ms at once; `services` with their last answer |
| `system.room` | the event file, `days` it grew |
| `system.tables` | a row for each of the 10 fullest tables, from 60 percent on |

- **Today is not a day in `days`.** It is not over, so it stands in the row itself, with the state `running`. A day that is not whole says so and has no figures.
- **Not known is never 0.** The cell is missing, so the page gets `null`.
- **A day whose file cannot be read** is named by `system.now` (`unread_day`, `unread_count`) and has no figures; the other days keep theirs. Is it today, the state is `unread`.
- A day goes from 00:00 to 24:00 UTC, as the sums of `lib/io/reqtime` do.
- Words that people read stand in the documents. A table has a state for what it holds (`system_card_thing`); what is not in the list is `other` with its internal name.
- Who may read them is decided in `systems/front/shared/front_watch` (owners, not the login that only looks) and once more in `face_collect_system`.
