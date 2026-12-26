# lib/fmt/qmp

Pure QEMU Machine Protocol (QMP) wire codec for newline-delimited JSON.
No I/O and no allocation.

## Encoding

Each encoder writes one compact JSON object followed by `\n` into a caller-provided `core_buf_t`:

- `qmp_encode_capabilities`: `{"execute":"qmp_capabilities"}\n`.
- `qmp_encode_abs_move`: `input-send-event` with absolute `x` and `y` axes (`0..32767`).
- `qmp_encode_button`: `input-send-event` with button name (`left`, `middle`, `right`, `wheel-up`, `wheel-down`, `side`, `extra`) and `down` flag.
- `qmp_encode_key`: `input-send-event` with qcode string (`[a-z0-9_]+`, at most 32 bytes) and `down` flag.
- `qmp_encode_ups`: one `input-send-event` that lets go of the keys and then the buttons it is given.
- `qmp_encode_screendump`: `{"execute":"screendump","arguments":{"filename":"...","format":"png"}}\n`.

Encoding uses `lib/fmt/jw`.
Bad arguments return `QMP_CODEC_ARG` without writing to the buffer.
Invalid UTF-8 in `filename` returns `QMP_CODEC_UTF8`.
An undersized output buffer returns `QMP_CODEC_OVERFLOW`.

## Parsing

`qmp_parse_line` parses one newline-delimited JSON line using `lib/fmt/jpull` and caller-provided `qmp_codec_scratch`.
At most one trailing `\n` and one preceding `\r` are stripped.
Empty lines and embedded `\r` or `\n` are rejected.

The root value must be a JSON object carrying exactly one of:

- `QMP`: greeting (`QMP_MSG_GREETING`). Extracts `version.qemu.{major,minor,micro}` when all three are valid `uint32_t` numbers.
- `return`: success reply (`QMP_MSG_RETURN`). Validates and skips the value.
- `error`: error reply (`QMP_MSG_ERROR`). Requires string fields `class` and `desc`. Both are stored bounded and NUL-terminated.
- `event`: asynchronous event (`QMP_MSG_EVENT`). Requires a non-empty string name and validates optional `timestamp` (`seconds` as `int64_t`, `microseconds` in `0..999999`).

Unknown keys (such as `id` or `data`) are validated and skipped.
On any error, `*out` is cleared to `QMP_MSG_NONE`.

## Limits

- Error class buffer: 64 bytes (63 content bytes plus NUL).
- Error description buffer: 256 bytes (255 content bytes plus NUL).
- Event name buffer: 64 bytes (63 content bytes plus NUL).
- Key qcode length: 1..32 bytes.
- Absolute pointer axis: 0..32767.
- Timestamp microseconds: 0..999999.
- JSON nesting depth: 16.
- Parser scratch buffer: 512 bytes.

Strings longer than their destination buffer are truncated on a UTF-8 boundary and marked with `*_truncated = true`.
Strings longer than the 512-byte scratch are validated completely by `jpull`, stored empty, and marked truncated.
