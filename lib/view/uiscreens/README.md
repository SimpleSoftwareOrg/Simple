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
- `uiscreens_reset(slot)` starts a new session in that slot.

The driver `lib/drv/uistream` cannot use `lib/view` (borders); an app connects the two through the driver's
screens port. `tests/uilook.*` is a test look (the skeleton surface and a second one) for tests under
`lib/sim/hostsim`.
