# tools/lake/usage/record

Two records, each one line with tabs: `usage_answer` (a model answered) and `usage_limit` (a limit stood at this share).
Pure: no files, no clock. The other packages of `tools/lake/usage` read and write their tables with it.

## Rules of a line

- The columns stand in the order below, with one tab between two columns. The line has no line end; the caller adds it.
- **Unknown is an empty field, never 0.** The tokens, the share and the reset may be unknown.
- A text is printable ASCII (`0x20` to `0x7e`), at most 64 bytes, an account at most 32. Only the texts marked "never
  empty" must be there. Anything else is refused, by the writer too.
- A number is a plain decimal of at most 64 bits: no sign, no leading zero. A time ends at 9223372036854775807, a share at
  4294967295.
- A line that is read writes back byte for byte.

## `usage_answer`, 15 columns

| Column | What |
|---|---|
| id | the answer's id, never empty |
| harness | `claude`, `agy` or `opencode` |
| time_ms | milliseconds since 1970, UTC |
| time_from | `record`: the time stands in the record; `file`: it is the change time of the file |
| account | label of the account |
| session, agent, agent_type, model | texts |
| fresh, cache_read, write_5m, write_1h, out_text, out_think | tokens, six separate kinds; no kind contains another |

## `usage_limit`, 8 columns

| Column | What |
|---|---|
| account | label of the account |
| session | the session that saw the limit |
| window | name of the limit window, never empty |
| time_ms | when the limit stood there, milliseconds since 1970, UTC |
| used_ppm | used share in parts per million, 1000000 is all of it; may be more |
| reset_ms | when the window starts again |
| refused | `1`: a call was refused, `0`: not |
| source | who said so |

Known windows: `five_hour`, `seven_day` and `seven_day_overage_included`. Any other name is kept as its own window.

## Memory

A `usage_answer` has about 400 bytes and a stack frame may have 512. So records live in static memory of a program and
are passed by pointer, never as locals. A buffer for the writer needs `USAGE_ANSWER_LINE_BYTES + 1` or
`USAGE_LIMIT_LINE_BYTES + 1` bytes. When a line does not fit, the writer says `false` and the buffer is as before.

## Tests

`usage_answer_test`, `usage_limit_test`, and `usage_record_fuzz`: raw bytes and almost right lines for both readers; every
accepted line writes back byte for byte and reads back to the same record.
