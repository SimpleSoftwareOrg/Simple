# rootsetup: the composition root's memory, lines and start checks

A part of the composition root (`lib/drv/root`), split from it under the gate's driver cap of 1,000 lines (P723).
It holds the root's types (including the `root_hooks` storage for one `hookserve`), the world's main, media and
hooks listeners, and the checks that run before any data directory is touched. External names keep the
`root_` prefix because they are the root's (the merged tests and `lib/sim/hostsim` read them unchanged).

| File | What it holds |
|---|---|
| `rootsetup.h` | the exit codes, the sizes, the places; `root_words`, `root_args`, `root_world`, `root_console`, `root_access`, `root_memory`, `root_crew`; the calls |
| `rootsetting.h` | `root_setting`, `root_setting_job`, `root_setting_fn` and the verdicts (`SAME`, `POST`, `REFUSED`): the application's configuration rows, read by `lib/drv/root` and `lib/drv/rootserve` (T679a) |
| `rootkeypage.h` | `root_key_page`: what an application gives for the owners' key page (rules, questions, events, three files) |
| `rootclubpage.h` | `root_club_page`: what an application gives for its pages (callbacks, shell, files, the size of its room), and `root_page_facts`: what the root tells it. A page that needs a room states `room_bytes` and `room_align`, and whoever seats it states `room_given`; the root serves no page whose room is missing, too small or not aligned, and calls none of its functions (`root_club_page_fits`, asked once in `root_pages_take`). `root_page_ports` is all that a page may ask of the host: a state by name, a system, the number of events, a push, the key store, the audience, the sums of the request times with whether they are known yet, the event log (`log`: the plan, the versions, the number of the start, the end of what is on the disk, and the files behind a table that has only the two calls that read; all empty before the log is open), whether this program listens for lines (`has_line`), the clocks and random bytes. `line` is the page's side of the open line (`rootline.h`), NULL for none: `mark` and `state` get the context of the page (`asks.context`), so an exchange needs no seat of its own for them. What `state` and `system` return is valid only inside the call that asked. `push` is false while the program takes nothing; the page then says so to the person. `root_club_page_seat`: a copy of the page with its room; `root_page_room_fits`: a room is there, large enough and aligned |
| `src/rootsetup_args.c` | `serve` options: `--dir`, `--port`, `--origin`, `--credentials`, `--media-port`, `--media-origin`, `--hooks-port`; false otherwise. `root_port_named`: the port of a line of the credentials file, 0 when it is none |
| `src/rootsetup_access.c` | `root_credentials_load` (directory and name split at the last `/`), `root_access_take` (the `ACCESS_*` checks and the edge's values, including optional `ACCESS_READER_CLIENT_ID`, `ACCESS_DESK_CLIENT_ID` and `ACCESS_INBOX_CLIENT_ID`—each 1 to 128 printable ASCII bytes and distinct when set—and the opt-in `root_config.local_access` path with `ACCESS_MODE=local`, `ACCESS_LOCAL_TOKEN` 32 to 128 bytes and `ACCESS_LOCAL_EMAIL`; `ACCESS_LOCAL_*` are ignored without the opt-in) |
| `src/rootsetup_console.c` | the console driver (`io.line` to the world's `say`), `root_state_named` |
| `src/rootsetup_say.c` | `<program>: ` lines, `root_fail`, `root_fail_on`, `root_say_lines`, `root_host_rc_name`; `root_say` also keeps the last error in `root_world.heard`, when somebody asks for it |

The hooks port is 1 to 65535 and differs from the main and media ports.

`root_crew {world, memory, program}` is what every part below `lib/drv/root` works with: the root's job without its
`root_config` (whose type is the root's public header and stays there). The root builds a crew from its job at each
call; `memory->crew` keeps one for the HTTPS driver's line sink, which outlives a call.

The texts and their order are those of `lib/drv/root/README.md` ("The start, in order", steps 1 and 2).

## Tests

Through the root: `root_args_test`, `root_args_fuzz`, `root_access_test`, `root_check_test`, `root_console_test` in
`lib/drv/root/tests`. The opt-in local mode (`root_config.local_access`, `ACCESS_MODE=local`, `ACCESS_LOCAL_TOKEN`,
`ACCESS_LOCAL_EMAIL`) and its refusals are tested through the root by `hostsim_local_test` in `lib/sim/hostsim`.

## The room of the page

A page that works in memory states its size and alignment (`room_bytes`, `room_align`, at most 4096) and has no static memory of its own. Whoever gives the room lets it
begin at a multiple of 4096. `root_club_page_seat`
copies the page and puts the address of the room into `asks.context` and `presses.context`; `check`, `told`, `owned` and `under_way` get the same address. The room is zero
when the application is loaded; `check` may work in it, and nobody clears it afterwards. `switched` may have the same room, because only one of the two pages is
chosen. A page with `room_bytes` 0 stays as it is.
`check` judges the page at the start, right after the start check of the application, with the same meaning, whatever the settings say about pages. It is asked of
`club_page`, not of `switched`; NULL means there is nothing to check.
`under_way` says whether something that a person sent still waits for its answer; an exchange of the application waits for it. NULL means never.

## Contexts of an application that comes from a file

`media_fate`, `exports` and the key page (`asks`, `screen`) read states through a system. An application in a file names its own system there. `lib/drv/rootapp` puts
the system with the states of this program in its place. A context that is neither NULL nor one of the systems of the application is refused, with a sentence.
