# apps/desk/ctl_spool: desk control request codec and spool processor

`apps/desk/ctl_spool` encodes and parses the desk control request files, processes queued spool files into work
events, and holds the shared desk control state types. It performs no allocation, keeps no writable static data,
and depends on no module of `apps/desk/ctl`.

## Request layout

`desk_ctl_parse_request` and `desk_ctl_format_request` handle one line of at most `DESK_CTL_REQ_FILE_MAX` (256)
bytes with printable ASCII bytes (`0x20..0x7e`) and one optional trailing newline. Fields are separated by single
spaces. A request is `<kind> <version> <site> [<minutes> | <plan_hex> <content_hex>] <time_us> <nonce_hex>`.

- `kind` is `clear`, `rest`, `enable`, `disable`, `look`, `nolook`, `yes`, or `noyes`.
- `version` is `1`; `time_us` is a positive decimal `int64_t`.
- `site` is a valid site name of 3 to 32 bytes.
- `minutes` is present only for `rest`, from 1 to `DESK_CTL_REST_MAX_MINUTES`.
- `plan_hex` and `content_hex` are present only for `yes`: the SHA-256 of the page plan and of the content of the job, 64 lowercase hex digits each.
- `nonce_hex` is `16` lowercase hex digits (`DESK_CTL_NONCE_BYTES` is 8 bytes).

`desk_ctl_write_request` and `desk_ctl_write_clear_req` validate the spec, read the wall clock and random port,
format the request, and write it atomically as mode `0600` to `<time_us_20_digits>-<nonce_hex>.req`. Returned
files and event bytes are unchanged from before the split.

## Spool processing

`desk_ctl_process_spool` checks the spool directory owner and mode, lists at most `DESK_CTL_SPOOL_LIST_CAP` (32)
entries, and handles one request per call. A bad file type, owner, mode, read, or request removes the file and
records the reason in status. `desk_ctl_spool_handle` rejects an unknown site, an already applied request, or a
clear while the console is locked or a run is active, and a `look` for a site whose page plan is not loaded
(`no_page_plan_of_site`) or is not for our own test pages (`not_our_test_pages`), and a `yes` for the same two reasons, for another plan than the loaded one (`other_page_plan`) or while a page
run is active (`run_active`), and otherwise pushes the work event and queues the pending
file. `desk_ctl_finish_spool` and `desk_ctl_spool_finish_pending` remove the pending file once its event is stored
or refused. `desk_ctl_ignored_entry` and the pending clear record at most `DESK_CTL_IGNORED_CAP` (32) ignored files
and one pending request in caller state. Every stored count and length is bounds-checked before use.

## Tests

`tests/desk_ctl_spool_request_fuzz.c` is the request parser and formatter fuzz target.
`apps/desk/root/tests/desk_root_ctl_test.c` and `desk_root_site_ctl_test.c` cover spool clear, ignored files,
restart, and site control status.
