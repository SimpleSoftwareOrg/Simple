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

## Each turn

| Step | What happens |
|---|---|
| retry | a held event is retried; while the inlet holds, nothing is read or accepted |
| notices | a `ui.closed` that could not be pushed is pushed |
| refresh | when the synced end of the event file moved: read the selector state and ask `REFRESH` |
| read | up to four receives per slot; each complete line is pushed as `ui.action` |
| fill | ask `NEXT` until nothing is left or the 64 KiB queue has no room (then the slot is stale) |
| flush | up to four sends per slot |
| check | pending bytes with no progress for 10 s: close (4); stale for 60 s: close (9) |
| accept | one new client when a slot is free, no notice waits and nothing is held; push `ui.opened` |

Close reasons written: 1 peer gone, 2 send failed, 3 line too long (16385 bytes with no newline), 4 stalled
write, 7 bad frame (empty line), 9 stale timeout. The driver polls every 50 ms (`idle_ms`), is never busy and
takes no deliveries.

## Known limits

- No outbound frame is stored, so a replay reproduces every event and every render but not what was sent,
  delayed or skipped (`ui.closed.sent` and `ui.closed.skipped` are the only traces).
- There is no stop hook for a custom driver row: a stop or a crash writes no `ui.closed` and leaves the socket
  file stale; consumers treat sessions of an older `starts` as closed.
- The first full unit is drawn from the latest synced state, which can precede the session's own `ui.opened`.
- Polling, not a wait port (#266).
