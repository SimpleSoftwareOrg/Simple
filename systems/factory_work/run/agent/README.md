# agent: OpenCode's JSON event stream, line by line

A pure scanner for the stream `opencode run --format json` prints (OpenCode 2.2.0, the image's pin): one JSON
object per line. It keeps 224 bytes of state (`agent_scan`, plain data with no pointer), so a stream can be read in
chunks of any size and the state can be stored between chunks. It never allocates.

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

| Line | Kind | Carries |
|---|---|---|
| `"type":"step_start"` | step | |
| `"type":"tool_use"` | tool | `part.tool` (40 bytes), `part.state.status` (completed, error, other) |
| `"type":"step_finish"` | usage | `part.tokens.input`, `.output`, `.reasoning`, `.cache.read`, `.cache.write`; `part.cost` in micro-dollars |
| `"type":"text"` | text | |
| `"type":"error"` | error | auth, quota, provider or other |
| any other object | unknown | |
| anything else | malformed | |

Every line carries the chunk and byte offset of its first byte. A blank line is skipped. Values inside arrays are
never read, keys are matched to depth 4, and nesting deeper than 64 is malformed.

An error's kind follows the factory runner's rules: status 401/403 auth, 429 quota, 500–599 provider (from
`error.status`, `error.statusCode` or `error.data.statusCode`); then `error.type` or `error.name`
`provider.auth`/`autherror`, or a message (`error.message`, `error.data.message`, first 64 bytes, any case) with
`invalid credential`, `unauthorized` or `authentication_error`, auth; `provider.quota`, or a message with `quota` or
`usage limit`, quota; `provider.internal`, `server_error` or `network connection lost`, provider; else other.

## Tests

`agent_lex_test` (structure), `agent_fields_test` (values) and `agent_scan_fuzz`, which checks that any input read
whole, byte by byte or seven bytes at a time gives the same lines.
