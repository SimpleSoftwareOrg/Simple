# root: the composition root of a host

`root_main(config, count, words)` is the whole life of a server process: it reads its words, loads the secrets,
checks the access values, runs the application's start check, wires the drivers (socket, HTTPS, blobs, console,
clock, drop) to the host core, opens the raw event file, refuses to start on any finding, pushes the issuer, runs the
driver loop until the start settles, listens, and then runs turns until a signal or a host failure. `root.h` grew from
the block of section 4.12 of `plan/wave5/host.md`. `root_config` adds `identifiers` and `identifier_count`, the names of
the numbers that are no secrets (`lib/drv/https/README.md`, "Identifiers"), and `bool local_access`, the app's own opt-in for
the local mode of `lib/edge/access/README.md`. The application supplies the `root_config`: the
`evhost_config` template (application, tables, memory, group and window sizes), the bindings, the front system, the
issuer kind, the two selector names, the optional start check, the optional settings (T679a), and the optional driver
table (`drivers` / `driver_count`, at most `DRVLOOP_DRIVERS`, 16; `root_driver_spec` in
`lib/drv/rootsetup/rootdriver.h`). When `driver_count` is 0, the root uses its built-in table of eight drivers in
today's order (clock at slot 0, console, blobs, HTTPS, drop, media, exports, socket last). An application that binds
`hooks.received` to `ROOT_DRIVER_HOOKS` (or passes `--hooks-port`) gets a ninth hooks row between exports and the
socket, which keeps the socket last; without either the eight rows and every start line are unchanged. Each row of a declared
table names its binding id, its turn slot (`0` to `driver_count - 1`), its optional `start`, its `port` returning a
`drv`, its `wire` function for bindings, its optional `inlet` for stop-cause reporting, and `takes_settle`.
`ROOT_DRIVER_CLOCK` must stay at slot 0 and `ROOT_DRIVER_SOCKET` must stay at the last slot (`driver_count - 1`).
A built-in `root_wire_*` function may only be used under its own built-in driver id. A declared table's stop-cause
order is its row order.

Everything that touches the operating system is behind `root_world` (`src/root_internal.h`): opening the three
places (data directory, blob directory, credentials directory), saying a line, asking whether a signal came, the
monotonic and wall clocks, randomness, the lock, the listener and the HTTPS transport. The world's `say` takes a
`root_said` (the line and the error flag) and its transport is a `root_exchanger` whose `exchange` takes a
`root_asked` (the exchange, the reply, and a `root_spent` for the time each part took): port types of the root's own, so that no root function that the HTTPS
driver or the loop may call through a pointer calls through one of the same type (the gate's
`indirect-cycle-possible`). The
HTTPS driver's operator lines go through the world's `say` (ruling AW1): `init_calls` hands the driver a sink whose
context is the crew kept in `root_memory.crew`, and the sink says each line with the program prefix (`<program>: `, as for every root line)
and the error flag, so a line reads `<program>: https: <host>: ...`. `root_main` builds the
production world (`src/root_main.c`); the tests build a simulated one (`tests/fixture_*.c`) and call `root_run`.

## Files

The root is split into four driver packages under the gate's driver cap of 1,000 lines (P723); this one is the top.
Below it, from the bottom: `lib/drv/rootslots` (the slot table and the small drivers that fill a slot),
`lib/drv/rootsetup` (the root's types, its lines, the words and the access checks), `lib/drv/rootserve` (places,
drivers, the event file, settling, turns and the exit path). Their external names keep the `root_` prefix; the job
(`root_job {world, memory, config}`) stays here, beside `root_config`, and the parts below work on a
`root_crew {world, memory, program}` built from it.

| File | What it holds |
|---|---|
| `root.h` | grew from the block of section 4.12 |
| `src/root_internal.h` | `root_job` and the job's calls (what the tests and `lib/sim/hostsim` call) |
| `src/root_run.c` | `root_run`: the configuration and world checks, the usage line, the start check (`root_config.check`), the job's wrappers |
| `src/root_start.c` | bindings to driver rows (`root_wire`, through `rootslots`), the unbound-outlet finding, the start in order |
| `src/root_flock.c`, `src/root_transport.c`, `src/root_main.c` | production: `flock` lock, `httpsx` transport, signals, `write` |

The production lock opens `<dir>/events.raw.lock` through the file port's system table (`posix_fs_sys_libc`:
`open_dir`, then `openat` creating the file 0600 or opening it, both close-on-exec) and takes `flock(LOCK_EX |
LOCK_NB)`; the root calls no `open` of its own.

## The start, in order

1. Words (exit 2 on any odd word). 2. `secrets_load` of `--credentials` (directory and name split at the last
`/`; the production opener never creates the credentials directory), the `ACCESS_*` checks with today's texts, then
`root_config.check` when it is not NULL: false prints `<program>: the start check found: <problem>` and exits 1
before any data directory, lock or file is touched. The checks are today's for every app: an app that does not set
`root_config.local_access` ignores `ACCESS_LOCAL_TOKEN` and `ACCESS_LOCAL_EMAIL` and still requires `ACCESS_ISSUER`
and `ACCESS_AUDIENCE`; `ACCESS_READER_CLIENT_ID`, `ACCESS_DESK_CLIENT_ID` and `ACCESS_INBOX_CLIENT_ID` are optional, each 1 to
128 printable ASCII bytes, and must be distinct when set. An app that sets `local_access` may use `ACCESS_MODE=local` with `ACCESS_LOCAL_TOKEN` (32 to 128 printable
ASCII bytes) and optionally `ACCESS_LOCAL_EMAIL` (see `lib/edge/access/README.md`). Then each row of `root_config.settings` (at most `ROOT_SETTINGS`
8, `lib/drv/rootsetup/rootsetting.h`) runs its `make` on the loaded store without a state: `ROOT_SETTING_REFUSED`
prints `<program>: the configuration value is invalid: <problem>` and exits 1, also before the open. 3. Wiring: each binding must fit its driver (a misfit is
`the binding <system> <kind> does not fit the application`; `settle`, handed on to the HTTPS driver's row, fits no other driver); the front system's `http.received`, `http.refused` and
`http.closed` inputs give the socket rows. The clock (slot 0, `lib/drv/clock`, the asked clock of P751) takes three
kinds: a `clock.tick` input (by entry, not by size) is a clock row `{system, tick_kind}`, at most one per subsystem;
a `clock.wake` outlet joins the row of its subsystem and is a loop binding to slot 0, at most one per subsystem;
kind 0 (`rt.step_refused`) is a loop binding to slot 0 and may also be bound to the socket, so a refusal of the
front reaches both. A wake whose subsystem has no tick, and kind 0 to the clock for a system with no tick, do not
fit (the same line, with that binding's system and kind). 4. The data directory, the lock `<dir>/events.raw.lock` (busy:
`another server is already running on <key>`), the blob directory `<dir>/blobs`. 5. Drivers, then `evhost_open`
over `events.raw` with `reserve_bytes` = `D` = `evhost_drain_bytes` (the sum of `inbox_inputs x step_bytes` over
systems with inputs, one more input for a system with inputs that may wait; root keeps no formula of its own) and
`refusal_limit` 8. A saved torn end prints `cut <n> bytes from the end of events.raw at offset <C>; saved in
events.raw.cut at <at>`, `C` read from the side file's head. 6. Every outlet of every system must have a binding
(`the outlet <system> <kind> has no driver`, exit 1). 7. The issuer host goes into the front system as
`signin.issuer`. Each setting's `make` then runs again with the folded state of its selector (`{system, selector,
state_bytes}`; a selector that is missing or of another size is `the configuration state cannot be read: <selector>`,
exit 1): `ROOT_SETTING_SAME` posts nothing, `ROOT_SETTING_POST` pushes `{system, kind, payload}` (at most
`ROOT_SETTING_BYTES` 1,024) through the setting's own inlet, a refusal or a longer payload exits 1 as at step 2. The
loop runs until it would wait, with no issuer or setting held, or four exchanges ran. 8. The endpoint table must hold an accepted
row; its path goes into `serving http://127.0.0.1:<port><path>, events replayed <n>, torn bytes cut <n>`. Before it comes
the text of `root_config.counts` when that is not NULL; the club says how full its tool tables are: `tools 246 of 320, actions 246 of 320, families 23 of 32, list bytes 129288 of 196608`.

**Ready.** After the serving line the root prints `ready`, once per start, when the front's endpoint state holds every row
of its `declare.table` (the test the front's 503 uses); at once when it does already. A new state needs some seconds: the
rows are announced 8 a step, one step a second. Until `ready` the front answers 503. After 120 s without it, one line on
standard error says `not ready after 120 s: <held> of <wanted> rows accepted, first one not: <name>`; the server goes on,
looks again every 10 s and prints `ready` if the table completes.

The root takes the real lock itself before the blob sweep and hands `evhost` a hold port that answers "held" from the
root's own `locked` flag (set when the real lock was taken), without calling the world's lock.

## Serving and exits

Each turn first asks the world whether a signal came (exit 0), retries a held issuer and held settings, and runs `drvloop_turn`. A
host failure exits 3 (`appending to the event log failed; ...` for `EVHOST_IO` and `EVHOST_NO_SPACE`). Low space
(`DRVLOOP_LOW_SPACE`) prints `low disk space: <free> bytes free, <P> needed to take new requests; waiting` from
`evhost_space_read`, at most once a minute while it lasts, and `disk space recovered` once when it ends. When a media file or an export cannot be removed, one line on standard error
says `could not remove a file, trying again; files to remove: <n>`, and one says `every file that was to be removed is gone`
when none is left; the drivers try again by themselves (`lib/drv/mediaserve`, `lib/drv/exports`). A driver's turn of
more than 50 ms prints `slow turn: <driver> <n> ms`, at most once a minute for each driver; the HTTPS driver's line also says how
long the look-up of the name, the connect, the handshake and the answer took (`httpsx_spent`, `lib/io/httpsx`). Every exit
after the configuration check runs one path: `secrets_forget`, a wipe of the access values and the why buffer,
`evhost_close`, `plis_close`, the lock released. The path first says `<program>: dropped <n>` when the drop binding
counted any delivery (ruling AX7). A host stop reports its own cause: when the loop only saw a closed host, the root
reads `last_rc` of the driver inlets (clock, socket, HTTPS, blobs, issuer, settings) and prints the first failed push, not `NOT_OPEN`.

## Production transport

`httpsx` over a copy of `pnet_sys_libc` whose `connect` marks that a connect began; `exchanged` is 1 exactly when
it did, so a failure before any connect (no socket, a refused request, a passed deadline) reports 0.
The transport forwards the extra headers of `https_wire` (`header_count` up to 4, names and values as slices) to
`httpsx_exchange_headers`; with `header_count` 0 it calls `httpsx_exchange`, so the bytes sent are unchanged.

## Choices where the contract is silent

- `<program> unpoison` is named by the poisoned line but not implemented here: `lib/rt/rawfile` is outside the
  borders of a driver package.
- The tool-name check of T542b is not merged; the hook is tested with stub checks. Ruling AL1 (at most 13 tool
  systems) is not a root check in 4.12; it belongs to the application's wiring test.
- An application with no outcall rows or no blob rows gets an idle stand-in in that driver slot.
- The lock is tried once; its deadline is not used.
- The slots are clock 0, console, blobs, HTTPS, drop, media, exports, socket: the clock turns first (P722) and the socket last, so
  the socket alone gets the loop's wait. The loop has no tick part (P724). The
  clock's rows are `root_wiring.clocks` (`tick_count` of them), in the order the bindings first name a subsystem.
- `cannot start: the clock driver did not initialise` is the line when `drvclock_init` refuses the rows; the
  wiring's own checks come first, so it is not expected.
- `ROOT_DRIVER_MEDIA` (7) binds the `/media` handler (`lib/drv/mediaserve`) to one system. It serves only with
  `--media-port P --media-origin O` (both or neither, `P` not the main port; `O` is the page's origin, `https://` and a
  host, without a slash at the end). Its token check uses the issuer and the audience of the credentials file and always
  enforces. The program gives the page and the script in `root_config`. The handler keeps 4 windows of 1 MiB. With
  `root_config.media_fate` (what House knows of a file's hash) the files of erased items are swept at the start and after
  `upload.sweep`, and files that no record knows are counted in one line on standard error and left. Uploads are off.
- `ROOT_DRIVER_EXPORTS` (8) binds the export driver (`lib/drv/exports`) to one system. The program gives the function
  that makes the text (`root_config.exports`). The `/media` handler reads exports from the same store.
- `ROOT_DRIVER_HOOKS` (9) binds the public webhook listener (`lib/drv/hookserve`) to one system with a binding row for
  that system's `hooks.received` input; the system also declares `io.blob_stored` as an input, and the root adds a
  stored-only blob row for that kind. It serves only with `--hooks-port P` (`P` 1 to 65535, not the main or media
  port); without the flag or the row it opens no listener. Its paths are `/hooks/page` and `/hooks/instagram`; it
  reads `PAGE_SECRET`, `PAGE_TOKEN`, `INSTAGRAM_SECRET` and `INSTAGRAM_TOKEN` from the credentials file. It listens
  on loopback, prints `serving hooks on http://127.0.0.1:<P>/hooks/page and /hooks/instagram`, accepts one request per
  connection, stores the body blob and pushes one `hooks.received` entry to the bound system, and closes its
  listener at exit. It routes nothing further; a later application route consumes the entry. Its limits and answers
  are those of `lib/drv/hookserve/README.md`.
- `root_config.key_store` and a `KEYSTORE_` line in the credentials file put the key store (`lib/drv/rootstore`) in the table, before the socket
  driver, and give it to the HTTPS driver. A store that is named and cannot begin stops the start with exit 1.
- `ROOT_DRIVER_KEYS` (10) is the owners' key page (`lib/drv/rootkeys`, `lib/drv/keyserve`). No binding names it and it is in no
  application's table: when the four `KEYS_*` lines are good and `root_config.key_page` is given, it gets a row before the
  socket's. `src/root_keydir.c` opens its directory (never makes it; refuses a link, another owner and any right for group or others, a `keys.book` that is a link or that
  others can use, and a directory that another server holds by `flock`; removes a temporary file that a crash left, and `keys.new` beside a `keys.book` it refuses) and
  `tests/root_keydir_test.c` runs the key book on a real directory.
- `ROOT_DRIVER_PAGES` (11) serves the pages of the application (`lib/drv/rootpages`, `lib/drv/pageserve`). No binding names it and it is
  in no application's table: when the `PAGE_*` lines are good and `root_config.club_page` is given, it gets a row before the socket's.
  Its port opens after the replay.
- `ROOT_DRIVER_DROP` (6) takes an outlet that has no driver in the binary: the loop counts each delivery in
  `root_memory.dropped` and drops it; nothing is pushed. `wire_one` refuses it for Front's http input kinds and for
  the entries `outcall.request`, `outcall.request_blobs`, `outcall.request_headers`, `io.blob_part`, `io.blob_close`,
  `io.line`, `clock.wake`, `http.send`, `http.received`, `http.refused` and `rt.step_refused`. The socket driver
  takes the same four (`http.refused` since T551d, ruling AX3). An outlet with no binding at all still stops the start.

## Tests

`root_check_test` (the start check, including `a_failed_start_check_exits_1_before_the_open` and
`a_null_check_is_none`), `root_args_test`, `root_hooks_args_test` (the hooks port absent, valid, out of range,
duplicate, and equal to the main or media port), `root_hooks_test` (a signed delivery over `--hooks-port` reaches
the bound system and stores its blob; without the flag the hooks port stays closed), `root_access_test` (the
issuer path, unchanged), `root_bindings_test` (`an_unbound_outlet_is_a_start_finding`,
misfits), `root_outcall_test` (extra header lines and a blob body part through the root wiring and simulated far side,
the catalog-gated pair wiring, unchanged plain bytes, header secret echo), `root_drop_test` (the drop binding, `the_exit_line_counts_dropped_deliveries`),
`root_settings_test` (a posted setting folded after the issuer, a setting equal to its state posts nothing, a
restart makes against the replayed state, a refusal before any place opens, a refusal or an oversized payload against
the state, an unreadable state, an unsound setting list), `root_open_test` (poison, lock, cut line), `root_start_test` (issuer push, at most four exchanges before
the listen, endpoint table, a declared table of sixty rows on a new file via `fx_use_rows`, port in use), `root_space_test`, `root_clock_test` (one tick unasked at
the first turn and nothing due after it, a refusal of the front at the socket and the clock, wakes bound to the clock, an unbound
wake outlet, misbound ticks and wakes, through `tests/fixture_beat.c`: a one-system application and a scripted
one-client listener), `root_exit_test` (`the_store_is_zero_at_every_exit`
over twelve exits, `a_refused_push_reports_its_cause`), `root_console_test`, `root_lock_test` (real `flock` in `$TMPDIR`), `root_transport_test`
(scripted `pnet` seam), `root_main_test` (production `root_main` without a listen), `root_args_fuzz`, and `root_wiring_fuzz` (every binding over a
two-system application with two ticking subsystems, a connector scope with only `io.blob_stored`, a scope with a
part and no close, one with a close and no part and one with no `io.blob_stored`, against a plain model of the
wiring: the exit, the line, the loop bindings, the clock rows, the HTTPS rows and the blob rows), `root_store_test`
(`a_call_binding_needs_only_blob_stored`, `a_store_binding_still_needs_part_and_close`, a writing row replacing an
answers-only one). `tests/mutate.sh` runs the wiring guards' mutants against `root_clock_test`,
`root_bindings_test`, `root_store_test` and `root_wiring_fuzz`, and the blob driver's row and match mutants against
`blobs_rows_test`, `blobs_init_test`, `blobs_parts_test` and `blobs_rows_fuzz` (each fuzz run
`setarch -R <bin> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`). Venue's inbox mutant (ruling CG1, an inbox
of four inputs again) is killed under the asked clock by `apps/club/app`'s `club_host_test`
(`every_system_inbox_holds_its_clock_ticks`: each system's inbox holds a tick of every clock binding it has); its
dense killer, `hostsim_cadence_test`, went with the dense clock (P751). Every fuzz run there starts from the
inputs of `<package>/tests/seeds/<fuzz>/` (`-seed_inputs`, ruling CG3): `tests/seeds/root_wiring_fuzz/` here and
`lib/drv/blobs/tests/seeds/blobs_rows_fuzz/`, one input per mutant named after it (`call_needs_no_blob_stored`: a call
binding in a scope without `io.blob_stored`; `call_after_a_store_drops_its_writes`: a call binding after a store binding
of the same scope; the others found by the fuzz against their mutant), each of which crashes that mutant on its own. Without them the
200,000 runs found some mutants or not depending on the process's memory layout ("call needs no blob_stored", "call
after a store drops its writes", "store needs no part", "store needs no close"), so a kill depended on the length of the
command line and the environment. The unmutated fuzz targets run every seed without a finding. The opt-in local mode
through `root_config.local_access` and `ACCESS_LOCAL_*` is tested by `hostsim_local_test` in `lib/sim/hostsim` and the
edge step by `access_local_test` in `lib/edge/access`.
