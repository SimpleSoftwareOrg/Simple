# desk shared club_calls_parse

Stateless parser for the club MCP JSON-RPC answer used by `systems/desk/work/club_calls`.
It turns an answer body into a job or refill argument, and keeps the pure integer helpers used by the module.

## Limits and failure cases

- Outer envelope: JSON-RPC `2.0` object with `result` or `error`; depth limit 68; saved text limit 16384 B.
- Inner answers: claim status `none` or `job`; report and renew status `ok` or a refusal, with the exact field
  and range rules of the module README.
- Any malformed JSON, unknown or duplicate key, bad hex, bad range, or mixed inline and referenced text is rejected.
- `club_calls_classify_error` turns a refusal text into a verdict; `bad_content` means that the post may not go out.
  `club_calls_refusal_why` gives its reason as a closed code (`CLUB_WHY_*`, `0..12`); an unknown text is `CLUB_WHY_OTHER`.
- `club_go_parse` reads the club's answer to the question before an act: `go` with its twelve fields or `stop` with its seven, each exactly once,
  no other field, nothing after it, no nested value. Anything else gives false and an answer that is all zero. A stop with a code that this build does not
  know is still a stop. `club_go_differs` compares a go with what was asked and names the first difference (`CLUB_GO_OTHER_*`); without an account named it
  is never the same. An account is 1 to 160 bytes and follows `desknames_valid`
  (`lib/fmt/deskplan/names`), the rule for every visible name; the side that takes the name from a person uses the same function. It calls nobody and stores nothing.
- No allocation, no writable static data, no I/O, no state.

Tests: `tests/club_calls_parse_outer_test.c`, `tests/club_calls_parse_inner_test.c`, `tests/club_go_test.c`, and fuzz targets
`tests/club_calls_parse_outer_fuzz.c`, `tests/club_calls_parse_inner_fuzz.c`, `tests/club_go_fuzz.c`.
