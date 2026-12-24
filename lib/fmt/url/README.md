# lib/fmt/url: base domains, host checks and the HTTPS URL splitter

Pure C17, static memory only, no allocation, no I/O and no writable static data.
`url.h` is the public header. `src/base.c` holds base-domain validation and normalisation.
`src/split.c` holds the byte check, host validation, authority parser and URL splitter.

## What it accepts

- `url_base_is_valid`: a non-empty byte string of `a-z`, `0-9`, `.` and `-`. It does not require labels or reject `..`.
- `url_base_normalize`: removes one exact lower-case leading `http://` or `https://`, then one trailing `/`, then the
  remainder must satisfy `url_base_is_valid`. It appends to the caller's `core_buf_t`.
- `http_host_valid`: a DNS name of labels 1..63 bytes from `A-Za-z0-9-`, not starting or ending with `-`, separated
  by single dots, total length 1..253, or a strict dotted-quad IPv4 literal without leading zeros. If the last label is
  all digits or `0x`/`0X` plus hex digits, the whole host must be a four-octet quad.
- `http_authority_parse`: `host` or `host:port`, no userinfo and no brackets. The port is 1..5 decimal digits, no
  leading zero, value 1..65535. With no port the default is 443.
- `http_url_split`: an `https://` scheme (letters in either case), an authority, then a `/` path. `host` and `target`
  are slices of the input. `target` runs from the first `/` after the authority to the first `#` or the end, so a
  fragment is dropped. The host is case-preserved and excludes its port.
- `http_url_opens`: may a person be sent to this address? Yes when a browser goes to the host that a reader sees in it. The scheme is `https://` in small
  letters, then `host` or `host:port` as above up to the first `/`, `?` or `#`, or to the end; a path is not needed. So a name before the host
  (`https://name@host`), the same written `%40` or `%2540`, a `\` and a control byte are refused. Behind the host an `@` is an ordinary sign.

## Limits and refusals

- `HTTP_MAX_URL` is 8192 bytes; a longer URL is `HTTP_E_URL`.
- Every URL byte must be `0x21..0x7E` and not `\`; otherwise `http_url_byte_bad` is true and the URL is `HTTP_E_URL`.
- `http_url_split` returns `HTTP_E_SCHEME` for any non-`https` scheme, `HTTP_E_URL` for an oversized URL, a bad byte,
  userinfo, brackets, a bad host, a bad port or a missing `/` path, and `HTTP_E_ARG` for a NULL output pointer or a
  missing input pointer with non-zero length. On every error `*out` is untouched.
- `url_base_normalize` returns `URL_E_INVALID` for an empty value, a value with no domain left after stripping, or a
  domain with bytes outside `a-z0-9.-`. It returns `URL_E_OVERFLOW` when the output buffer cannot hold the whole result
  plus its NUL terminator; an append is all-or-nothing, so a full buffer is refused, never cut.

## Layout

- `url.h` is the public header. `src/base.c` and `src/split.c` are the implementation.
- `tests/url_test.c`, `tests/url_base_test.c`, `tests/url_edge_test.c` and `tests/survivor_url_test.c` are the tests.
- `tests/url_opens_test.c` holds which addresses may be opened.
- `tests/url_split_fuzz.c` fuzzes accepted URL splits, slice order, reconstruction, authority parsing and byte checks.
- `tests/url_normalize_fuzz.c` fuzzes base normalisation, validity, idempotence, exact fit and buffer refusal.
