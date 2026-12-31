# hostsim: a whole host in simulation

`lib/sim/hostsim` runs any application the composition root runs (`lib/drv/root`, T551) with its real drivers, the
real host core and simulated surroundings: a simulated clock (`simclock`), the data, blob and credentials directories
on `simfs`, an in-memory listener (`plis_sys_t`) driven by scripted clients, a scripted HTTPS transport, crash points
and restarts. Contract: the T561 row of `plan/wave5/host.md` section 10, section 8 (port H11), 4.2 "T549b" and 4.12.
The phase 2 exit tests (`apps/demo/root`, T565) and the phase 3 parity runner (`tools/e2e/app`, T600c) run on it.

## How it runs the root

`root_main` is one call that returns only at the process's end. `hostsim` drives the same functions step by step, so a
test can act between turns: `hostsim_start` runs the root's start (`root_args_parse`, `root_load`,
`root_access_check`, `root_start_check`, `root_start`) and `root_serve` up to its first turn, which the world's
`stopping` answers "stop" once, so the root has listened and said its serving line; `hostsim_turn` is one
`root_turn`; a process that ends runs the root's exit path (`secrets_forget`, the wipes, `evhost_close`,
`plis_close`, the lock). Two pieces of `root_run` are static and are mirrored here line for line: the start before
`root_start` and the exit path. `a_stepped_process_writes_what_root_run_writes` runs one process stepped and the same
one through the real `root_run`, and compares the event file byte for byte and the lines said.

| Call | What it does |
|---|---|
| `hostsim_init(sim, config)` | `config->root` is the application's `root_config`; `credentials` the credentials file's text (NULL: the key fixture's values, enforce mode); `origin` one `--origin` (NULL: none); `data` the data directory's port (`ops` NULL: hostsim's `simfs`, so the parity runner can pass a real-file port, port.md R5); `wall_start` the wall clock in seconds (0: 1,800,000,000) |
| `hostsim_start` | a new process: `HOSTSIM_RUNNING`, or the root's exit code (1 a start failure, 2 usage), or `HOSTSIM_CRASHED` |
| `hostsim_turn` | one turn: `HOSTSIM_RUNNING`, the exit code of a process that ended (3 a host failure), or `HOSTSIM_CRASHED` |
| `hostsim_run_for(sim, ms)` | turns until the simulated clock moved `ms`; `HOSTSIM_STUCK` after 100,000 turns that did not move it |
| `hostsim_settle` | turns until the host is calm and no clock second is owed (below); `HOSTSIM_NOT_QUIET` after 600 s of simulated time |
| `hostsim_settle_calm` | `hostsim_settle` that ends when the host is calm, leaving clock dues for later (below) |
| `hostsim_settle_until(sim, until_ms)` | `hostsim_settle` that moves the clock to no owed second at or after `until_ms` (monotonic): a host calm there with seconds still owed has settled (below) |
| `hostsim_second`, `hostsim_clock_gap` | the clock's whole second; the first module need the asked clock does not cover (below) |
| `hostsim_stop` | a signal: the next turn exits 0 through the root's exit path |
| `hostsim_crash` | the process dies: no exit path; its open connections are dropped, clients waiting at the listener are refused, the lock is free |
| `hostsim_advance(sim, ms)` | a stall: time passes while the process does not run (the next tick carries `missed`) |
| `hostsim_wall_set` | the wall clock jumps; the monotonic clock does not |
| `hostsim_wall_ms` | the wall clock in milliseconds since 1970 |

## Local access

The credentials text may select the opt-in local mode of `lib/edge/access/README.md` (`ACCESS_MODE=local`,
`ACCESS_LOCAL_TOKEN` of 32 to 128 bytes and optional `ACCESS_LOCAL_EMAIL`), which starts without `ACCESS_ISSUER` only
when the application's `root_config.local_access` is true; `hostsim_local_test` covers it.

## Time

The clock moves only inside the listener's waits (and a scripted exchange's delay): a wait with nothing ready moves it
to the first arrival, chunk, end or reset of what it watches, or by the whole timeout. A `wait_readable` with `n` 0,
which `plis_wait_some` makes when the socket driver watches nothing, is a sleep of the whole timeout (4.2 "T549b").
`hostsim_idle_waits` counts the waits that returned before their timeout although nothing moved on the network since
the previous wait and nothing came due: a server that spins shows up there.

## Quiescence

After a turn the host is calm when no driver has work now (`idle_ms` above 0 and not busy), the loop left no work,
the issuer is not held and no client that has arrived is still open. The clock driver (`lib/drv/clock`, slot 0)
reads as every driver: its `idle_ms` is the time to its next due second, 0 while it holds a tick or a binding has
not had its first tick. The dense quiescence (`hostsim_quiesce`: calm for 2,000 ms of simulated time, clock dues
ignored) went with the dense clock on 12-15 (P751; the lead waived the one-week fallback on the owner's direction).
`hostsim_quiet_test` proves, on `tests/wake.c` (one system that posts `clock.wake`), that a wake due every second
keeps the host from being quiet (`HOSTSIM_NOT_QUIET`), a wake an hour away does not, and a refusal to the clock
delays the quiet. The club runs on a disk sized from its configuration (the push mark plus 16 MiB,
`apps/club/app/tests/club_disk.h`); on the 48 MiB default it is below the push mark, the start holds its input and
never comes to rest. Since CU3 (P751) the loop does not sleep while a host inbox holds input (`drvloop_wait_ms` is 0,
`evhost_has_input`), so a pushed tick is stepped in its own turn; `hostsim_serve_test`'s idle server takes at most
121 turns in 60 s and `hostsim_idle_waits` stays 0.

The clock ticks only the seconds a module asked for (P725, P751). `hostsim_settle`: it turns until the host is calm, and while a binding of the clock
has a second due at or before the next whole second it moves the simulated clock to that second and turns again, so
work owed a second at a time runs one second per link and no further. It never waits the 2,000 ms window, and while
the host is calm a client wait with nothing scripted does not move time; while it is not calm (a driver that is not
idle, a held issuer input) the wait moves time as a real host would, so a held tick goes in at its next second
(ruling CT2). A wake two seconds or more away ends it. `hostsim_settle_calm` is the same settle without moving the clock to a
second due: it ends as soon as the host is calm, so a wake one second away is left for later (ruling CU2: a scripted
crash that follows a call lands before the call's push leaves).
`hostsim_settle_until` chases owed seconds only while the next one is before `until_ms`: a steady backlog (a module that
owes work a second at a time for longer than the 600 s bound, such as Money's payment-request raises on a large file)
leaves the host calm with seconds still owed at the bound, which is settled, where `hostsim_settle` gives
`HOSTSIM_NOT_QUIET`; a host that is not calm is still bounded by the 600 s. `hostsim_settle_calm` is
`hostsim_settle_until` at 0, `hostsim_settle` at the end of time. `hostsim_asked_test` proves both on a backlog of 700
owed seconds: `hostsim_settle` is not quiet, two `hostsim_settle_until` 600 s apart drain it. `hostsim_second` is
the clock's whole second now. `hostsim_clock_gap` takes one
`clockwake_probe` per module (`lib/mod/clock/catalog/clockwake.h`) and reports the first
instance whose need is not covered: a need of `seconds` is covered when its binding (same system, the scope of its
tick kind) holds a tick, ticked this second, or is due within `seconds`; the need reads the wall clock in microseconds
(`INT64_MIN` when unsynced). The gap names the system, instance, binding, need, the module's `wake_s`, due and now.

## Clients

`hostsim_client_at(sim, at_ms, bytes, len)` scripts a connection that arrives at `at_ms` with those bytes;
`hostsim_client_more` adds bytes that come at a later time, `hostsim_client_end` the client's end of stream (a
half-close), `hostsim_client_reset` a reset. `hostsim_post` builds a `POST` (path `/mcp` unless given, the token as
`Cf-Access-Jwt-Assertion`, extra header lines, `Content-Length`, the body). Connections are accepted in arrival order;
what the server sends is kept per client (`hostsim_answer_of`, `hostsim_body_of`); `hostsim_settled` is true once the
server closed the connection or the client was refused. 16 clients per run, 81,920 request bytes and 331,776 answer
bytes each (five `http.send` parts fit).

## The HTTPS transport

Rules answer by host and path (`hostsim_rule_add`): the first rule whose host and path equal the request's and that
has uses left (`times`, 0 for every exchange) answers with its outcome, status, `Retry-After`, body and `exchanged`;
a `delay_ms` makes a slow peer: the answer comes after that time and the clock moves on by it, inside the turn of the
HTTPS driver, so every other caller waits as long (`hostsim_slow_test`), and it is told as the answer's part of the exchange (`root_asked.spent`); one past the exchange's deadline is `TIMEOUT` with `exchanged` 1. A body longer than
the driver's room is `TOO_LARGE`, `exchanged` 1, as `httpsx` answers. A request no rule takes goes to the
configuration's `serve` (with `serve_context`) when one is set: it fills the reply and the answer room as a driver
would and returns the outcome; the parity runner answers the outside services this way, from the request's whole
wire. Without `serve`, a request no rule takes is `UNREACHABLE` with `exchanged` 0 and counted in
`hostsim_unmatched`. Each rule counts its exchanges (`hostsim_rule_used`, a count per logical request), and the first 64
exchanges are logged with their time and rule (`hostsim_exchange_at`). To read the exact bytes sent, pass a
caller-owned `hostsim_wire_copy` buffer to `hostsim_watch_sent` and decode it with `hostsim_last_wire`; the transport
copies all six slices before a rule or `serve` writes `call->answer`, so `wire.path` is the final path the far side
received.

## Unix-domain listener twin (`hostsim_unix.h`)

`lib/sim/hostsim/hostsim_unix.h` provides a simulated Unix-domain stream socket listener twin over `punix_sys_t`.
`hostsim_unix_init` starts an internal `simclock_t` at `start_ms`; `hostsim_unix_init_clock` uses a caller-provided
clock (for example `&sim.clock`), falling back to an internal clock at `0` if `clock` is `NULL`.

A request may hold up to `HOSTSIM_UNIX_REQ_BYTES` (20480) bytes, so a test can send one 16385-byte line.
`hostsim_unix_crash(sim)` models the process that owns the listener dying: the listener stops and its file is
left as a stale socket (unless it was never bound, is live elsewhere or is not a socket), every accepted client
that is still open is closed, and every client that arrived but was not accepted is refused; the next
`punix_listen` on the path replaces the stale socket. `hostsim_unix_client_drain(sim, client, most)` reads up to
`most` bytes off the front of a client's answer (the client reading its socket), adds them to the client's
`drained` count and returns how many it read; `answer_len` never exceeds `HOSTSIM_UNIX_ANS_BYTES` (4096), so a
client that never drains blocks the sender after 4096 bytes.

The stream kit (`hostsim_stream_kit`: `tests/stream.h`, `tests/stream_app.c`, `tests/stream_run.c`) runs a small
app, `streamdemo`, whose front system takes the three `ui` events and folds them into the `desk.view` selector
(`stream_view`: action count, opened, closed and the last close's fields). `uikit_init` adds the UI stream
driver as a ninth root driver row (slot 7, the socket driver moves to slot 8) listening at `/run/sim/ui.sock` on
the Unix twin `uikit_unix`, which runs on `uikit_sim.clock`; the caller supplies the driver's screens port.
`uikit_crashed` calls `hostsim_unix_crash` and must follow every crash or stop before the next `uikit_start`.
`tests/hostsim_stream_test.c` drives it end to end with `lib/view/uiscreens` and the skeleton surface; the
driver's own flow tests (`lib/drv/uistream/tests/uistream_flow_test.c`) use it with a fake screens port. Unix
clients are not part of `hostsim_settle`'s calm checks, so these tests run for a fixed time with
`hostsim_run_for`.

## Processes

The configuration's `process_ended(process_context)`, when set, is called whenever the simulated server process
ends: at a crash (`hostsim_crash`, and a `DIE` that fires) and at an exit through the root's exit path. A test
that gives the root a process world (`lib/sim/simproc`, #286) sets it to a function that calls
`simproc_parent_died`, so the children of the dead process die by their parent-death signal and the next start is
a new parent. `hostsim` itself does not depend on `simproc`; `hostsim_procs_test` covers the hook.

## The key fixture

The key fixture is `tools/e2e/keys` (T600e), read through its `c_embed` targets: `hostsim_jwks` (the JWKS),
`hostsim_token(name)` (a pre-signed token of `tokens.txt` by name), `hostsim_setting(name)` (`config.txt`),
`hostsim_issuer_host`, and `hostsim_serve_keys(sim)`, a rule that serves the JWKS for the issuer's
`/cdn-cgi/access/certs`. The default credentials name its issuer, audience and reader in enforce mode, and the wall
clock starts at 1,800,000,000, inside the fixture's case clock (1,700,000,000 to 1,900,000,000).

## Files, faults and the event file

A client that `hostsim_client_keys(sim, client)` marks calls the port of the owners' key page (`KEYS_PORT`), all others the main
port; `keys_port` is the bound one (0 without a page) and `keys_port_in_use` refuses the bind. `HOSTSIM_PLACE_KEYS` is the
directory of `KEYS_DIR`. `hostsim_keylines_test`, `hostsim_keylost_test` and `hostsim_keypage_test` use both with a second system (`tests/vault.c`).
`hostsim_client_pages`, `pages_port` and `pages_port_in_use` do the same for the pages (`PAGE_PORT`); `hostsim_pages_test` uses them with a
stand-in page (`tests/pagestand.c`).
A configuration with `line_port` (the number as text) starts the program with `--line-port`; a client that `hostsim_client_line` marks calls
that port, and `line_port` of the simulation is the bound one. Such a client may stay open for as long as a test runs: it counts as something
to wait for only until it is accepted and what it sent so far is read, so `hostsim_settle` ends with the line still open.
`apps/club/clubd/tests/line_kit.c` uses it.

`hostsim_files(sim, place)` gives the data, blob or credentials directory. The blob directory is a `simfs` of 8 MiB unless the configuration's `blobs` gives storage, its size and the data size (a place the storage cannot hold keeps the 8 MiB one): the blobs driver keeps the push mark free, so an application whose push mark is above 8 MiB (the club's is about 76 MB) stores no answer as a blob without it; the parity runner gives the push mark and 16 MiB. A configuration's `data_place` names the `simfs` behind its `data` port when the caller owns one: `hostsim_fault` arms it, its death is a crash and the next start revives it. `hostsim_fault` arms a `simfs` fault; a
`DIE` that fires makes the process crash at the end of that turn (it never runs the exit path, as a power loss), and
the next `hostsim_start` revives the directory (which also disarms its other faults). `hostsim_room(sim, free)` leaves
`free` bytes free in the data directory, `hostsim_room_back` gives the room back. `hostsim_push_mark(root)` is the
free space the root's host will need to take requests, known before any start: `root_push_mark` over the root's host
with the space reserve `evhost_drain_bytes`, as `root_start` computes it (`the_push_mark_is_known_before_the_start`
compares it with the running host's); `perf_bench sim` sizes its simulated data directory from it. `hostsim_state` reads a selector of
the running host. With no process running, `hostsim_records` visits the event file read-only and `hostsim_replay`
runs `evreplay` over it; both use the template's memory and tables, which only a running host uses.

## Choices where the contract is silent

- Section 8 names the fixture `lib/sim/hostsim/tests/fixtures/keys` (copies of `tk_tokens_*.c` and a JWKS of
  `tk_moduli.c`). Those tokens are valid for 600 s only, so exit item 8 (keys a day old) could not run on them;
  hostsim serves the parity fixture instead, whose tokens cover the whole case clock (the brief names it as the key
  fixture).
- "Service and operation" of section 8 are the request's host and path: the transport sees only the wire.
- A crash refuses the clients waiting at the listener, as a closed listening socket resets its queue; the next process
  accepts only clients that arrive after it.

## Tests

On a fixture application of their own (`tests/fixture_app.c`): Front with `outcall.queue`, `signin.check`,
`signin.fetch` and a desk module that answers every request with its token verdict and email. `hostsim_serve_test`,
`hostsim_slow_test` (a caller that arrives 100 ms into a 700 ms request is taken 600 ms later, the root's slow-turn line
with its parts, the same event file without it), `hostsim_listener_test` (the wait with nothing to watch, readiness, refused clients, no spin), `hostsim_https_test` (rules,
the `serve` hook for a request no rule takes, a blob place of the caller's size), `hostsim_wire_test` (the sent copy of
up to four extra header pairs and truncation), `hostsim_keys_test`,
`hostsim_life_test` (settles, lock, port, stop, crash and restart, a real-file port, a stall,
the comparison with `root_run`), `hostsim_crash_test` (a `DIE` at every write point of a call: one answer or none,
replay `SAME`), `hostsim_space_test` (low space holds requests; they are served in order when room returns),
`hostsim_quiet_test` (a pending wake, a far wake and a refusal to the clock, on `tests/wake.c`: one system that posts
`clock.wake`; the pinned dense quiescence points went with the dense clock),
`hostsim_asked_test` (on `tests/wake.c` with `tests/asked.c`, a desk module that asks for its own ticks: the simulated
clock drives the asked clock; a settle runs three owed seconds in two seconds after the first tick (which takes the
first, ruling CT1) and stops; a settle stops short of a wake two seconds away; a calm settle leaves a wake one
second away (CU2); no gap while every need is asked, a gap when the module forgets its wake; a client
reset as a step of `hostsim_asked_fuzz`, which runs runs, settles, resets, restarts and turns and fails on any gap),
`hostsim_local_test` (the opt-in local mode: starts without an issuer and without any exchange, answers the configured
credential with its configured email, refuses a missing or wrong credential, refuses a 31-byte credential and accepts
a 32-byte one, refuses issuer alone and audience alone in local mode, a non-opted app with any credentials file, and an
opted-in app with an issuer in enforce or log mode behaves as one that did not opt in).
The fixture binds Front's `clock.wake` to the clock too, so `signin.fetch` and `outcall` ask for their own ticks;
`tests/storm.c` reads seconds from the wall clock and the starts from `start_s`, because counted seconds lag between
asked ticks. `hostsim_cadence_test` (the dense cadence of every binding) went with the dense clock (P751, 12-15).

The key fetch of section 8 (ruling AR2), on the same fixture and the fixture's keys:

| File | What it proves |
|---|---|
| `hostsim_fetch_test` | `a_fetch_follows_every_start` (a stop, a crash and a restart each fetch again, reason `START`), `the_keys_are_empty_after_a_start_until_its_fetch` (J5), `tokens_are_no_keys_until_a_fetch_succeeds` (verdict 5 after a failed fetch, signed in after the next one), `a_fixture_token_signs_a_caller_in`, `a_fetch_answered_from_a_blob_fills_the_keys` (a document of 65,450 bytes, above the driver's inline limit), `a_keys_answer_stored_as_a_blob_reaches_the_demo_front` (the same answer counted in `outcall.blobs`) |
| `hostsim_storm_test` | `keysync_storm_test.c`'s token cases on the asked clock: a burst of 16 unknown-key calls starts one fetch, unknown keys every 30 seconds fetch every 90 seconds (a call 60 seconds after a start finds its age at 59, the start's second not counted, P737), an unknown key at age 59 waits and one at 60 fetches (61 wall seconds after the start), a start is never paced |
| `hostsim_echo_test` | `an_answer_refused_by_the_echo_check_is_said_once` (a secret held for the issuer host echoed in the keys answer: one line `hostsim: https: <host>: answer refused (<n> bytes): ...` captured through `say`, the secret itself in no line) |
| `hostsim_backoff_test` | its back-off cases: 60, 120, 240, 480, 900, 900; the hourly fetch after a success that follows failures (3,601 seconds after its end since the success mark, P737); `Retry-After` 1800, 7200 (capped at 3600), 0 and 30 (60) |

`tests/storm.c` steps the host turn by turn and notes each fetch's start and end in seconds counted by Front's ticks
(the book's seconds less the pace's age), so the gaps are exact whole seconds as in `keysync_storm_test.c`. A call
meant to be handled at a given age arrives half a second after the tick that brings the age before it: a turn pushes
its tick before the socket driver reads, so a call that arrives exactly at a tick's time is handled after that tick.
Two differences from today's test, both of the host and not of the pacing: a burst is 16 calls (`HOSTSIM_CLIENTS`),
not 100; the hourly fetch counts its hour from the end of the successful fetch (`ok_age_s` is set by the ended
status), which here is two ticks after its start, so the test measures the hour from the end. `keysync`'s
`wanted_without_a_clock_or_with_a_bad_reason_does_nothing` needs a hand-made `signin.keys_wanted`, which no client
can cause; `signin.fetch`'s own tests cover it.

The J1 test (`hostsim_j1_test`, `tests/j1_*.c`) runs its own application: two tool systems, `alpha` (system 1) and
`beta` (system 2), each with one subsystem in slot 1 holding `call.unwrap_<n>`, `declare.rows` with one tool, and an
echo module that answers every `call.asked` with its system, slot and tool; and a Front (system 3) of the real
generic modules, as the demo's Front composes them (`http`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`,
`endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`), declaring the families `alpha`
and `beta` with one action each and no people list. A reader signs in with the fixture's `service_reader` token. It
proves that both tools are accepted at addresses `{1, 1}` and `{2, 1}`, that each call is answered by its own system
only, that no envelope or `call.asked` reaches the other system, and that the file replays `SAME`.

## Key fetches answered from a blob

A key fetch whose answer goes to a blob needs Front to take `io.blob_stored` as an input; ruling AV1 has every system
that binds `outcall.request` to the HTTPS driver declare it, and `outcall.queue` folds it into `outcall.blobs`. The
fixture declares it, gives its `outcall.queue` the system number as `initial`, and
`a_keys_answer_stored_as_a_blob_reaches_the_demo_front` (`hostsim_fetch_test`) proves a 65,450-byte keys answer is
counted as one stored blob of the fixture's Front, fills the keys, and replays `SAME`.
