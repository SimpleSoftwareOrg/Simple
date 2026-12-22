# factory.root

The `factory` binary (`simple//apps/factory/root:factory`) and its `hostsim` test. `main.c` calls
`root_main(&factory_root_config, count, words)`.

Sign-in uses today's `issuer_kind` (`FACTORY_MCP_SIGNIN_ISSUER`) and `keys_selector` (`signin.keys`) path.

The binary adds the UI stream driver (`lib/drv/uistream`, #275) as a ninth root driver row: id 9, slot 7 (the
socket driver moves to slot 8). It listens on `<--dir>/ui.sock` with mode `0600`, pushes `ui.opened`,
`ui.action` and `ui.closed` into the `factory` system's `screen` subsystem, and draws the `screen.count`
selector with `screen_press_look` through `lib/view/uiscreens` (`factory_screens.c`, one surface).
`main` builds the row table with `factory_drivers_ready()` before `root_main`; tests do the same before
`hostsim_init`, and use the Unix twin (`factory_stream_use(hostsim_unix_table(), &twin)`), calling
`hostsim_unix_crash` between a stop and the next start. `tests/factory_screen_test.c` is the skeleton screen
end to end (#280): three presses, restart, two clients.
