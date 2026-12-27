# press

Pure event-sourced module that turns `press.asked` into `call.request_<n>` and settles each press with one `press.answered`.

## Events and arguments

- `press.asked`: 96 fixed bytes plus a text tail up to 65,408 bytes. The module currently accepts at most 4,096 argument bytes; a longer text goes as a blob and only its digest into the arguments.
- `press.answered`: 32 fixed bytes, no tail. Outcomes: 1 done, 2 refused, 3 not known, 4 waits.
- `conn` has bit 63 set, bit 62 always clear (both together mean a look, `rows_looked` in `lib/view/rows`), `starts` (1 to 1,073,741,823) in bits 32 to 61, and a counter in bits 0 to 31. `lib/drv/socket/src/socket_accept.c` and `lib/drv/uistream/src/uistream_session.c` leave bit 63 clear while `starts` is under 2^31.
- A conn of a press goes only into call.request, call.asked, call.reply and events that copy a ticket.
- A number or a `conn` that is already in the book, or an event failing the module checks (zero number, bad `conn` bit or `starts`, tail length mismatch, arguments above 4,096 bytes), is passed over with no call and no new row.

## Answer 4 (waits)

Outcomes 1 to 3 are final. Outcome 4 means still waiting, never done, and counts as answered for capacity and restart rules (it does not stay open and stays 4 across restarts). In version 1 nothing ends a 4 and `press` knows no way for it. At most one final answer may follow a 4, never two; its way is still open (it would be a new entry in the `press` catalog, never a change to these two).

## Rules for an application that uses it

- A `press.asked` without a `press.answered` can stay in the file for good, after a time on an older program. Read it so: no `call.request` with its `conn` means the action was never called; with one, the outcome is not known.
- `press.asked` and `press.answered` stand at the end of the catalog of their system, and are never routed into another system.
- Outcome 2 (refused) is only for tools whose error answer means that nothing was changed; only such a tool gets a press. The list of actions with a press is closed, and each has a test that every error answer leaves the state as it was.

## Limits and book rules

- Open cap: parameter of the instance, 1 to 64 (`EV_MAX_MOST`). When full, a new press gets no call and no event, and `press_has_room` returns false (`press_full_message` returns `"Too many presses are still open. Wait a moment and try again."`).
- `press_person_waits` tells whether a person has a press that is still at work. Who takes presses asks it before a new one: a cut line ends nothing here.
- Book cap: parameter of the instance, from open cap to 256. An open press never leaves the book; it ends by `call.reply`, timeout (`clock.tick`, default 60 seconds), or `rt.started` (outcome 3). An answered press, including a 4, leaves oldest first by insertion order when a new press needs the slot.
- `press_lookup` returns the status only for the matching person; for any other person (or person 0) it returns unknown. The row keeps family, action and a mark (the first 16 bytes of a SHA-256) of the arguments and of `shown`: the same number with another action, another thing or another shown version is refused, never "done".
- `book_cap` and `open_cap` of an instance are never lowered: a replay of an older log would pass over presses that were taken.
- The end of a wait is a second of the record (`clockwake_end` on `press.asked`); the first `clock.tick` at or after it answers 3, however rare the ticks are. While a press is open the module asks for its tick with `clock.wake` (`press_clock_probe`). Ticks without a time end nothing and are asked for again after 60 seconds; a clock set back before the press (one second across the second of the press is enough), or a press recorded without a time, ends the wait at the next tick with a time.
- Family and action numbers in a table are written by hand, never counted, never reused, and never moved. A retired number stays reserved as retired.

## Loop bounds

There are no nested loops in `press`:

- `press_number_nonzero`: bounded by `PRESS_NUMBER_BYTES` (16).
- `press_answered_sound`: bounded by `PRESS_ANSWERED_RESERVED_BYTES` (6).
- `press_find_number`, `press_find_conn`, `press_pick_slot`, `press_book_on_started`, `press_on_tick`, `press_on_started`, `press_need_rows`: bounded by `book_cap` (at most 256). `press_on_tick` and `press_on_started` emit at most `PRESS_OPEN_MAX` (64).
- `press_find_rule`: bounded by `row_count` (at most `PRESS_TABLE_MAX`, 256).
- Argument copy (`memcpy`): bounded by `PRESS_ARGS_NOW_MAX` (4,096).
