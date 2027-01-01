# press

Takes one press from the page server (`POST /press`) and puts `press.asked` into Front. It answers when Front's book of presses knows the end.
It never decides about a right: the tool that runs does.

The memory of all presses is one `clubd_press_desk` (`clubd_press_desk.h`): the places, the event that is put together, the questions of `press_ask` and the
forms of `press_form`. The page's desk holds it, so it lives as long as the program; the package has no memory of its own. The context of the page server's
calls is this desk. `../clubd_page_held.c` has the short names without a desk, for the tests of the whole program.

- `clubd_press_desk_told(desk, facts)` empties the places, clears the questions and keeps the host and the rules, whose `is_on` is the switch (`PAGE_PRESS`). Without either, every press is refused.
- `clubd_press_desk_ports(desk, mono, random)` hands the monotonic clock and random source (`world->mono`, `world->random`) to `press_ask`.
- A number that is known gets its real answer for `at_once` presses, also when the button is off by then. No refusal says that nothing was changed.
- `is_on` is asked at each press. In the club it says no when the family is not in `PAGE_PRESS`, and when the page of the button is off (`PAGE_OFF`).
- `knowhow.read` runs at once as `PRESS_KIND_AT_ONCE`. It and every action with a form go through `../press_form`, which knows the fields, the right and the question.
- `posting.approve` (when `posting` is on and `/posts` is not off) opens an in-memory question via `press_ask` (`outcome: "ask"`, `yes: "Approve for CHANNEL with the REAL bot"`, `no: "Not now"`, `wait_ms: 1500`) and writes nothing. `posting.schedule` and `notifications.mark_done` stay refused.
- On *Yes*, the fixed order is: switch and page on, person known, `press_person_waits`, `press_has_room`, then `screenasks_yes`, then `press.asked` (`kind = PRESS_KIND_ASKED`, question number, this request's person, held arguments and held `shown` hash). A push failure after the question is taken out answers `outcome: "unknown"`.
- On *No*, an open question ends with `{"outcome":"closed"}` and nothing is written. `next` answers like a gone question.
- One place for each place of the page server. The same number again is not posted again. A person whose last press still runs is asked to wait.
- `clubd_press_desk_under_way(desk)` says whether a press still waits for its answer: one in a place, or one that is open in the book of presses although the
  person has left the page. Who exchanges the application waits until it says no. It ends by itself: an open press is closed as not known after its time.
  An open question does not count. It is lost, as at a restart: a *Yes* gets "This question is no longer open", and the button can be tapped again.
- A dropped press loses its place only. Its action runs on, and its end stands in the log.

The words of an end per action stand in `../press_words`; this package does not use them yet.

Each look goes over the table of actions (4) and the book of presses once. The state is `PAGESERVE_PRESS_PLACES` places of fixed size plus `press_ask`'s fixed in-memory store.
The tests are in `apps/club/clubd/tests/page_press_test.c` and `apps/club/clubd/tests/page_press_ask_*`, because they need the whole program.

## Before posting.approve and posting.schedule are switched on

A press that is still under way when the person leaves the page must not be lost silently. The next page of that person says what became of it: done; refused, with the reason; or not known, look at the post.

The book of presses (`lib/mod/press`) already keeps what is needed: the end, the arguments and what the tool said, for the person who pressed (`press_was`). The state dump prints them only with `DUMP_NEW_PRESS`. The page keeps a note of each press in the browser: number, person, time, address, and what the page may be called. It asks for the open ones with each look (`was=`). A note goes when its end was shown, after seven days, and when another person signs in; when the sign-in is over it loses the name and stays, because the end is still owed.

What the page may be called is a property of the button in its block, off unless set: `"named": true` keeps the title of the page, `"kind": "The case you had open"` keeps these fixed words. `tools/screenblocks.sh` refuses a button with neither, and `named` on anything but an article, so no name of a case, a guest, a person or a post and no sum of money gets into the browser's store. Without either the script itself says `The page you had open`.

What a person sees: at once `Not known yet. Asking again.`, or `Still at work. Wait a moment.` while the server has the press open; then the end, or after two minutes `Not known whether it was done. Look at the page.` On another page the notice says which page it was and leads there, with `OK` beside `Open`. On the page itself, and only for a press that is harmless twice (`HARMLESS` in `club.js`, today `knowhow.read`), it says `If the button is still here, press it again.` instead; when such a second press worked, the open note of the first goes. A press that counts twice, such as an approval, never ends another note. `tests/club_js_was_test.mjs` holds this.

`posting` does not go into `PAGE_PRESS` on a server that real people use until the same was tried with a post in a real browser: answer lost, page left, pressed twice.

What the book does not promise:

- It has 256 rows for all people together (`FRONT_PRESS_BOOK`), and an ended press leaves, oldest first, when a new press needs its row. The `press.answered` event stays in the log.
- A press that was open at a restart ends as not known.
- A press refused before `press.asked` was written, such as a *Yes* that came too late, never enters the book.
