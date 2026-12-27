# `uistream`: the UI stream driver

A long-lived A2UI stream on a Unix socket (#275, `docs/ui-stream.md`). Up to four clients connect; each
inbound line becomes a stored `ui.action`; after each committed group every connection gets the A2UI lines
that bring its screens up to date. Outbound lines are not stored (Option A; see "Known limits").

## Turning it on

An app adds one row to its root driver table (#264). `start(crew)` calls `uistream_init` with
`host = &crew->memory->host`, `mono = crew->world->mono`, the socket path and mode, the three ui kinds of the
front system and the name of the selector whose state the screens draw; `port` returns `uistream_driver`,
`wire` returns `false` (the driver takes no outlets) and `inlet` returns `uistream_inlet`. The three ui
entries (`lib/mod/ui/catalog`) must be inputs of that system. A live socket at the path fails startup with the
row's `failure` text; a stale one is replaced.

The driver cannot use `lib/view`, so it draws through a screens port (`uistream_screens`, one `ask` call with
an operation code): `REFRESH` after a commit, `NEXT` for the next unit of one slot, `RESET` when a session
starts or ends, `SKIPPED` for the session's skip count. `lib/view/uiscreens` implements it; the app's glue maps
one onto the other.

## Watching the lines, and live figures

`uistream_config.watch` holds two optional calls and their `context`. An application that leaves them empty
gets the same events and the same bytes as without them.

- `noted(context, note)` says that a line came (`UISTREAM_RECEIVED`) or that an answer left (`UISTREAM_SENT`).
  `conn` is the number in `ui.opened` or `ui.viewer`; `line` and `len` are lent only for the call.
  - *Received:* called once when the line is handed to the event host, also when the host is full and the push
    is held and repeated later. `number` starts at 1 for each connection and is the place of its `ui.action`
    among those of this connection. `line` has no newline. A line that closes the connection is not noted. A
    line that was noted can still be lost when the machine stops before its group is synced.
  - *Sent:* called when the socket took the last byte of a unit; `line` is the whole unit with its newlines, and
    `number` counts the units of the connection from 1. What was still queued at the close is not noted.
- `moved(context)` is asked each turn. After true the driver asks the screens for `REFRESH` even when the event
  file did not move: at once, or 250 ms after the last drawing (`UISTREAM_LIVE_MS`). True said too early is
  remembered. A drawing after an event waits for nothing and shows the live figures too. Nothing is stored.

To hand over whole units the driver keeps the part of a unit that already left, so a slot's buffer is twice the
queue. The room for new units stays 64 KiB of unsent bytes. With `noted` at most 2048 units wait in one queue
(`UISTREAM_UNITS`); then the queue counts as full.

## The person of a window

`uistream_config.viewer` holds one optional call, `person(context, slot)`. It gives person, session and `how` (`lib/mod/ui/catalog`). How the application
knows them is its own matter, for example one person whom the settings name (`how` 1).

- With a person, `ui.viewer` is stored in place of `ui.opened`, way 1. The low half of `conn` is then the way in its top three bits and a counter from 1.
- Without the call, with person 0 or with a `how` outside of 1 to 3: `ui.opened`, byte for byte as before.
- The call is asked when a client connects, and in each turn for each open connection before anything is read, so it must be cheap. When its answer
  changes, the driver closes: nobody (person 0 or an unknown `how`) now means 10, everything else 13. A line that came with the change is not stored. The window connects again by itself.
- `kinds.viewer` is looked at only with the call. The entry must then be an input of the front system.

## Each turn

| Step | What happens |
|---|---|
| retry | a held event is retried; while the inlet holds, nothing is read or accepted |
| again | when the event file was opened again (another `starts`), each connection is closed (5) |
| notices | a `ui.closed` that could not be pushed is pushed |
| refresh | when the synced end of the event file moved, or live figures are due: read the selector state and ask `REFRESH` |
| person | ask `person`; a changed answer closes the connection (10 or 13) |
| read | up to four receives per slot; each complete line is pushed as `ui.action` |
| fill | ask `NEXT` until nothing is left or the 64 KiB queue has no room (then the slot is stale) |
| flush | up to four sends per slot |
| check | pending bytes with no progress for 10 s: close (4); stale for 60 s: close (9) |
| accept | one new client when a slot is free, no notice waits and nothing is held; push `ui.opened` or `ui.viewer` |

Close reasons written: 1 peer gone, 2 send failed, 3 line too long (16385 bytes with no newline), 4 stalled
write, 5 the event file was opened again, 7 bad frame (empty line), 9 stale timeout, 10 the sign-in ended, 13 another person or sign-in. The driver polls every 50 ms (`idle_ms`), is never busy and
takes no deliveries.

## Known limits

- No outbound frame is stored, so a replay reproduces every event and every render but not what was sent,
  delayed or skipped (`ui.closed.sent` and `ui.closed.skipped` are the only traces).
- There is no stop hook for a custom driver row: a stop or a crash writes no `ui.closed` and leaves the socket
  file stale; consumers treat sessions of an older `starts` as closed.
- The first full unit is drawn from the latest synced state, which can precede the session's own `ui.opened` or `ui.viewer`.
- Polling, not a wait port (#266).
