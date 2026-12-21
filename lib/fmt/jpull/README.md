# jpull

`jpull` is the streaming (pull) reader for RFC 8259 JSON. It reads one document from caller-provided chunks and
returns one token per call: object and array brackets, keys, strings, numbers, the three literals, the end of the
document, a request for more input, or an error. It has no DOM and does no allocation.

## What it reads

- The caller declares a `jpull_t` (240 bytes, at most 256), a scratch buffer and optional limits.
- `jpull_feed` passes a chunk of any size; `jpull_next` returns tokens in document order.
- Key and string text is decoded UTF-8 (NUL bytes allowed); number text is kept verbatim.
- Offsets are absolute byte offsets from the first byte ever fed and do not depend on chunking.
- After `JP_END` or `JP_ERROR` the state is sticky and `jpull_feed` returns false.

## Limits

- `max_depth` is the number of open containers: default `JPULL_MAX_DEPTH` (64), largest accepted `JPULL_DEPTH_CAP` (128).
- `max_string` is the maximum decoded length of a string or key; `SIZE_MAX` means only the scratch limits it.
- The scratch must hold the longest decoded string or key, or the longest number text; a longer token is `JPULL_E_NOMEM`.
- `limits.skip_overlong` validates and skips a token longer than the scratch and returns `overlong` with empty text.
- Schema mode (`jpull_schema`) declares up to `JPULL_SCHEMA_MAX_KEYS` (32) keys for an object, nested at most
  `JPULL_SCHEMA_NEST` (4) objects deep. An undeclared key is `JPULL_E_KEY`; a repeated key is `JPULL_E_SYNTAX`.

## Error contract with `jdom`

- The values of `jpull_err_t` `JPULL_OK` through `JPULL_E_ARG` equal `json_err_t` `JSON_OK` through `JSON_E_ARG`.
- On rejection, jpull reports the same error code and byte offset as `jdom` under the same depth and string limits.
- Whitespace, strings, UTF-8, escapes, surrogates, numbers, literals and trailing data follow `jdom` byte for byte.
- One documented difference: without a schema jpull does not detect repeated object keys, because that needs memory.
- `JPULL_E_KEY` is schema mode only and has no `jdom` counterpart.

## Tests and fuzz targets

- Directed tests cover tokens, errors, chunking, limits, depth, schema mode, skip-overlong rules and reuse.
- `diff_corpus_*_test`, `diff_enum_test` and `schema_diff_test` compare jpull with `jdom` on a corpus.
- `jpull_diff_fuzz` drains a document with jpull and checks the verdict code and offset against jdom.
- `jpull_chunk_fuzz` uses the first bytes to choose chunk sizes and checks the token stream equals a whole read.
- `jpull_skip_fuzz` skips one complete value at a depth chosen by the input and checks the next token against a full read.
