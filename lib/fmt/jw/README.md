# lib/fmt/jw

Streaming compact JSON writer into a caller-supplied bounded `core_buf_t`.
No allocation, no recursion, no I/O, no mutable static data.

## Escaping

- `"` becomes `\"` and `\` becomes `\\`.
- Every byte below `0x20` becomes `\u00xx` with lower-case hex digits (newline is `\u000a`).
- Every other byte is written verbatim, including `0x7f`, `/`, and valid multi-byte UTF-8.
- Strings and keys must be valid UTF-8. Invalid UTF-8 in a string or key is a writer error:
  `json_w_ok` becomes false, the value or key is not written, and the error is sticky.
- Integers are decimal; `INT64_MIN` is written as `-9223372036854775808`.
  `json_w_number_text` writes caller-supplied number text verbatim and requires valid JSON number text.
- Commas and colons are emitted automatically.

## Failure behaviour

- Misuse sets a sticky error state: a value where an object needs a key, a key outside an object or
  with a key already pending, a wrong or missing container end, ending while a key is pending, a second
  root value, depth above `JSON_MAX_DEPTH` (64), or a NULL writer/buffer at init.
- Once `json_w_ok` is false, later calls do nothing.
- Buffer overflow is all-or-nothing per append and sticky in `core_buf_t`; `json_w_ok` becomes false
  and `json_w_done` is false. No append writes past the buffer capacity.
- `json_w_ok` is true while a document is still incomplete; `json_w_done` requires `json_w_ok`, one
  complete root value, all containers closed, and no key pending.

## Tests and fuzz target

- `tests/writer_test.c` covers exact output, escaping of every byte, UTF-8 rejection, number
  extremes, depth limit, overflow boundaries, misuse and sticky errors.
- `jw_roundtrip_fuzz` drives writer calls from fuzz bytes with strings and keys as input slices,
  capacities chosen from input, and extreme signed/unsigned numbers. When a document is complete it
  parses the output with `jdom` and walks the tree to compare every key and value in order. Incomplete
  but non-error output must not parse. A complete output is replayed into a one-byte-too-small buffer:
  it must fail with overflow and leave the guard bytes intact.
