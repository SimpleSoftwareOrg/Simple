# press

Pure event-sourced module that turns `press.asked` into `call.request_<n>` and settles each press with one `press.answered`.

## Events and arguments

- `press.asked`: 96 fixed bytes plus a text tail up to 65,408 bytes. The module currently accepts at most 4,096 argument bytes; a longer text goes as a blob and only its digest into the arguments.
- `press.answered`: 32 fixed bytes, no tail. Outcomes: 1 done, 2 refused, 3 not known, 4 waits.
- `conn` has bit 63 set, `starts` (1 to 2,147,483,647) in bits 32 to 62, and a counter in bits 0 to 31. `lib/drv/socket/src/socket_accept.c` and `lib/drv/uistream/src/uistream_session.c` leave bit 63 clear while `starts` is under 2^31.
- A number or a `conn` that is already in the book, or an event failing the module checks (zero number, bad `conn` bit or `starts`, tail length mismatch, arguments above 4,096 bytes), is passed over with no call and no new row.

## Answer 4 (waits)

Outcomes 1 to 3 are final. Outcome 4 means still waiting, never done, and counts as answered for capacity and restart rules (it does not stay open and stays 4 across restarts). In version 1 nothing ends a 4 and `press` knows no way for it. At most one final answer may follow a 4, never two; its way is still open (it would be a new entry in the `press` catalog, never a change to these two).

## Limits and book rules

- Open cap: parameter of the instance, 1 to 64 (`EV_MAX_MOST`). When full, a new press gets no call and no event, and `press_has_room` returns false (`press_full_message` returns `"Too many presses are still open. Wait a moment and try again."`).
- Book cap: parameter of the instance, from open cap to 256. An open press never leaves the book; it ends by `call.reply`, timeout (`clock.tick`, default 60 seconds), or `rt.started` (outcome 3). An answered press, including a 4, leaves oldest first by insertion order when a new press needs the slot.
- `press_lookup` returns the status only for the matching person; for any other person (or person 0) it returns unknown.
- Timeout is counted strictly by `clock.tick` (`fresh` clears on the first tick, then `left_s` decrements by `1 + missed`). Wall clock time is never read.
- Family and action numbers in a table are written by hand, never counted, never reused, and never moved. A retired number stays reserved as retired.

## Loop bounds

There are no nested loops in `press`:

- `press_number_nonzero`: bounded by `PRESS_NUMBER_BYTES` (16).
- `press_answered_sound`: bounded by `PRESS_ANSWERED_RESERVED_BYTES` (6).
- `press_find_number`, `press_find_conn`, `press_pick_slot`, `press_book_on_tick`, `press_book_on_started`, `press_on_tick`, `press_on_started`: bounded by `book_cap` (at most 256). `press_on_tick` and `press_on_started` emit at most `PRESS_OPEN_MAX` (64).
- `press_find_rule`: bounded by `row_count` (at most `PRESS_TABLE_MAX`, 256).
- Argument copy (`memcpy`): bounded by `PRESS_ARGS_NOW_MAX` (4,096).
