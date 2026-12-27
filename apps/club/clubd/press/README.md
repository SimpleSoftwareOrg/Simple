# press

Takes one press from the page server (`POST /press`) and puts `press.asked` into Front. It answers when Front's book of presses knows the end.
It never decides about a right: the tool that runs does.

- `clubd_press_told(host, is_on)` empties the places and keeps the host and the switch (`PAGE_PRESS`). Without either, every press is refused.
- A press is taken only for an action in Front's closed table (`front_press.c`) that runs at once. Today that is "I have read this".
- One place for each place of the page server. The same number again is not posted again. A person whose last press still runs is asked to wait.
- A dropped press loses its place only. Its action runs on, and its end stands in the log.

Each look goes over the table of actions (4) and the book of presses once. The state is `PAGESERVE_PRESS_PLACES` places of fixed size.
The tests are in `apps/club/clubd/tests/page_press_test.c`, because they need the whole program.
