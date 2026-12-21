# desk shared club_calls_parse

Stateless parser for the club MCP JSON-RPC answer used by `systems/desk/work/club_calls`.
It turns an answer body into a job or refill argument, and keeps the pure integer helpers used by the module.

## Limits and failure cases

- Outer envelope: JSON-RPC `2.0` object with `result` or `error`; depth limit 68; saved text limit 16384 B.
- Inner answers: claim status `none` or `job`; report and renew status `ok` or a refusal, with the exact field
  and range rules of the module README.
- Any malformed JSON, unknown or duplicate key, bad hex, bad range, or mixed inline and referenced text is rejected.
- No allocation, no writable static data, no I/O, no state.

Tests: `tests/club_calls_parse_outer_test.c`, `tests/club_calls_parse_inner_test.c`, and fuzz targets
`tests/club_calls_parse_outer_fuzz.c`, `tests/club_calls_parse_inner_fuzz.c`.
