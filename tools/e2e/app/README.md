# tools/e2e/app: the new runner (T600c)

The new side of the parity proof of `plan/wave5/port.md` section 6.1: it runs one case of `tools/e2e/case` on the
club application (`apps/club/app`, through `clubd`'s root configuration) in `lib/sim/hostsim`, with the real host, the
real drivers and simulated surroundings, and writes the case's transcript in the form `tools/parity/old` writes it. It
keeps the raw event file it wrote, may start from an event file placed as it is (`e2e_place`; the case kits
place seeds recorded on 2026-12-15 from the conversions `tools/convert` made of the old seed logs, before the
converters were deleted), and runs on `simfs` or on a real directory. Contract: the T600c row of port.md 11.1, section 6.1, decisions
D18, D23 and D39, rulings S2, AR1, AR2, AS1, AW4, AZ1 and AI4. It never links the old code: the two runners are two
programs.

No case touches the network, a deployed server, its file or its credentials. The only outside exchange the club
application makes in phase 3 is the key fetch of `signin.fetch`, answered by `hostsim`'s scripted transport.

## Interface

| Declaration | What it does |
|---|---|
| `e2e_prepare(runner, files, bodies)` | Binds a runner (caller storage, over 80 MB) to the data directory of the host (`files`, any `ports_kfs_t`: `simfs` or a real directory) and to the reader of scripted answer bodies; resets the counts |
| `e2e_run(runner, file, transcript)` | Runs a case read by `case_read` and appends its transcript; `E2E_OK` or the first failure (below), the transcript then holding the lines written so far |
| `e2e_place(runner, raw)` | Writes `raw` as `events.raw` of `runner->files` (replacing any), the file the next run starts from; false on a missing runner, files or bytes, or a failed write |
| `e2e_reply(response, tool_call, arena, text)` | The transcript text of one HTTP answer (below); true when it is an error |
| `e2e_crash_place(runner, place)`, `e2e_crash_watch(runner, service, operation)`, `e2e_crash_arm(runner, die_at)` | The crash hook (T677a): `place` is the `simfs` behind `files`; `die_at` arms a `DIE` at that step of it (counted from its `simfs_init`) at the start, and a crash it makes is a restart of the host, run on: a crash inside a `ticks` step restarts and then runs the seconds of the step still to come (P751), so a crash at any point of a step leaves the rest of the case its time. The runner counts in `runner->crash` the crashes, the requests sent again byte for byte (`repeats`, every service; `watched_repeats`, the watched operation only, for a service whose reads repeat byte for byte after a restart, as D1's do), the times the watched operation was sent and the step of its first sending (`served`, `served_at`), and the calls still open in the watched service's queue at the stop (`open_calls`) |
| `e2e_rc_text(result)` | The words of a result |
| `e2e_file_name()` | `events.raw`, the name the host gives its file |
| `e2e_program(count, arguments, report)` | The program `e2e_app` (`e2e_program.h`) |

Results: `E_ARG` (a NULL argument, a runner without files, a case without steps), `E_OPEN` (the host did not start:
`hostsim_init` or the root's start refused, a damaged file), `E_TOKEN` (a `token:` name the key fixture does not hold),
`E_BODY` (a scripted answer's body that cannot be read), `E_HOST` (the host ended during a step or did not stop at the
end), `E_SETTLE` (the host did not come to rest: `hostsim_settle` found it busy for 600 s, Front's declarations were
not complete 30 ticks after a start, a request was not answered,
or no client slot was free), `E_FULL` (a request, a reply, the transcript or the scripted answers did not fit).

## How a case runs

- **Start.** `hostsim_init` with `clubd_root_config` (the club application's template, bindings and check) and the
  runner's files as the data directory; the default credentials of `hostsim` (the key fixture's issuer, audience and
  reader, enforce mode). The wall clock is set to the time of the first step, a rule serves the fixture's JWKS for the
  issuer's host at the literal path `/cdn-cgi/access/certs` (rulings AR1, AR2), the host starts and runs to rest, so
  the start's key fetch is done before the first step. Then the runner rests until Front's declarations are
  complete: `endpoints_complete` over Front's `endpoints.table` and `declare.table`, read with `hostsim_state`
  (ruling BN2; until then Front answers every request 503 with `Retry-After: 1`), checked after every turn of the host
  (`hostsim_run_for` of 1 ms: a turn, the clock moving to the next tick when the host waits), so the rest ends at the
  step whose verdict completes the table and adds no quiet period. The bound is 30 ticks (30 simulated seconds): past
  it the case stops with `E_SETTLE` ("Front's declarations were not complete 30 ticks after a start"), never runs its
  steps. Today a new log is complete at Front's sixth tick, three ticks after the first rest; with Money's and
  Outside's families about twelve. A `crash` step's restart rests the same way (a full log is complete at once). The
  rest moves the simulated clocks, not the case's own time: a step's `at` sets the wall clock as before. A 503 inside a case is not waited out: it stays in the transcript as a failure.
- **Clock.** Before each step the wall clock is set to the step's time, so every input of the step carries the case's
  time in its head. A step later than the case clock first stalls the host by the difference (`hostsim_advance`: time
  passes while the process does not run), so the next tick carries the skipped seconds in `missed` as the loop
  computes them; a step earlier than the case clock only sets the wall clock back. `ticks n` runs the host `n` seconds
  (`hostsim_run_for`), one tick a second, and moves the case clock `n` seconds.
- **Clock under the asked clock (P751, ruling CU4).** The modules never see time run backwards. A fresh start boots 60
  seconds before the first step (`NEW_START_LEAD_S`); its rest must end before the step, or the case stops with
  `E_SETTLE`; then the clock moves forward to the step. From then on the runner never sets the wall clock back itself:
  a step later than the wall moves both clocks forward to it, a step at or before the wall (after a restart's rest)
  runs at the wall, where that rest ended. Under CU5 only `ticks`, a forward `at` and a start's or restart's rest move
  the wall: a forward `at` stalls the host to the step and settles calm there; a start's rest chases the wakes the start
  asks (`hostsim_settle_until` the first step: a fresh start's owed seconds never pass the step, a restart's never pass
  600 s from its rest; a steady backlog left owed there runs on in the case's own seconds, as on the old side). Only an explicit backward `at` sets the
  wall back. The runner records each step's case second and the second it ran at (`runner->settle`).
- **Rest.** After every step, the start and every restart the host settles (`hostsim_settle` and its bounded forms,
  below): every queued input, routed record and driver request is handled and every clock second owed within the
  settle's horizon is ticked. The runner replays nothing: replay checks every state after every step
  (ruling AW4) and stays off the step path.
- **Requests.** Byte for byte the requests of the old runner: `POST /mcp` with `Host: localhost`, `Content-Type:
  application/json`, `Accept: application/json, text/event-stream`, `MCP-Protocol-Version: 2025-11-25`, JSON-RPC id 1;
  `tools/list` with `params` `{}`; `initialize` asking for `2025-11-25` as client `parity` `1`. A credential is the
  header `Cf-Access-Jwt-Assertion`: none for `-`, the fixture token for `token:<name>` (a token name of `tokens.txt`, or
  an email of `emails.txt`), the decoded text for `raw:`. The reserved reader email of the fixture is a token like any
  other (ruling AS1). Each request is one client of `hostsim` arriving at the current time; a request longer than a
  client's 81,920 bytes is cut there and the client's stream ends.
- **Forms.** `family.action` is `tools/call` of the family with `action` added as the old runner adds it. An old tool
  name is resolved to its family and action through the actions of the club's tables (`club_tables`); a name no
  action runs is sent as given.
- **Transcript texts.** As the old runner: a call gives `isError` and `result.content[0].text` of an HTTP 200 JSON-RPC
  result; `tools/list` and `initialize` give `0` and the whole body; anything else `1` and `http <status>`, then a space
  and the body when there is one. `ticks`, `answer`, `crash`: `0` and nothing; `capture` as `tools/e2e/case` says.
- **Crash.** The process dies (`hostsim_crash`: no exit path, open connections dropped) and a new one starts on the same
  files, fetches the keys again and runs to rest.
- **Scripted answers.** `answer signin keys <status> <body>` queues one answer that replaces the fixture's JWKS for
  the next key fetch, oldest first (at most 8 waiting); the body is read when the step runs, through `bodies`, relative
  to the case file's directory in the program (`-` is an empty body). An answer for any other service is counted in
  `counts.kept` and never served: in phase 3 the club application calls no other service.
- **Outside services.** With `e2e_outside` the host gets the canary credentials of the chosen services (with
  their `_HOSTS` lines) and the venue text; requests to them reach hostsim's `serve` hook, take the first queued
  `answer` of their service and operation, or ask `runner->serve` when a test sets it, or are `UNREACHABLE` and counted in `counts.unanswered`; each is a line
  of the exchange log. Answer lines of an outside service that directly follow a step that calls the server, at the
  same case time (no `at` line between), are queued before that call runs (ruling CU2): they are the outside system's
  state, ready when the call's push asks, so a push that leaves inside the call's own settle finds its answer. Answers
  after `ticks` or `crash` steps, or after an `at` line, are queued when their own step runs. Every step but a start's rest settles with `hostsim_settle_calm`
  (ruling CU5): it ends when the host is calm, before the clock reaches a wake the step left, so a call costs no
  simulated second and a `crash` step after a call lands after the call's change is durable and before its push
  leaves (CU2). A call still unanswered when the host is calm (a parked call waiting for a tick) settles on with
  `hostsim_settle_until` 600 s on, until its answer. The caller gives a blob store of `E2E_BLOB_STORE_BYTES` with `e2e_outside_blobs`; the blob place is then the push mark and `E2E_FILE_ROOM` (`hostsim` `blobs`), since the 8 MiB default is below the push mark the blobs driver keeps free. When the caller gave a store and the push mark plus `E2E_FILE_ROOM` does not fit it, the start fails with `E2E_E_FULL` instead of falling back to the 8 MiB default (F512: Front's 4 MiB step and Trade's raised the club's mark to 90,276,224 bytes, past the old 100,728,832-byte store; it is 117,506,048 now. F532: House's step raised the mark to 91,333,032; with the file room that is 108,110,248, still inside the store, so it stays).
- **End.** A case that ran to its end stops the host (`hostsim_stop`, the root's exit path), so the file is closed as a
  process that ended would leave it. Under the asked clock the host first settles once more with `hostsim_settle_until` 600 s on (ruling CU6):
  a host that keeps running does the work already due before its state is read, bounded like a start's settle; a steady
  backlog still owed at the bound is left owed, and a case whose host is not calm within it stops with `E_SETTLE`.

## Choices where the contract is silent

- `hostsim` keeps 16 clients a run and its rules in a fixed order. The runner reuses the client table once every
  client in it is settled (`client_count` back to 0, counted in `counts.recycled`), so a case may make any number of
  requests; and it rebuilds the rule list at every scripted answer (`rule_count` back to 0, the waiting answers once
  each, then the fixture's JWKS for every other fetch), since the first matching rule answers. Both are fields of
  `hostsim`'s public structure; `hostsim` has no call for either.
- The seconds a step spends coming to rest are not in the case's clock. They make the new side count about two more
  seconds per step than the old side's wall clock shows; only timing can differ by it (accepted differences 4 and 7 of
  6.4), never a text, as long as a case does not place a step within two seconds of a deadline counted in seconds.
- Until 2026-12-15 the runner also converted an old seed log (`e2e_seed`, after dropping the records of ruling
  BA1's list, `e2e_drop_listed`); both went with `tools/convert`. The case kits' seeds are the event files those
  conversions wrote, recorded byte for byte (`tools/e2e/seeds`, each kit's `data/seed_<seed>.raw`).

## The program

```
e2e_app run <case file> <directory> <transcript file>
e2e_app sim <case file> <start event file or -> <transcript file> <event file>
e2e_app outside <services 1-7> <venue file or -> <case file> <start event file or -> <transcript file> <event file> <exchanges file>
e2e_app recorded <credentials file> <case file> <start event file> <transcript file> <event file> <exchanges file>
e2e_app lines <transcript file> <golden file>
```

`run` uses a real directory (`lib/io/posix_fs`, as `clubd`): an `events.raw` already there is opened, else a new one
is made; the file stays there. `sim` runs on `simfs` (64 MiB), starts from a copy of the start event file unless it is
`-`, and writes the event file it ends with to `<event file>`. Exit 0, 1 when
a case stopped (the transcript so far is written), 2 for usage or a file that cannot be read or written; messages go
to standard error. `outside` is `sim` with the outside services of `tools/e2e/outside` and writes the exchange
log to `<exchanges file>`.

`recorded` (CW7, the recorded-answer step of the cutover rehearsal) is `outside` with all three services, started on a
given event file, and with the given credentials file in place of the invented one: its lines
other than comments and `ACCESS_*` follow the simulator's own access lines (at most 32 KiB). Its exchanges file holds
only the step, service, route and status of each exchange (never a request, which carries secrets). It reports the
driver's `https:` lines and `recorded: answers left N, requests unanswered N, ...` on standard error, and exits 1 when
an answer was refused (`answer refused`), a template could not be filled, or a scripted answer was never asked for.

## Limits

Steps and captures as `tools/e2e/case`; a request or substituted arguments 2 MiB, of which a client sends at most
81,920 bytes; an answer 331,776 bytes (`hostsim`); JSON of a reply parsed in an 8 MiB arena; 8 scripted answers
waiting, 128 KiB each; a transcript 8 MiB in the program.

The `simfs` data area of the test kits (`tests/newkit.c`) and of `e2e_app sim` is
`e2e_disk_bytes()`: the club application's push mark `P` as `hostsim_push_mark(&clubd_root_config)` computes it from the
configuration (76,636,504 bytes with Money and Outside; with less free space the host takes no request, host 7.3) plus
`E2E_FILE_ROOM`, 16 MiB for the files of a case: its event file (the largest, `changes_full` on the full seed, 4,129,648
bytes), one cut side file (at most a group and its head, 4,194,392 bytes) and, until 2026-12-15, the converter's temporary and
moved copies of the seed (2 × 481,240 bytes), 9,286,520 bytes in all; the room is kept, so no case's disk changed. The storage behind it is `E2E_KIT_DATA` (128 MiB), the most a kit
holds; a disk that would pass it is refused at the kit's `simfs_init`. `the_disk_is_the_push_mark_and_the_file_room` pins the rule.

## Proof

- `new_run_test`: `a_case_runs_on_the_new_app` (the texts of the old runner's case, the `http.received` times are the
  case's, forward and set back), `same_case_twice_same_transcript` (and the same file, byte for byte),
  `keeps_the_new_file`, `a_placed_file_is_where_the_next_run_starts` (the file of one run, placed on fresh files, is
  where the next run starts), `an_unknown_token_stops_the_case`, `a_runner_without_files_refuses_the_case`.
- `new_clock_test`: `runs_to_quiescence_between_steps` (a `tools/list` right after the start and after a crash lists both
  families; a call right after a crash is signed in; one key fetch per start; every client settled),
  `ticks_carry_missed_seconds_as_the_case_moves_the_clock` (after the stall, one Front and one `people` tick carry at
  least the 100 skipped seconds: under the asked clock each counts from its own last tick (P751), every other Front tick
  none; the call times are the case's).
- `new_reader_limits_test`: `the_reader_does_its_daily_work` (greeting, a file submitted twice, the list, a reading, a broken one),
  `every_other_action_of_the_server_is_refused` (every row of Front's action table called as the reader: three reach a system,
  the others are refused with the sentence and no call is sent, so a row added later is covered), `another_service_token_may_use_no_action`,
  `the_door_itself_answers_a_service_token_nothing_else`.
- `new_access_test`: `a_fixture_token_signs_a_caller_in` (by name and by email; an expired token; no token; the reserved
  reader email; a raw header), `a_token_of_another_key_is_refused`, `scripted_answers_reach_the_key_fetch` (the second
  key's JWKS served to the key fetch lets its token in and locks the first key out; two key fetches, the start's and
  the trigger's, and none a second later: the paced refusals stay refusals), `an_unread_body_stops_the_case`,
  `an_answer_for_another_service_is_kept`.
- `new_golden_test`: `tools_list_and_initialize_equal_the_golden` (the whole transcript of `golden/listed.case`, the first
  `tools/list` of a start and `initialize`, split into lines equals `golden/listed.txt`, and the joined lines equal the
  transcript, both byte for byte; a change of a tool runs `tools/e2e/rerecord.sh listed` and commits the golden),
  `a_signed_in_caller_is_listed_the_same_tools` and `every_posting_tool_is_served_with_the_summary_of_its_front_row`.
- `new_lines_test`, `new_lines_fuzz`: `src/new_lines.h`, the form of the golden file. A break (a newline and one space)
  stands before each listed tool, before each action's text and argument schema, and between the entries of an object;
  `new_lines_join` drops every break. A text that holds a break itself is refused, so no change can hide in one.
- `new_same_bytes_test` and `same_bytes_print` (sharing `tests/samebytes.{h,c}`): plays the fixed session
  `same/session.case` from no file on `simfs` with all outside services answering (`serve` advances the simulated
  clock by `E2E_SECOND_MS` per outgoing call), stores blobs, performs reads, writes
  and a `crash` restart, and collects the sorted `<sha256 hex>  <place>/<name>` listing of `HOSTSIM_PLACE_DATA`
  (`data/events.raw`) and `HOSTSIM_PLACE_BLOBS` (`blobs/*`). There is no checked-in reference: `new_same_bytes_test`
  is a determinism test that plays the session twice from no file and fails unless the two listings are identical, and
  its `coverage` test asserts `starts == 2`, iCash/D1/Viva/blob/outside calls answered, and per-step success via
  `newkit_line_starts` for the first `sync.run` (step 2), `cash.add` (step 5, `5 0 Added entry 1.`) and the second
  `sync.run` (step 11).
  `same_bytes_print` writes the listing to standard output. `tools/e2e/same-bytes.sh <base-commit>` builds the printer
  at `<base-commit>` (temporary `git worktree` under `buck-out/same-bytes/`) and in the working tree, diffs the two
  listings and prints any differing lines. Exit codes: 0 when the listings are equal, or with
  `base has no same-bytes target: nothing to compare` when a successful `git ls-tree` confirms the base has no
  `tools/e2e/same-bytes.sh`; 1 only when the two listings differ; 2 on bad usage, a base that does not resolve to a
  commit (`git rev-parse --verify --quiet "$base^{commit}"`), any git error, a missing `.buckroot` in the base tree, a
  missing or dirty `gate/` work tree or a `gate/` HEAD differing from the index pin, a printer path outside that side's
  `buck-out` (or, for the head, inside `buck-out/same-bytes/`), an empty listing or one without `data/events.raw`, or a
  build or printer run that fails on either side (one line on standard error naming what failed).
  On every run without a remote cache, the base build in its fresh worktree fetches the toolchain archives again
  (~1.69 GB compressed: LLVM 19.1.7 ~1.65 GB, `llvm-libs` ~10 MB, Debian bullseye sysroot ~19 MB, `libgcc-10-dev`
  ~2.3 MB); the script prints that notice to standard error. Rule: a pull request that touches a host path that runs
  under `hostsim` (`lib/drv/`, `lib/rt/evhost/`, `lib/sim/`, the root's wiring) must give the same listing at its base
  and its head; club changes are free to change the bytes and need do nothing. CI runs the script only when it is hooked
  into the workflow (that hook is not part of this change). What the check cannot see: no `lib/io` code runs under
  `hostsim` (`b2 cquery --target-platforms toolchains//:linux_release "deps(simple//tools/e2e/app:new_same_bytes_test)"`
  shows it still links `lib/io/cabundle` (`cacert`, `cacert__gen`), `lib/io/httpsx`, `lib/io/posix_clock`,
  `lib/io/posix_fs`, `lib/io/posix_listen`, `lib/io/posix_net`, `lib/io/posix_rand`, `lib/io/rs256` and
  `lib/io/tls_stream`); the `crash` step (`new_restart` / `hostsim_crash`) happens at a settled point between file calls
  so lost syncs, reordered write/sync, torn or partial appends, and disk-full handling are not seen (no `simfs_fault`);
  drivers with no input in the session (`ROOT_SLOT_DROP`, `ROOT_SLOT_MEDIA`, `ROOT_SLOT_EXPORTS`, `ROOT_SLOT_CONSOLE`);
  file modes (`simfs_mode`) and the secrets place (`HOSTSIM_PLACE_SECRETS`). A socket-and-clock reorder is caught by
  `root_order_test`; what neither check sees is a change in how or when the socket and the clock push in one turn (the session
  has no turn where both push into Front's inbox; accepted limit, no change to the case format). A blobs-and-HTTPS reorder is
  caught by `root_order_test`; what neither check sees is a change in how or when the blobs and the HTTPS drivers push in one
  turn (the session has no turn where both push into Outside's inbox).
  The byte comparison does not see a swap of two drivers that never push into the same system's inbox in one turn (the run
  steps systems round-robin and takes one input per system per pass in inbox order). After the restart at most 3 of Outside's
  4 tick bindings are asked at once, so the clock cannot fill its 4-entry inbox. In the first boot the clock advances that
  would fill it end the case unsettled. `simple//lib/drv/root:root_order_test` (`lib/drv/root/tests/root_order_test.c`)
  covers the table order itself (failing unless the driver order registered by `root_loop_init` equals its listed names);
  together they are the guard for host changes. The order test checks the slot table only: a change in the turn logic of
  `lib/drv/loop` (for example iterating the drivers in another order, or how slot 0's held input is offered first) is
  invisible to it, and the byte comparison sees such a change only where the session has same-inbox overlaps (the clock and
  HTTPS into Outside).
  Recorded by the pipeline operator on a fresh clone of main at 5d5d8127 with this change applied, with
  `tools/e2e/same-bytes.sh` itself (the agent's container cannot run the script: its gate carries a local toolchain overlay,
  which the script refuses as a dirty gate; for this run the overlay's four BUCK files were hidden from git status, and they
  only redirect the pinned downloads, same sha256):
  - base = the proof base, tree unchanged: exit 0; `root_order_test` passes.
  - M1 (`ROOT_SLOT_BLOBS` and `ROOT_SLOT_HTTPS` swapped): exit 0 (not seen by the bytes); `root_order_test` fails:
    `lib/drv/root/tests/root_order_test.c:54: CHECK(check_order(fx_memory.loop.drivers, fx_memory.loop.config.driver_count))`
    (line number before the idle check was added).
  - M2 (`ROOT_SLOT_CLOCK` moved to just before `ROOT_SLOT_SOCKET`): exit 1,
    `-3c331b88184e05641141b119e6092e22321ad5fd1590266013f150dbfa9dec46  data/events.raw` /
    `+d503beab98ecb59aca96a053f06d835cb64399ab3918dd256963aba0a3eee90a  data/events.raw`; `root_order_test` fails (same line,
    line number before the idle check was added).
  - M3 (`ROOT_SLOT_CLOCK` and `ROOT_SLOT_CONSOLE` swapped): exit 0; `root_order_test` fails (same line, line number before the
    idle check was added; intended: any reorder must be acknowledged).
  - base = main at 5d5d8127 (has no `tools/e2e/same-bytes.sh`): exit 0, `base has no same-bytes target: nothing to compare`.
  - base = `0123456789abcdef0123456789abcdef01234567`: exit 2,
    `same-bytes: base commit does not resolve: 0123456789abcdef0123456789abcdef01234567`.
  - base = a proof base whose `tools/e2e/app/tests/same_bytes_main.c` has an added `#error proof` line: exit 2,
    `same-bytes: base build failed`.
  - base = a proof base whose `tools/e2e` tree object was deleted from the object store: exit 2,
    `same-bytes: cannot read tree of <that commit>`.
  - the same checkout reached through a symbolic link: the unchanged base gives exit 0, M2 gives exit 1 with the same two lines.
  - after every run: no worktree left (`git worktree list` shows only the checkout), `lib/drv/rootslots/rootslots.h` restored.
- `new_reads_test`: `every_books_read_answers_in_full` (`accounts`, `lines`, `suggest`),
  `every_cash_read_answers_in_full` (`list`, `balance`, `summary`, `counts`) and
  `every_invoices_read_answers_in_full` (`list_files`, `list`, `get`): a short invented story through Front and
  Money, then one whole reply per read tool, byte for byte. A change of one of these texts changes the pinned reply here.
- `new_books_writes_test`, `new_cash_writes_test`, `new_invoices_writes_test`: each write through the whole application,
  its reply and a read tool's whole reply after it. `every_books_match_write_is_read_back` (`match`, `unmatch`,
  `apply_suggestions`, `void`), `a_service_without_the_right_changes_no_line` (a service token that is not allowed is
  refused a `match`, and the next `lines` shows every line unmatched), `a_voided_cash_entry_is_read_back`,
  `till_cash_of_a_pulled_receipt_is_booked_and_read_back` (an invented receipt comes in through the icash pull with
  scripted answers, then `book_till`), `every_invoices_write_is_read_back` (`correct`, `link_payment`, `unlink_payment`,
  `mark_not_invoice`).
- `new_sync_reads_test`: `the_sync_tools_answer_whole`: the whole replies of `sync.status` and `sync.run`, and of
  `pos.list_products` after an invented menu came in.
- `new_icash_clock_test`: the nights the clocks change, with the till of `tests/nightfake.*`, which filters and sorts by its
  local time as iCash does: a receipt every three minutes around the change, no pull or a gap of 20 to 40 minutes at seven
  places, and every receipt stored exactly once.
- `new_secrets_test`: a story with all outside services answering (iCash, D1, Viva with its token call), tool calls of a
  person, of the service and of an expired token, and a restart; then every secret of `tests/secretscan.c` is looked for in
  the event file, the lake rows (hex), the blobs, the log and the replies: API keys, the iCash session, the Viva token and its
  Basic forms, and the claims and signatures of the Access tokens. `a_leaked_secret_is_found_*` puts each secret into each
  place and requires the scan to find it; a log with no line or a full one, and a place that cannot be read, fail.
- `new_icash_wait_test`: an add iCash did not answer, through the whole application with the stand-in of `tests/icashfake.*`
  (it lists an added item or category, late if the story says so): listed late it is sent once; lost it is sent again only
  after two listings at least 300 s apart, also with `sync.run` every 30 s; lost twice it stops with one notification.
- `new_icash_crash_test`: the same stories and the updates, each with the process dying at steps of the files around the
  send, then started again: nothing is sent twice that iCash shows, no change is lost, and the reads answer.
- `new_icash_till_test`: 2,300 receipts listed by the stand-in of `tests/tillfake.*` (150 in one second, 16 with the same time
  across the limit of 20 pages, numbers out of time order): every receipt is stored exactly once, also with the process
  dying at the limit or at the start of the next pull, and no page is asked for twice in a row.
- `new_website_test`: bookings against the stand-in of `tests/sitefake.*`, which keeps the website's rows, applies each
  write and answers reads from them. `the_reads_answer_whole` pins the replies of `calendar.upcoming`, `calendar.find`,
  `calendar.series`, `reservations.list` and `reservations.get`; a booking, a table change and a cancellation are each
  written once and read back; a write that landed without an answer is not sent again, and a lost one is.
- `new_website_crash_test`: the same changes with the process dying at each write step around the write, the check before it
  or the read of changes: at the end the website holds the change once, or the caller got no answer and nothing changed.
- `new_program_test`: `takes_a_real_directory` (`hostsim` on the real-file port, R5: two runs on one directory, the file
  kept and opened again, a body read beside the case file). The test runs the real-file port through
  `e2e_program_on` with a `posix_fs` table whose `fsync` does nothing: with every write flushed, the two boots
  took most of the 10 s ctest limit under san on a loaded runner, and without the flushes they take a tenth of a second,
  `runs_on_the_simulated_files_and_keeps_the_file` (from no file, then from the file it wrote; a missing start file is a
  usage error), `a_bad_command_line_is_refused`,
  `recorded_answers_meet_the_given_credentials` (a Viva answer carrying the merchant id is taken; the routes file holds
  no path), `a_recorded_answer_the_driver_refuses_fails` (an answer echoing the API key; the report names no value),
  `recorded_needs_a_readable_credentials_file`.
- `new_reply_test` and `new_reply_fuzz` (`e2e_reply` on any bytes, alone and after an HTTP 200 head).

## Layout

`e2e_app.h`, `e2e_program.h`: the interfaces. `src/new_open.c`: start, crash, stop, clock, ticks, rest, placing a start file.
`src/new_fixture.c`: the key fixture's files. `src/new_answers.c`: scripted answers as `hostsim` rules.
`src/new_request.c`: requests, clients and forms. `src/new_reply.c`: transcript texts. `src/new_run.c`: the steps.
`src/new_program.c`, `src/new_files.c`, `src/e2e_main.c`: the program.
`tests/newkit.*`: the test kit (a runner on `simfs`; `newkit_run_icash` plays a case whose icash answers the test gives). `tests/icashfake.*`: an iCash that keeps what it is sent. `tests/tillfake.*`: an iCash with many receipts, answering by `serve`. `tests/nightfake.*`: an iCash on the night the clocks change.
`tests/tillform.*`: its forms and local times. `tests/sitefake.*`: the website's
database. `tests/secretscan.*`: the search of
`new_secrets_test`.
