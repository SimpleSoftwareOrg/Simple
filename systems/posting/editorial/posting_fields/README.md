# posting_fields

Reads single values out of the arguments of the posting tool. Stateless; `posting_ask` is its user.

- `posting_fields_parse_hex`: a lowercase hexadecimal id or hash of exactly the wanted size; all zero is refused.
  `posting_fields_format_hex` writes one, without a closing zero.
- `posting_fields_parse_images`: a JSON list of at most `EDITORIAL_IMAGES_MAX` picture names (a-z, 0-9, `-`, at most 32
  bytes) into fixed slots, or the `POSTING_REASON_*` that says what is wrong.

`tests/posting_fields_test.c` covers the edges and `tests/posting_fields_fuzz.c` feeds both parsers any bytes.
