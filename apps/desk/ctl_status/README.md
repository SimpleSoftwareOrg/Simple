# apps/desk/ctl_status: status text helpers, status file reader, and net counter status

`apps/desk/ctl_status` holds the status formatting and status-file read helpers shared by `apps/desk/ctl` and
`apps/desk/root`. It has no state of its own and depends on no module of `apps/desk/ctl`.

## What it holds

- `desk_ctl_status_put_kv`, `desk_ctl_status_put_u64`, and `desk_st_put_i64` append one `key=value\n` line to a
  caller-owned `core_buf_t`. `desk_st_put_i64` writes `INT64_MIN` as `-9223372036854775808`.
- `desk_st_put_site_u64` and `desk_st_put_site_str` append `site.<name>.<field>=<value>\n` lines.
- `desk_st_lock_reason_name`, `desk_ctl_status_stop_reason_name`, `desk_st_claim_outcome_name`, `desk_st_club_stop_name`, and
  `desk_st_report_outcome_name` map byte codes to fixed names and return `"unknown"` or `"none"` outside their table.
- `desk_st_put_job` appends `job`, `job_step`, and `job_phase` from an active club job or an active run.
- `desk_ctl_eval_status_text` reads the worker status file text and appends the `desk_worker status` lines.
- `desk_ctl_parse_net_counter` parses the net counter file line and `desk_ctl_put_net_status` appends its status lines.

## Status text layout

Each line is `key=value` followed by a newline. Site lines use `site.<name>.<field>=<value>`. The status reader finds
the first line starting with `updated_utc=` and parses a non-negative decimal second count after it. A running text,
including `local_checks_asked`, `local_checks_matched`, `local_checks_model`, and `local_checks_no` when present, is
copied unchanged; an older status file without those lines still reads.

## Failure cases

`desk_ctl_eval_status_text` returns false and writes `worker=not_running` with `reason=missing` for null or empty
text, `reason=bad_file` when no valid non-negative `updated_utc` line exists, and `reason=stale` with `updated_utc`
when the age exceeds `max_age_s` or the current time is negative. A running text without a final newline gets one.

## Net counter layout and limits

The net counter file is read with a bounded read of at most `DESK_CTL_NET_COUNTER_MAX` (64) bytes. It holds one line
`refused_count <packets> <bytes>` with one optional trailing newline; each count is one to 20 decimal digits that
fits in `uint64_t`.

A missing, unreadable, non-regular, or malformed file writes `refused_connections=unknown`,
`refused_counter_age_s=unknown`, and `refused_counter_reason=missing` or `bad`. The counter age is the difference
between the supplied time and the file modification time in seconds, or `0` when the time is earlier.

## Tests

`tests/desk_ctl_status_text_test.c` covers the text helpers, name tables, and job lines.
`tests/desk_ctl_status_read_test.c` covers the status reader, local check lines, old files, and net status is in
`tests/desk_ctl_net_test.c`.
`tests/desk_ctl_net_fuzz.c` and `tests/desk_ctl_status_read_fuzz.c` are the fuzz targets.
