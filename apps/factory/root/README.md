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

## The run screen (#294)

The binary adds the process driver (`lib/drv/proc`) as a tenth root driver row: id 10, slot 8 (the socket driver
moves to slot 9, the last). It runs the two `docker` rows of `apps/factory/app/factory_programs.c` (an image
by digest: the local setting `FACTORY_IMAGE`, else a `busybox` placeholder that prints a numbered line
each second for ten minutes) with the work root `<--dir>/work`; each run's directory is made there
(`factory_dirs_open`, mode `0700`). The instance key is the file `proc.key` in the data directory (16 letters or
digits, made once), so a restart sweeps the children of the earlier start (#291).

The screens glue draws two surfaces from one state: `skeleton` from `screen.count` (#280) and `run` from
`run.screen` (`run_screen_look`). After the surfaces, it sends each client the run's new output lines as
`juiAppendLog` messages (`run_screen_append`), at most one batch a second. `tests/factory_run_test.c` is the run
screen end to end: Start, three chunks of output, Stop, and a late client after a restart. Every hostsim test runs
the process driver on `simproc` (`tests/procs_twin.c`).
