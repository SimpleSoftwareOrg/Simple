# `uiscreens`: A2UI screens for the UI stream

A pure view library (#275, `docs/ui-stream.md`). It turns selector state into A2UI JSON lines for up to
four stream connections and never touches a socket, a clock or the event file.

- `uiscreens_init` takes a look (`render`, one call per surface), two arrays of `surface_count` (1 to 16)
  initialised surfaces and one scratch.
- `uiscreens_refresh(state, bytes)` swaps the two arrays, draws every surface from the state and increments the
  generation. A failed render marks that surface broken; a surface drawn with no id is absent.
- `uiscreens_next(slot, out)` gives the next unit for one connection: a full surface (`createSurface`,
  `updateComponents`, `updateDataModel`) the first time, a diff when the connection holds the previous
  generation, delete + full when it is further behind, and `deleteSurface` when a surface it holds has gone.
  A unit longer than `out->room` returns `UISCREENS_ROOM` and changes nothing. A surface that is broken, has an
  id over 32 bytes, or does not fit 65536 bytes is skipped for the rest of the session and counted once
  (`uiscreens_skipped`, saturating at 255).
- **The answer to a press.** `answered(state, slot, &press)` in the look is optional. After each refresh it says which press of this
  connection is the last one whose step is stored. When it moved, `uiscreens_next` gives the changed screens first and then one unit
  `juiAnswered` (`lib/fmt/a2uiwire`), once for each press, and only the newest of several. A press that changed no screen is answered too.
- **It must say "none" (false) until this connection has itself sent a number.** An older client answers an unknown message with an error,
  and that error would be stored for ever. This package cannot see what a client sent.
- A line that does not fit waits (`UISCREENS_ROOM`). `uiscreens_reset` drops it, and the press that was named last is not told again to the
  next connection of the slot. A press that the state names for the first time after the reset is taken as one of the new connection.
- `answered` is not called without a state. It does not get the size, and it is called also when `render` refused the state: with
  `answered` in the look, call `uiscreens_refresh` only with a whole state or with NULL.
- What the application itself sends after `UISCREENS_NONE` comes after the line.
- `uiscreens_reset(slot)` starts a new session in that slot and drops a waiting answer.

The driver `lib/drv/uistream` cannot use `lib/view` (borders); an app connects the two through the driver's
screens port. `tests/uilook.*` is a test look (the skeleton surface and a second one) for tests under
`lib/sim/hostsim`. `uiscreens_answered_test` covers the press answer line, and `uiscreens_fuzz` fuzzes
press, refresh, output room and reset sequences.
