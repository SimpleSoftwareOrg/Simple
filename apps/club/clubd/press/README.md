# press

Takes one press from the page server (`POST /press`) and puts `press.asked` into Front. It answers when Front's book of presses knows the end.
It never decides about a right: the tool that runs does.

- `clubd_press_told(host, rules)` empties the places, clears `press_ask` and keeps the host and the rules, whose `is_on` is the switch (`PAGE_PRESS`). Without either, every press is refused.
- `clubd_press_ports(mono, random)` hands the monotonic clock and random source (`world->mono`, `world->random`) to `press_ask`.
- A number that is known gets its real answer for `at_once` presses, also when the button is off by then. No refusal says that nothing was changed.
- `is_on` is asked at each press. In the club it says no when the family is not in `PAGE_PRESS`, and when the page of the button is off (`PAGE_OFF`).
- `knowhow.read` runs at once as `PRESS_KIND_AT_ONCE`.
- `posting.approve` (when `posting` is on and `/posts` is not off) opens an in-memory question via `press_ask` (`outcome: "ask"`, `yes: "Approve for CHANNEL with the REAL bot"`, `no: "Not now"`, `wait_ms: 1500`) and writes nothing. `posting.schedule` and `notifications.mark_done` stay refused.
- On *Yes*, the fixed order is: switch and page on, person known, `press_person_waits`, `press_has_room`, then `screenasks_yes`, then `press.asked` (`kind = PRESS_KIND_ASKED`, question number, this request's person, held arguments and held `shown` hash). A push failure after the question is taken out answers `outcome: "unknown"`.
- On *No*, an open question ends with `{"outcome":"closed"}` and nothing is written. `next` answers like a gone question.
- One place for each place of the page server. The same number again is not posted again. A person whose last press still runs is asked to wait.
- A dropped press loses its place only. Its action runs on, and its end stands in the log.

Each look goes over the table of actions (4) and the book of presses once. The state is `PAGESERVE_PRESS_PLACES` places of fixed size plus `press_ask`'s fixed in-memory store.
The tests are in `apps/club/clubd/tests/page_press_test.c`, `page_press_ask_test.c` and `page_press_ask_edge_test.c`, because they need the whole program.

## Before posting.approve and posting.schedule are switched on

A press that is still under way when the person leaves the page must not be lost silently. The next page of that person says what became of it: done; refused, with the reason; or not known, look at the post.

This does not exist yet. Today `page/club.js` drops the answer when the person is on another page by then (`if (top() !== here) return`). It drops it too when a look of the same page finishes while the press is under way, for example after a locked phone comes back. For `knowhow.read` that is harmless, because the article still shows its button.

The state dump must know the book of presses. The page says "Done." from that book alone, so before a post is approved by a press, `press.book` becomes a compared class of `tools/dump/new` (number, person, outcome). Until then the dump only says that the book starts empty and compares nothing in it.

Until both are built and tested, `posting` does not go into `PAGE_PRESS` on a server that real people use.

The page needs a source for it that survives a reload. What the page may ask the book of presses (`lib/mod/press`) for is still to be decided. What the book holds today:

- The end of a press (done, refused, not known, waits), in a row of the person who pressed. The row is folded from the log, so it is there again after a restart; a press that was open at a restart ends as not known.
- No time limit on that row, and no promise either: the book has 256 rows for all people together (`FRONT_PRESS_BOOK`), and an ended press leaves, oldest first, when a new press needs its row. The `press.answered` event stays in the log.
- No reason for a refusal: `press.answered` carries the outcome only, and its `reason` must be 0.
- Not the post: the row keeps the family, the action and a digest of the arguments. `press_lookup` answers only one who already knows the press number, the arguments and the shown hash, and there is no look by person.
- Nothing about a press refused before `press.asked` was written, such as a *Yes* that came too late: it never enters the book.
