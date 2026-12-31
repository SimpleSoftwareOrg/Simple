# rootserve: the composition root's places, drivers, settling and turns

A part of the composition root (`lib/drv/root`), split from it under the gate's driver cap of 1,000 lines (P723).
Everything here works on a `root_crew` (`lib/drv/rootsetup`). External names keep the `root_` prefix.

| File | What it holds |
|---|---|
| `src/rootserve_places.c` | `root_places_open` (the data directory, the lock `<dir>/events.raw.lock`, `<dir>/blobs`), `root_hosting_prepare` (the hosting config over `events.raw`, `reserve_bytes` = `evhost_drain_bytes`, `refusal_limit` 8), `root_push_mark` |
| `src/rootserve_drivers.c` | `root_default_drivers`, `root_active_drivers`, `root_drivers_init`: starts each row of the active driver table, then the loop |
| `src/rootserve_loop.c` | `root_loop_init`: fills each slot of `wiring->drivers` from the active driver table's `port` functions, then starts the loop; the line `slow turn: <driver> <n> ms` when a driver's turn took more than 50 ms, at most once a minute for each driver (`lib/drv/loop`, "A slow turn"); a driver without a built-in id is `driver-<id>`. The HTTPS driver's line ends with ` (look-up <n>, connect <n>, handshake <n>, answer <n>)`, the parts of the exchange of that turn in ms, when the transport told any; `root_turn_one` forgets them before every turn of the loop |
| `src/rootserve_hooks.c` | `root_wire_hooks`, `root_hooks_init`, `root_hooks_listen`: the webhook listener driver on its loopback port |
| `src/rootserve_line.c` | `root_line_take` (warns once and goes on without the line at start and at a swap when the page that is served has no `line` or `PAGE_*` is not configured), `root_line_seat` (warns and goes on without the line if the driver table has no room for it), `root_line_init` (caps active lines at 20 so 4 socket slots remain to answer newcomers with 1013; when the pages are not served or the driver does not initialise, warns once and goes on without the line: the line never keeps the program from starting), `root_line_serves`, `root_line_listen` (warns and goes on if the pages do not listen or binding fails), `root_line_calm`, `root_line_rests`, `root_line_park`, `root_line_restore`, `root_line_close_all`, `root_line_end` |
| `src/rootserve_media.c` | `root_media_note`: one line when a stored file or an export could not be removed, one when none of them is left. `root_media_init`, `root_media_listen`: the `/media` handler, its directory `<dir>/media` (at most 10 GiB, 20 GiB of the disk stay free) and its own port. Without `--media-port` or without rows for `ROOT_DRIVER_MEDIA` nothing is opened. A directory that cannot be used or a taken port is an error line, and everything else goes on. `root_exports_init`: the export driver and `<dir>/exports` (at most 256 MiB, the same floor), only with rows for `ROOT_DRIVER_EXPORTS`; with a directory that cannot be used every request is answered with `EXPORT_DISK` |
| `src/rootserve_open.c` | `root_events_open`: `evhost_open`, the poisoned and locked lines, the cut line |
| `src/rootserve_mend.c` | `root_kept_mend`: after the open, for each row the config's `kept` names (`root_kept`: the selector of Front's table, its size, a function giving each row's `blobs_wanted`), `blobs_mend` on Front's system; one line `blobs: rebuilt N kept answers from events.raw; M not found there` when either is not 0, an error line when M is not 0 |
| `src/rootserve_settle.c` | `root_settle`: the issuer push, the settings, the run until idle (at most four exchanges), the endpoint table check |
| `src/rootserve_settings.c` | `root_settings_check` (step 2, no state), `root_settings_push` (after the issuer, against the folded state; one inlet each), the retry, held and stop-cause reads of the setting inlets |
| `src/rootserve_turn.c` | `root_turn_one`, `root_serve_all` (the listen line, then turns), the low-space lines, the host stop line, `root_exit` (the one exit path) |

The behaviour and every text are those of `lib/drv/root/README.md` ("The start, in order", steps 4 to 8, and
"Serving and exits").

The active driver table is the built-in eight in order when `root_config.driver_count` is 0. A binding naming
`ROOT_DRIVER_HOOKS`, or `--hooks-port`, adds a ninth hooks row between exports and the socket. With a key page the
active table is the copy that `lib/drv/rootkeys` made, with the keys row before the socket's; with pages it is
the copy of `lib/drv/rootpages`, with the pages row before the socket's. `rootserve_hooks.c`
uses the fixed `/hooks/page` and `/hooks/instagram` paths and the credential names `PAGE_SECRET`, `PAGE_TOKEN`,
`INSTAGRAM_SECRET` and `INSTAGRAM_TOKEN`. Only with `--hooks-port` and a `ROOT_DRIVER_HOOKS` binding does it start
and listen; a taken port prints one error line and the server goes on.

## Tests

Through the root: `root_open_test`, `root_start_test`, `root_settings_test`, `root_space_test`, `root_exit_test`, `root_drop_test`,
`root_lock_test`, `root_slow_test` and the rest in `lib/drv/root/tests`.
