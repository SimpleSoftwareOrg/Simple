# agent: OpenCode and agy JSON event streams, line by line

A pure scanner for one-JSON-object-per-line streams from two engines: OpenCode (`opencode run --format json`,
top-level key `type`) and agy (top-level key `event`). The line itself chooses the engine. When a line has both
`type` and `event` at the top, it is an agy line. It keeps 224 bytes of state (`agent_scan`, plain data with no
pointer), so a stream can be read in chunks of any size and the state can be stored between chunks. It never
allocates.

```c
agent_scan scan;
agent_line line;
agent_input input = {.bytes = chunk, .len = len, .chunk = index, .offset = 0};
agent_begin(&scan);
while (input.len > 0) {
    size_t used = agent_feed(&scan, &input, &line);
    /* line.kind != AGENT_LINE_NONE: one line ended */
    input.bytes += used; input.len -= used; input.offset += used;
}
agent_finish(&scan, &line);   /* the last line, if it had no newline */
```

## What a line becomes

OpenCode lines (top-level key `type`):

| Line | Kind | Carries |
|---|---|---|
| `"type":"step_start"` | step | |
| `"type":"tool_use"` | tool | `part.tool` (40 bytes), `part.state.status` (completed, error, other) |
| `"type":"step_finish"` | usage | `part.tokens.input`, `.output`, `.reasoning`, `.cache.read`, `.cache.write`; `part.cost` in micro-dollars |
| `"type":"text"` | text | |
| `"type":"error"` | error | auth, quota, provider or other |
| any other object | unknown | |
| anything else | malformed | |

agy lines (top-level key `event`):

| Line | Kind | Carries |
|---|---|---|
| `step_update`, `agent_response`, `DONE` | answer | `usage.input_tokens`, `.output_tokens`, `.thinking_tokens`, `.cache_read_tokens`; `has_text` when `text_delta` is not empty; no cost |
| `step_update`, `tool`, `DONE` or `ERROR` | tool | `step_update.tool_name` (40 bytes), state completed or error |
| `init`; `user_input`; `agent_response` or `tool` in `ACTIVE`; `result` with status `SUCCESS` | quiet | known, nothing to count |
| `result` with any other status or none | error | class of `result.error` from the same message table |
| any other event, step type or state | unknown | |

`result.usage` is never read. Every line carries the chunk and byte offset of its first byte. A blank line is
skipped. Values inside arrays are never read, keys are matched to depth 4, and nesting deeper than 64 is malformed.
Key order inside a line does not matter.

An error's kind follows the factory runner's rules: status 401/403 auth, 429 quota, 500–599 provider (from
`error.status`, `error.statusCode` or `error.data.statusCode`); then `error.type` or `error.name`
`provider.auth`/`autherror`, or a message (`error.message`, `error.data.message` or `result.error`, first 64 bytes,
any case) with `invalid credential`, `unauthorized`, `authentication_error` or `authentication failed`, auth;
`provider.quota`, or a message with `quota` or `usage limit`, quota; `provider.internal`, `server_error` or
`network connection lost`, provider; else other.

## Tests

`agent_lex_test` (structure), `agent_fields_test` (OpenCode values), `agent_agy_test` (agy values and layout) and
`agent_scan_fuzz`, which checks that any input read whole, byte by byte or seven bytes at a time gives the same
lines.
