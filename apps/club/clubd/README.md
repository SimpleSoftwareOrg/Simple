# clubd: the club server binary

`clubd` is the club's new binary (`plan/wave5/port.md` 4.8 and H12, task T605g), in the form of the demo binary
(`apps/demo/root`): `main.c` is one call, `root_main(&clubd_root_config, count, words)`. `clubd_root.h` declares the
configuration and `clubd_root.c` defines it with the club application (`apps/club/app`, T605f): the template
`club_host`, the bindings `club_bindings`, the start check `club_check`, program `clubd`, front system `CLUB_FRONT`,
issuer kind `MCP_SIGNIN_ISSUER`, the selectors `signin.keys` and `endpoints.table`, and the venue settings
`club_settings` (`apps/club/venue`, T679a: the iCash map, Viva tills and D1 brands from the credentials file), and the `/media` page. Targets: `root` (the
configuration), `status` (the `status` command and the dispatch `clubd_dispatch` that `main.c` calls), `clubd` (the binary), `kit`
(the test kit).

```
clubd serve --dir D --port P [--origin O]... [--credentials PATH] [--media-port P --media-origin O]
clubd status --dir D
```

## The `/media` page

`page/media.html` and `page/media.js` are built into the binary (`media_page`, `media_script`) and served by
`lib/drv/mediaserve` when the server is started with `--media-port`. A person looks at a case file by its number or adds a
picture or video to a case. The page only sends what was typed; access is decided by `cases.gate` on every request. The lengths in
`clubd_root.h` are those of the two files: change them together (`page_test`).

- "Save an original" gives owners the stored file and shows the SHA-256 of the bytes that arrived, to compare with the one in the case export.
- Parts are sent one after the other, and a 503 is tried again 3 times after a growing wait.
- When the end of an upload is not confirmed (the connection was lost, a 404, a 409 or a fourth 503), the page says to look at the case before
  sending the file again, as it may have been added. A 409 does not mean missing parts here: `done` is sent only after a 200 for each.
- A file is shown in the page (`<img>`, `<video>` with byte ranges) and never offered as a download; Close and leaving the page
  take it away. It cannot stop a screenshot, a photo of the screen, or saving a picture by a long press.
- The first 12 bytes of a file are read before anything is sent: HEIC and other unknown files are refused at once. An iPhone
  video (`.mov`) is taken. The video brands are the list of `media_sniff` (`lib/drv/media`): change both together, or a file is refused
  only after it was sent.
- A case export is meant to be passed on, so it is saved as a file: fetched once (one request is one entry in the audit), then given to the
  browser as `export-<case>.txt`. A 409 (no file now) and a 404 are told as text.
- There is no inline style or script, and nothing is loaded from another address.

## `clubd status --dir D`

Folds `D/events.raw` once, read-only, with `evreplay_run` in `fold_only` mode over the club template (`club_host`: its plan
tables, scratch and replay memory, which a status run never shares with a server), as `tools/dump/new` does, and prints the
system-scope selector `outside.status` of Outside in a fixed form, one line each, on standard output:

```
replay records=<n> torn_bytes=<n>
pull system=pos last_ok_utc=<s> last_failure_utc=<s> outcome=<n> running=<0|1>
pull system=access ...
pull system=website ...
pull system=viva ...
```

Times are UTC epoch seconds (0: never), so no reader parses a local time. The four systems are those of the `sync status`
view (`pos` iCash, `access` the key fetch, `website` D1, `viva`), in its order. Since every start folds `rt.started`, which
empties `outside.status`, a `last_ok_utc` above 0 is a successful pull of the server that wrote the file, since its last start:
this is what the deploy path (`simple-private` `deploy/vm`) reads from a copy of the live file to see that a new binary pulls.
A server started on a copy could not show it, as its own start empties the status.

When the file holds records of a newer build, they are skipped as the server skips them, and one line on standard error
says so: `clubd status: newer build: <s> systems, <c> catalogs ahead, <r> records skipped`. Standard output keeps its five
lines and the exit code is 0: the deploy path accepts only that exact form, so nothing may be added to it before
the deploy path on the VM accepts it.

Nothing is written: a fold-only replay only reads (`tools/dump/new`'s `no_side_file_is_written`, and `never_writes_the_data_directory`
here), and the directory is opened with `clubd_status_table`, the libc table of `lib/io/posix_fs` with every call that makes a
directory or changes a file refused (`mkdir`, `write`, `ftruncate`, `fchmod`, `renameat`, `unlinkat`: `-EROFS`; `openat` stays
libc's, since only `lib/io` makes system calls), so a missing directory is not made, and a torn tail is reported (`torn_bytes`),
never cut. Exit codes: 0 printed, 1 the directory
or the event file cannot be read (`clubd status: cannot read the event file: replay result <evreplay_rc>` on standard error) or
standard output failed, 2 usage (`usage: clubd status --dir D`). Any other first word goes to `root_main` unchanged.

The command line, the start-up refusals, the exit codes and the lines are those of today's `clubd`
(`systems/club/root/clubd`) minus `import` (H12): the host's root (`lib/drv/root`) gives them. Exit codes: 0 a signal,
1 a start failure, 2 usage, 3 an append to the event log failed. The signin access line keeps its prefix `clubd:`
(AW3); the club application has no `ROOT_DRIVER_DROP` binding, so the exit line `dropped <n>` (AX7) never appears.

## Tests

All but `main_test` run the real `root_run` over `lib/sim/hostsim`'s world (simulated clock, files, listener and HTTPS
transport; `tests/kit.c` stops the process on its first turn after it listens) and read the lines it said.

| Target | Tests |
|---|---|
| `usage_test` | exit 2 and the usage line for each odd command line: no command, an unknown command, `import`, no `--dir`, no `--port`, a port of 0, above 65535, with a non-digit, of six digits, each of `--port`, `--dir` and `--credentials` twice, an unknown option, a value missing, a positional word, an empty value, a value of 4,097 bytes, a ninth origin |
| `accepted_test` | the command lines that are not refused: any order, a port with leading zeros, eight origins, a value of 4,096 bytes |
| `credentials_test` | exit 1 and the line for a missing credentials file, a path without a name, a missing directory, a file over 16,384 bytes, an invalid line (named by number, never a value), a file or a start without `ACCESS_ISSUER`, without `ACCESS_AUDIENCE` |
| `access_test` | the `ACCESS_*` refusals (mode, issuer without https or host, audience too long or with a space, reader with a space) and the starts with `log` or no mode |
| `start_test` | data directory, blob directory, held lock, poisoned file, port in use (all exit 1 and no serving line), the serving line, a restart, a torn end cut and said |
| `exit_test` | exit 0 and replay `SAME`, exit 3 on a failed append, a restart after it, the low-space line and its recovery |
| `kept_test` | with a blob place as large as the data disk, `tools/list` asked three times leaves a `STORED` row; after a stop, `blobs/` emptied or each blob overwritten, the restart answers `tools/list` three times with status 200 and the first answer's bytes and says the rebuild once; with `blobs/` whole it rebuilds nothing |
| `people_test` | `serves_people_over_mcp_in_simulation`: a fixture token of `hostsim` (`tools/parity/keys`, S2) signs `caller01` in; `people list`, `people add` and `people list` are answered over MCP and the file replays `SAME` |
| `main_test` | the production `root_main` with this configuration: `import` is usage (exit 2); an unreadable credentials directory exits 1 and makes no directory |
| `page_test` | the page and its script are the two files, whole; no inline style or script, no other address |
| `status_newer_test` | `a_newer_log_is_read_and_the_skipped_records_are_said`: a served file with an added OPEN whose first catalog lists one more kind, and two records of that kind: exit 0, the line on standard error, the five lines on standard output |
| `status_test` | `prints_each_systems_last_pull_as_the_server_folded_it` (a served file with the key fetch: each line equals the running server's own `outside.status`, `access` above 0, `pos` and `viva` 0), `never_writes_the_data_directory` (names, sizes and the file's bytes unchanged), `reports_a_torn_tail_and_keeps_it` (5 torn bytes reported, the file unchanged), `a_missing_event_file_is_a_failure` (exit 1, one error line, no file made), `a_sink_that_refuses_a_line_is_a_failure`, `odd_status_command_lines_are_usage` (exit 2), `a_missing_directory_is_a_failure_and_not_made` (exit 1), `the_read_only_table_refuses_every_change` (-30 for each changing call; `openat` and the read calls are libc's) |

## Refusals of today's `clubd` that this binary does not carry

- `clubd import --dir D FILE` and its usage form: `import` is H12's cut (exit 2 here).
- `the access adapter is not registered` (ACCESS_E): there are no adapters; the root checks the values itself.
- `cannot start: the clock, the listener or the HTTPS client did not initialise` has the root's text,
  `root: cannot start: ...`; `cannot open the event log: ...` has the root's `cannot open the event file: <code>`.
- The usage line has no `| clubd import ...` half.
- Added by the root: `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters`.
