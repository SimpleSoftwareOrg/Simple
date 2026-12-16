# outside.icash document helper

`icash_doc` reads the JSON document the POS answers with: a reader over `jpull` that hands out one token at a time, the values
(numbers, cents, texts), and the survey of the whole document: its status, the class and text of its message, the shape of its
data, the total and the ids of a write. It is pure: no state, no events, no module rule. A helper of the `icash` subsystem
(ruling BU1), used by `icash.parse_menu`.

It came out of `icash_parse_menu`, which had reached the 2,000-line package limit. What the parser makes of a document (the
rows, the pages, the verdicts, the walk) stays there.

| Function | Does |
|---|---|
| `icash_doc_open`, `_next`, `_skip`, `_key_index` | opens a body, the next token (an unfinished body is an error), passes over one whole value, the place of a key in a list |
| `icash_doc_u32`, `_cents`, `_string`, `_blank`, `_zero` | one value; a number may come as a JSON number or as a text, `null` is 0 only where the caller allows 0; the digits and the rounding are `icash_text`'s |
| `icash_doc_message_class`, `_reason` | the class of an error message; its text cut to 64 bytes on a character, control bytes as spaces |
| `icash_doc_read_survey` | the survey; `false` unless the body is one object, whole, with each known key at most once |

The tests are `tests/icash_doc_test.c`; `icash_parse_menu`'s fuzz target runs the reader on damaged documents.
