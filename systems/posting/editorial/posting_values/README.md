# posting_values

Stateless value checks and narrowing helpers for `systems/posting` subsystem `editorial`, extracted from
`systems/posting/editorial/posting_setup`. It holds no state, does no I/O, and calls no other module.

## Checks and limits

- `posting_values_all_zero(bytes, count)`: true when all `count` bytes are zero.
- `posting_values_narrow_u8(value, out)`: fits `0..255`; false when `out` is NULL or `value` exceeds 255.
- `posting_values_narrow_u16(value, out)`: fits `0..65535`; false when `out` is NULL or `value` exceeds 65535.
- `posting_values_narrow_u32(value, out)`: fits `0..4294967295`; false when `out` is NULL or `value` exceeds that.
- `posting_values_narrow_i32(value, out)`: fits `-2147483648..2147483647`; false when `out` is NULL or outside.
- `posting_values_valid_name(text)`: 1..32 bytes, each `a-z`, `0-9`, `_` or `-`; NULL or other bytes refused.
- `posting_values_valid_lang(text)`: exactly 2 bytes, each `a-z`; NULL, other lengths or bytes refused.
- `posting_values_valid_https_url(text)`: 9..256 bytes, starts with `https://`, the next byte is not `/`, `?` or
  `#`, and every byte is printable ASCII `0x21..0x7E`.
- `posting_values_valid_route_val(text)`: 1..64 printable ASCII bytes `0x21..0x7E`; NULL, empty or other bytes
  refused.
- `posting_values_valid_term_text(text)`: 1..64 bytes of valid UTF-8, no byte below `0x20` and no `0x7F`; overlong,
  surrogate, out-of-range, truncated and lone continuation sequences refused.
- `posting_values_parse_hex_id(text, out)`: exactly 32 lowercase hexadecimal digits `0-9a-f`, decoded to 16 bytes.
- `posting_values_hash_bytes(bytes, len, out)`: SHA-256 of `bytes[0..len)` into `out`, zeroed on failure.
- `posting_values_zone_valid(zone)`: both offsets in `-64800..64800`; months 0/0 require equal offsets and zero
  hours; otherwise both months are `1..12`, hours `0..23`, and the months differ.
- `posting_values_same_email(left, left_len, right, right_len)`: equal lengths in `3..64` and equal bytes ignoring
  ASCII case.
- `posting_values_ticket_valid(event)`: tool `0..159`, reserved 0, caller `1..3`, and args bytes `0..65472`.
- `posting_values_want_section(section, target)`: true when `section` is 0 (all) or equals `target`.
- `posting_values_owner_len_ok(count, lens, idx)`: for `idx < count` the length is `3..64`; otherwise it is 0.

## Layout

- `posting_values.h`: public declarations and the email length constants.
- `src/posting_values.c`: the checks and their private helpers.
- `tests/posting_values_test.c`: one test per check with accepted and refused edges pinned by value.
- `tests/posting_values_fuzz.c`: fuzz target over the string checks and the hex id parser.
