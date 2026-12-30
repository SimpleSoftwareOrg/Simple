# front.notify catalog

The subsystem catalog of the `notify` subsystem of the `front` system of the club application (slot 2 of Front, scope 2,
kinds from 8192; `plan/wave5/port.md` sections 4.1, 4.5 and 4.7, decisions D7, D13, D34, D36, D40 and D50, rulings T1
and AE1). It is the contract the three modules of `notify` are built on: `alerts` (state and handlers of the raise and
of the mark-done), `notify_ask` and `notify_view`. It lists no library: Front's `notify` has no tick, no `declare.rows`
and no `call.unwrap`, its `ask` handles `mcp`'s `call.request_4` and its view emits `mcp`'s `call.reply` (host D36), and
its tool rows are in Front's table (`systems/front/system`), so this catalog holds no tool rows.

The old family `notify` is the subsystem's only old event module, so its names stay (D34). Every "when" field left the
payloads (section 4.10): `raised_utc` of the raise and of `opened`, and `done_utc` of `done`; the head time of the record
is the time. A fixed part with a tail is a multiple of 8 bytes, so `notify.done` is 16 bytes (six reserved bytes). The old `notify.put_note` and `notify.note_set` are gone: a note is the tail of `notify.mark_done` and of
`notify.done` (section 7.2, text joins). The title, a NUL-padded 32-byte field before, is a text tail.

| Index | Kind | Entry | Border | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `NOTIFY_RAISE` 8192 | `notify.raise` | external | 32 (`notify_raise`) | title: 32 |
| 1 | `NOTIFY_OPENED` 8193 | `notify.opened` | external | 32 (`notify_opened`) | title: 32 |
| 2 | `NOTIFY_REJECTED` 8194 | `notify.rejected` | external | 24 (`notify_rejected`) | none |
| 3 | `NOTIFY_REFUSED` 8195 | `notify.refused` | internal | 8 (`notify_refused`) | none |
| 4 | `NOTIFY_DONE` 8196 | `notify.done` | internal | 16 (`notify_done`) | note: 160 |
| 5 | `NOTIFY_MARK_DONE` 8197 | `notify.mark_done` | internal | 40 (`notify_mark_done`) | note: 160 |
| 6 | `NOTIFY_ANSWERED` 8198 | `notify.answered` | internal | 56 (`notify_answered`) | text: 4,096 |
| 7 | `NOTIFY_IMPORTED_CALL` 8199 | `notify.imported_call` | internal, recorded only | 8 (`notify_imported_call`) | none |
| 8 | `NOTIFY_WATCH_BEGAN` 8200 | `notify.watch_began` | external | 32 (`notify_watch`) | subject: 48 |
| 9 | `NOTIFY_WATCH_OVER` 8201 | `notify.watch_over` | external | 32 (`notify_watch`) | subject: 48 |

`notify.watch_began` and `notify.watch_over` are decisions made from a measurement (rule R2 of `docs/measurements.md`): something about the running
program got worse, or is well again. They come in from the driver and hold the number that decided, the limit it was held against, and the first
12 hexadecimal digits of the program that ran. The measurements themselves are never here. `rule` 1..7 is slow requests, long turns, waiting for
outside, offline, growth of the event file, room in a table, failed requests; only "room" has a subject, the name of the table.
`notify_watch.h`, `notify_watch.c` hold the two; `watchrules` decides, `watchbook` keeps.

`notify.raise`, `notify.opened` and `notify.rejected` are the entries the raising systems (Venue, Money and Outside)
list in their foreign catalogs: the raise goes to Front, the two answers come back (D13, D40). Every raise is answered
in its step by `opened` or by `rejected`, which carries the pair (kind, subject) the raiser's pending mark names. Ruling
BC1: `notify.rejected` answers a refused raise only and has no request field; a refused mark-done or put-note is Front's
own internal `notify.refused`, which no raiser receives, and the caller gets its reply through `notify.answered`.

## Ranges

| Entry | Field | Range |
|---|---|---|
| raise, opened | `kind` | 0x0601..0x1103 (the seventeen kinds below lie inside; the module knows the exact set; F537 widened it from 0x1005) |
| raise, opened | `title_bytes` | 1..32 |
| raise, opened | `night` | 0..2,147,483,647 (the old check: not negative) |
| raise, opened | `amount_cents`, `subject` | any value (a subject all zero is refused by the module, as `notify_raise_ok` did) |
| rejected | `kind` | 0x0601..0x1103 |
| refused | `request` | 1 mark-done, 2 put-note (old stored refusals only) |
| rejected | `reason` | 1..9: 1 bad field, 9 list full (the raise answers; the old codes 1 to 8 are shared with `refused`) |
| rejected | `notification`, `subject` | any value (a raise has no notification: the module sets 0) |
| refused | `reason` | 1..8: the old codes (bad field, unknown, notes full, not done, no note, note order, note length, note done); `notification` any value |
| done | `notification` 1..2,048, `person` 1..4,294,967,295, `note_bytes` 0..160 | |
| mark_done | `notification` 1..2,048, `note_bytes` 0..160 | and the 32-byte `call_request` of host 11.1 |
| answered | `notification` 0..2,048, `from_day` and `to_day` 0..2,147,483,647 (the old defaults 0 and `INT32_MAX`), `offset` 0..2,048 | |
| answered | `outcome` 1..5 (read, changed, unchanged, refused, bad arguments), `reason` 0..9 (0: the internal-failure text of a refused outcome), `show` 0..3 (none, open, done, all), `note_given` 0..1, `text_bytes` 0..4,096 | |
| imported_call | any value (the converter's record, nothing consumes it) | |

The kinds of a raise, by raising system (values from `systems/club/notify/alerts`, fixed by `plan/wave3.md` section 8 and
`plan/wave4.md` section 10): Venue `staff` 0x0601 labour finding, 0x0602 schedule unapproved, 0x0603 coverage; Money `bank`
0x0C01 payment overdue, 0x0C02 card gap, `invoices` 0x0E01 invoice unpaid, `books` 0x1001 statement missing, 0x1002 fiscal
missing, 0x1003 unmatched, 0x1004 month open, 0x1005 closed changed; Outside `viva` 0x0D01 adapter failing, `icash` 0x0701 not confirmed by iCash. 0x0D01 lies
inside the range, so the range holds all twelve. F537 adds House `cases.due` 0x1101 case action due (subject: the local
day), 0x1102 door ban starts and 0x1103 door ban ended (subject: the club night, noon to noon), so the range now ends at
0x1103 and holds sixteen; a range only widens, so stored records stay valid. F556 adds 0x0B01 table filling up, which any
system raises for a table of its own; it lies inside the range.

The subject of 0x0B01 is `notify_filling`, 16 bytes:

| Bytes | Field | Values |
|---|---|---|
| 0..3 | `places` | how many entries the table can hold, at least 1 |
| 4..5 | `table` | the number of the table, at least 1; a number is never used for another table |
| 6 | `percent` | 80 or 95 |
| 7..15 | `reserved` | 0 |

The title names the table, as in "Notifications 80% full". A subject is raised once, ever. So a table that empties and
fills again does not warn a second time at the same size. It warns again when `places` has changed. The status text of
a system shows the level either way.

## Files

| File | Content |
|---|---|
| `notify_catalog.h`, `notify_catalog.c` | structs, constants, field rows, entries and the catalog |
| `notify_watch.h`, `notify_watch.c` | the two entries about the running program and their check |
| `notify.lock` | produced by `python3 -I -B tools/evlock.py write systems/front/notify/catalog` |
| `tests/notify_lock_test.c` | layout and the lock against the catalog through `lib/rt/evcat` |
| `tests/notify_catalog_test.c` | name, scope, no library, kind numbers, borders, lock lines and head |
| `tests/notify_rows_test.c`, `tests/notify_call_rows_test.c` | every row against its struct, borders, tails |
| `tests/notify_payload_test.c`, `tests/notify_call_payload_test.c` | every range at its edge and one past, lengths, reserved bytes |
| `tests/notify_watch_test.c` | both watch entries: rows, ranges at the edge, which rule has a subject |
| `tests/notify_raise_test.c` | `a_raise_from_each_system_validates`: the sixteen kinds of Venue, Money, Outside and House |
| `tests/notify_values_fuzz.c` | layout and value check of every entry against a model in standard C |
| `tests/full_list_kit.c` (`:full_list_kit`) | the cases of the one-hour wait after "list full" (`NOTIFY_FULL_WAIT_S`), run by each module that raises on its tick |
| `tests/full_list_model.c` (`:full_list_model`) | the same wait for those modules' fuzz models |
