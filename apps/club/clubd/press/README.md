# press

Takes one press from the page server (`POST /press`) and puts `press.asked` into Front. It answers when Front's book of presses knows the end.
It never decides about a right: the tool that runs does.

- `clubd_press_told(host, rules)` empties the places, clears `press_ask` and keeps the host and the rules, whose `is_on` is the switch (`PAGE_PRESS`). Without either, every press is refused.
- `clubd_press_ports(mono, random)` hands the monotonic clock and random source (`world->mono`, `world->random`) to `press_ask`.
- A number that is known gets its real answer for `at_once` presses, also when the button is off by then. No refusal says that nothing was changed.
- `is_on` is asked at each press. In the club it says no when the family is not in `PAGE_PRESS`, and when the page of the button is off (`PAGE_OFF`).
- `knowhow.read` runs at once as `PRESS_KIND_AT_ONCE`.
- `posting.approve` (when `posting` is on and `/posts` is not off) opens an in-memory question via `press_ask` (`outcome: "ask"`, `yes: "Approve"`, `no: "Not now"`, `wait_ms: 1500`) and writes nothing. `posting.schedule` and `notifications.mark_done` stay refused.
- On *Yes*, the fixed order is: switch and page on, person known, `press_person_waits`, `press_has_room`, then `screenasks_yes`, then `press.asked` (`kind = PRESS_KIND_ASKED`, question number, this request's person, held arguments and held `shown` hash). A push failure after the question is taken out answers `outcome: "unknown"`.
- On *No*, an open question ends with `{"outcome":"closed"}` and nothing is written. `next` answers like a gone question.
- One place for each place of the page server. The same number again is not posted again. A person whose last press still runs is asked to wait.
- A dropped press loses its place only. Its action runs on, and its end stands in the log.

Each look goes over the table of actions (4) and the book of presses once. The state is `PAGESERVE_PRESS_PLACES` places of fixed size plus `press_ask`'s fixed in-memory store.
The tests are in `apps/club/clubd/tests/page_press_test.c`, `page_press_ask_test.c` and `page_press_ask_edge_test.c`, because they need the whole program.
