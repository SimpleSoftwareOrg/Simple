# lib/fmt/jdom

Pure JSON (RFC 8259) parser, read-only DOM, checked number conversions and compact serialiser.
No I/O, no allocation outside the caller's arena, no recursion and no writable static data.

## Parsing

`json_parse(arena, input, limits, output)` parses one JSON value from `input` into the caller's
`core_arena_t`, writing the result to `*output.root` and the offset to `*output.err_offset` (if non-NULL). On success
`*output.root` is the DOM root and `*output.err_offset` is 0. The DOM and every decoded string,
key and number text live in the arena, so `input` may be overwritten or freed afterwards. On failure `*root`
is NULL, the arena is rewound to its state before the call and `*err_offset` is the first bad byte offset
(or the input length when input ends too early). `json_parse` returns a `json_err_t`.
`json_limits_default()` returns `{64, 8 MiB, 1 MiB, 1048576}`.

Grammar: a single value surrounded by optional JSON whitespace; UTF-8 input; strings reject raw control
bytes, overlong forms, surrogates and code points above U+10FFFF; escapes include `\uXXXX` surrogate
pairs; numbers are `-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?`; object keys are compared decoded and
repeats are rejected. A UTF-8 BOM and empty or whitespace-only input are errors.

## Limits

`json_limits_t` fields: `max_depth` (0..64), `max_input` (0..8 MiB), `max_string` (decoded bytes of any
string or key), `max_elements` (every value, keys excluded). Values outside the two hard caps fail with
`JSON_E_LIMIT` at offset 0 before any input is read; an input longer than `max_input` fails with
`JSON_E_LIMIT` at `max_input`. Depth overflow is `JSON_E_DEPTH` at the offending opening bracket, a
string or key over `max_string` is `JSON_E_LIMIT` at its opening quote, and the first value past
`max_elements` is `JSON_E_LIMIT` at that value.

## Access and Conversion

Accessors tolerate NULL and wrong types: `json_type`, `json_len`, `json_at`, `json_key_at`, `json_obj_get`,
`json_get_bool`, `json_get_str`, `json_number_text`, `json_get_i64`, `json_get_u64`. `json_at` and
`json_key_at` follow source order; `json_obj_get` compares decoded keys byte for byte. `json_get_i64` and
`json_get_u64` accept only integer literals in their range (`-0` is 0 for `i64`; `u64` rejects any leading
minus); fraction and exponent literals fail. `json_write(buf, root)` appends the compact serialisation of
any subtree or root to a `core_buf_t`. The streaming writer is `lib/fmt/jw`.

## Errors

`JSON_OK` (0), `JSON_E_SYNTAX`, `JSON_E_DEPTH`, `JSON_E_LIMIT`, `JSON_E_NOMEM` (arena too small),
`JSON_E_UTF8`, `JSON_E_NUMBER`, `JSON_E_ARG` (NULL root or arena, or NULL input pointer with length > 0).
On failure the arena is restored and the error offset is as described in `jdom.h`.

## Tests and Fuzz Targets

Thirteen `c_test` targets cover syntax, limits, numbers, strings, UTF-8, values, round trips, arena use,
complexity and survivor inputs. Two `c_fuzz` targets run under libFuzzer: `jdom_parse_fuzz` walks every
node of a parsed default-limit document and checks slice bounds, UTF-8, container lengths and integer
conversions; `jdom_limits_fuzz` selects depth, string and arena limits from its first bytes and checks
monotonicity and refusal codes against the header.
