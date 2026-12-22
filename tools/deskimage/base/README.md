# tools/deskimage/base

Stateless helpers behind `tools/deskimage`: address parsing and classification, hostname and interface checks,
playbook token matchers, and error-message formatting. The public header is `deskimage_base.h`; every function
uses caller storage and the package has no allocation, no recursion, no variable-length arrays, and no mutable
state. Limits are in `deskimage_base.h`.

## Addresses

`deskimage_address_parse` accepts strict dotted-decimal IPv4 with four octets, no leading zeros, and each octet
0 through 255, and the RFC 4291 IPv6 forms with hexadecimal groups, one `::`, and an optional dotted IPv4 tail
in the final position. It refuses unspecified addresses (`0.0.0.0`, `::`), IPv4 multicast (`224.0.0.0/4`),
IPv6 multicast (`ff00::/8`), and `255.255.255.255`. Loopback and other unicast values are accepted. Output is
the canonical dotted IPv4 text or the lowercase compressed IPv6 text with the longest run of zero groups
(length at least two, first on a tie) shortened to `::`. `text` holds up to 45 bytes plus a NUL.

## Hostnames, interfaces, tokens

- `deskimage_hostname_check`: lowercase ASCII name of 4..128 bytes, labels of 1..63 bytes from `[a-z0-9-]`,
  at least one dot, no leading or trailing hyphen in any label. It refuses uppercase, empty labels (including
  a trailing dot), wildcard, scheme, port, path, whitespace, and decimal, octal-like, hexadecimal or IPv6
  address literals. Backslash escapes and bytes outside ASCII are refused.
- `deskimage_interface_check`: 1..15 bytes matching `[a-z][a-z0-9_-]*`.
- `deskimage_text_matches_name`: 3..32 bytes matching `[a-z][a-z0-9_]*`.
- `deskimage_text_matches_sha256`: exactly 64 lowercase hexadecimal digits.
- `deskimage_text_matches_crop_ref`: `none`, or a SHA-256 hex digest, `:`, a tolerance `0..100`, and an
  optional `:` and delta `0..255`; decimals have no leading zero except `0`.
- `deskimage_text_matches_control_label`: 1..64 bytes of printable ASCII `0x20..0x7e`, with no leading or
  trailing space.
- `deskimage_text_matches_uint` and `deskimage_text_parse_uint`: decimal `0` or nonzero digits without a
  leading zero; parsing saturates at `UINT64_MAX` instead of overflowing.
- Closed sets: fields (`title` through `event_url`), media (`image_1` through `image_4`), keys (`Enter`
  through `Space`), qids (`session_alive` through `choose_next_step`), preconditions (`session_alive`
  through `host_allowed`), step kinds (`move` through `wait`), and preview items (fields or media).
- `deskimage_text_ascii_lower_matches`: exact case-sensitive equality with the given word.

## Errors

`deskimage_error_*` builds `path:line: text`, `path: text`, or bare text in the 1024-byte error buffer and sets
`error.set`; the text helpers return `false`. `deskimage_put_repr` quotes a token, preferring double quotes when
it holds a single quote and no double quote, and escapes quotes, backslash, tab, CR, LF and non-printable
bytes as `\xHH` with lowercase hex digits. `deskimage_address_parse` clears the error first and sets one on
refusal; `deskimage_hostname_check` and `deskimage_interface_check` set one on refusal and leave it untouched
on success.

## Tests and fuzz

`tests/` holds direct tests through `deskimage_base.h`: `deskimage_base_address_test`, `deskimage_base_hostname_test`,
`deskimage_base_interface_test`, `deskimage_base_text_test`, and `deskimage_base_error_test`.
`deskimage_base_fuzz` feeds arbitrary bytes to the address parser and hostname check: an accepted address
re-parsed from its canonical text gives the same text, and an accepted hostname has only bytes from
`[a-z0-9.-]`.
