# lib/fmt/a2uiwire

Pure A2UI v1.0 JSON-lines wire codec for Simple's Unix-socket transport, matching JUI's `unix:` framing.
No I/O, no allocation, no recursion, no mutable static data; caller supplies all buffers and scratch space.
There is no stream/line framer: splitting the byte stream into lines, discarding over-long lines, and
resynchronising after a bad line are the driver's job.

## Wire contract

- One compact JSON object per line, terminated by `\n`, UTF-8 encoded.
- Inbound lines from JUI are bounded by `A2UI_MAX_INBOUND_LINE` (16,384 content bytes **excluding** the
  trailing `\n`, equal to `UI_LINE_MAX` in `docs/ui-stream.md`). One trailing `\n` is stripped first.
- Outbound lines from Simple are bounded by `A2UI_MAX_OUTBOUND_LINE` (65,536 bytes including `\n`).
  `UI_OUT_LINE_MAX` bounds a whole surface unit, so a single line can use the whole unit budget.
- `"version"` must be exactly `"1.0"` in both directions.
- See the "Wire" section of `docs/ui-stream.md` for session lifecycle, access control, error handling,
  and all decided rules.

## Field capacities

- `version`: 31 bytes (`A2UI_VERSION_CAP = 32`, Simple's own cap; must be `"1.0"`).
- `name`: 255 bytes (`A2UI_NAME_CAP = 256`, Simple's own cap).
- `surfaceId`, `sourceComponentId`: 255 bytes each (`A2UI_SURFACE_CAP = A2UI_COMPONENT_CAP = 256`, JUI's caps).
- `timestamp`: opaque text, at most 63 bytes (JUI writes 24, at most 29) (`A2UI_TIMESTAMP_CAP = 64`, Simple's own cap).
- `code`: at most 63 bytes (JUI's codes are at most 24) (`A2UI_CODE_CAP = 64`, Simple's own cap).
- error `path`: 256 bytes (`A2UI_PATH_CAP = 257`, JUI's cap); over-long values are truncated at a UTF-8 boundary
  and flagged (`path_truncated = true`) rather than refusing the error line.
- error `message`: 255 bytes (`A2UI_MESSAGE_CAP = 256`, Simple's own cap); over-long values are truncated at a UTF-8
  boundary and flagged (`message_truncated = true`) rather than refusing the error line.
- Embedded `\u0000` in strict string/identifier fields (`version`, `name`, `surfaceId`,
  `sourceComponentId`, `timestamp`, `code`) is refused with `A2UI_REASON_BAD_FIELD`.

## Inbound decoding (`a2ui_decode_line`)

Accepts one client line (with or without a single trailing `\n`) and produces an `a2ui_in_event_t`
with `raw_line` holding the content span:

- `A2UI_IN_ACTION` — `"version":"1.0"` and `"action"` containing `"name"`, `"surfaceId"`,
  `"sourceComponentId"`, `"timestamp"`, and optional `"context"` (object), `"userMessage"`, and
  `"metadata"` exposed as unparsed `a2ui_span_t` spans into the line. Unknown members are skipped.
- `A2UI_IN_ERROR` — `"version":"1.0"` and `"error"` containing `"code"`, `"message"` (cut-and-flag),
  and optional `"surfaceId"` and `"path"` (cut-and-flag). Unknown members are skipped.
- `A2UI_IN_RENDERER_FUNCTION_RESPONSE` — `"version":"1.0"` and `"rendererFunctionResponse"` (raw span).
- `A2UI_IN_CALL_AGENT_FUNCTION` — `"version":"1.0"` and `"callAgentFunction"` (raw span).
- `A2UI_IN_DATA_MODEL_WRAPPER` — `{"message": M, "metadata": {"a2uiRendererDataModel": ...}}` (raw span).
- `A2UI_IN_REFUSED` with `reason` set to one of `A2UI_REASON_BAD_ARG`, `A2UI_REASON_TOO_LONG`,
  `A2UI_REASON_EMPTY`, `A2UI_REASON_BAD_UTF8`, `A2UI_REASON_BAD_JSON`, `A2UI_REASON_DEPTH`,
  `A2UI_REASON_NOT_OBJECT`, `A2UI_REASON_UNKNOWN_KIND`, `A2UI_REASON_BAD_FIELD`,
  `A2UI_REASON_MISSING_FIELD`, or `A2UI_REASON_BAD_VERSION`.

Unknown top-level keys are refused with `A2UI_REASON_UNKNOWN_KIND`. Duplicate top-level kind keys are
refused with `A2UI_REASON_BAD_JSON`. Embedded newlines before the trailing `\n` are refused with
`A2UI_REASON_BAD_JSON`.

## The number of a press

The client may give each press a number. It stands in an action as a string at
`metadata.extensions.org_simplesoftware_jui_press`:

    0123456789abcdef-7

16 hexadecimal digits in small letters (the session, 64 bits), a minus, and a decimal number from 0 to 4,294,967,295
without leading zeros (the input record in that session). **This form is fixed for ever:** `ui.action` stores the line
as it came, so stored events hold it. A number has exactly one spelling, so the answer names it with the same bytes.

- `a2ui_press_of(event, &press)` gives the number of a decoded action. Anything else is "no number": another form,
  another place, no string, or `extensions` or the number twice. The action is decoded all the same, and `press` is
  all zeros. Actions inside a data model wrapper are not decoded, so they have no number here.
- `a2ui_encode_answered(out, &press)` writes `{"version":"1.0","juiAnswered":{"press":"0123456789abcdef-7"}}\n`: the
  answer to this press is there.
- `a2ui_answered_of(line, &press)` reads that line back, with or without the `\n`. It takes only the bytes that
  `a2ui_encode_answered` writes; the same JSON with blanks is no answer.

The number is a label. It gives no right, and two equal ones prove nothing. Send the answer only on a connection whose
own action carried a number: an older client answers an unknown message with an error.

## Outbound encoding

All encoders write one compact JSON line ending in `\n` into a caller-supplied `core_buf_t` and return
`A2UI_OUT_OK` on success, or an error code (`A2UI_OUT_BAD_ARG`, `A2UI_OUT_OVERFLOW`, `A2UI_OUT_BAD_UTF8`,
`A2UI_OUT_BAD_JSON`, `A2UI_OUT_DEPTH`). Caller-supplied JSON fragments are parsed with `jpull` and
re-emitted token by token through `lib/fmt/jw` using a caller-supplied `a2ui_out_scratch_t`, never pasted:

- `a2ui_encode_create_surface` — `{"version":"1.0","createSurface":{"surfaceId":...,"catalogId":...}}\n`
- `a2ui_encode_update_components` — requires `components_json` to be a single JSON array and writes
  `{"version":"1.0","updateComponents":{"surfaceId":...,"components":...}}\n`
- `a2ui_encode_update_data_model` — requires `value_json` to be a single JSON value and writes
  `{"version":"1.0","updateDataModel":{"surfaceId":...,"path":...,"value":...}}\n` (omitting `"path"`
  when `has_path` is `false`)
- `a2ui_encode_delete_surface` — `{"version":"1.0","deleteSurface":{"surfaceId":...}}\n`

On any failure, the output buffer is truncated back to its starting length. Note that if `core_buf_t`
overflows because the caller's buffer was full, `core_buf_t`'s sticky overflow flag stays set until
`core_buf_init` is called again.

## Fixtures and fuzz targets

- `tests/session.server.jsonl` — four server lines (`createSurface`, `updateComponents`, initial
  `updateDataModel`, and incremented `updateDataModel`).
- `tests/session.client.jsonl` — one client `add` action line.
- `tests/press.client.jsonl` and `tests/press.server.jsonl` — five actions with the number of a press, and the
  answer to each in the same order. They are for the client's own tests too: change them only together.
- `a2uiwire_fuzz` — feeds arbitrary bytes to `a2ui_decode_line` and checks kind/reason/span/NUL invariants. It also
  puts damaged numbers into an action and an answer: the action is never lost, both readers agree, and what they
  accept is written back equal.
- `a2uiwire_out_fuzz` — feeds arbitrary bytes to all five encoders and checks every `A2UI_OUT_OK` line is
  a single compact UTF-8 JSON object ending in `\n` within `A2UI_MAX_OUTBOUND_LINE` (or writes nothing).
  Every answer is read back equal.
