# lib/fmt/hooksig: check a webhook signature and answer a subscribe handshake

Two pure checks for the public HTTPS endpoint of the Page and Instagram comment and message sources. The endpoint reads the
whole body before checking, passes the header value, the app secret and the raw body here, and passes a GET query and the
configured verify token to the handshake check. The module allocates nothing, does no I/O, holds no mutable data and calls
only `lib/fmt/hmac` (SHA-256, key handling, constant-time compare and the strict hex decoder live there).

Contract in `hooksig.h`. Result codes (`hooksig_rc_t`):

| Number | Code | Meaning |
|---|---|---|
| 0 | `HOOKSIG_OK` | `hooksig_check` verified the signature |
| 1 | `HOOKSIG_MALFORMED` | `hooksig_check` got no `sha256=` header of exactly 64 hex digits |
| 2 | `HOOKSIG_MISMATCH` | `hooksig_check` verified the header and the tag is wrong, or key/body is NULL with a length |
| 3 | `HOOKSIG_ANSWER` | `hooksig_challenge` accepted the handshake and copied the challenge to `out` |
| 4 | `HOOKSIG_NOT_SUBSCRIBE` | `hub.mode` was present and not `subscribe` |
| 5 | `HOOKSIG_TOKEN_MISMATCH` | `hub.verify_token` was present and differs from the expected token |
| 6 | `HOOKSIG_MISSING` | the query was empty or one of the three required names was absent |
| 7 | `HOOKSIG_REPEATED` | a parameter name occurred twice in the query |
| 8 | `HOOKSIG_TOO_LONG` | query over 2,048, token over 256, challenge over 256, or output capacity too small |
| 9 | `HOOKSIG_BAD_BYTES` | bad argument, malformed pair, bad percent escape, or challenge byte outside 0x20..0x7E |

## Signed POST header: `hooksig_check(header_value, key, body)`

The signed form is a header value `sha256=<64 hex digits>`: the HMAC-SHA256 of the raw body bytes under the app secret.
`header_value` must be exactly 71 bytes. Bytes 0..6 must be the exact lower-case text `sha256=`; the 64 bytes after it must
be hex digits. Upper-case, lower-case and mixed-case digits are all accepted, as `hmac_hex_decode` accepts them. A header
that is longer, shorter, has another prefix, upper-case `SHA256=`, spaces, a NUL or any non-hex digit is `MALFORMED`.
A well-formed header is checked with `hmac_sha256_verify` over the full 32-byte tag, so every tag byte is compared and the
comparison is constant time. A wrong tag, wrong key, wrong body or any single flipped bit is `MISMATCH`.

The key and body may be empty: zero length with any pointer (NULL included) is the empty byte string. A NULL key or body
with a non-zero length is an argument error of `hmac_sha256_verify` and returns `MISMATCH`; a NULL header is `MALFORMED`.
Key and body have no length limit here; the module never copies them and reads only the bytes their lengths name.

## Subscribe GET query: `hooksig_challenge(query, expected_token, out)`

The handshake is a GET whose query has `hub.mode=subscribe`, `hub.verify_token=<token>` and `hub.challenge=<challenge>`.
On success the answer is exactly the decoded challenge bytes and `out->length` is set; `out->capacity` must be at least
that length and `out->bytes` must hold it. On any refusal `out->length` and the buffer bytes are unchanged. A NULL `out`,
a NULL `query.bytes` or `expected_token.bytes` with non-zero length, or a NULL `out->bytes` with `out->capacity > 0` is
`BAD_BYTES`. `out->bytes` may be NULL only with capacity 0; an empty challenge then fits and returns `ANSWER` with length 0.

The query is a sequence of `name=value` pairs separated by `&`. The first `=` in a pair splits name from value; an empty
query (length 0) has no pairs and gives `MISSING`. Any other empty segment (leading, trailing or double `&`), a pair with no
`=` and an empty name gives `BAD_BYTES`. Names are compared byte for byte and are not percent-decoded; values are
percent-decoded once. Decoding follows `lib/fmt/pct`: `%XY` with two hex digits of either case becomes that byte, `+` stays
`+` (never a space), every other byte stays unchanged. An incomplete `%`, a non-hex digit after `%`, or a NUL in a name is
`BAD_BYTES`. Unknown parameter names are still checked for duplicate names and valid percent escapes, then ignored. Duplicate
names are refused for any name, before its value is decoded.

Refusal order is: the query and expected-token length limits, the NULL rules, an empty query, then the query left to right
(per pair: form, duplicate name, percent decode, then the per-name rule and challenge capacity/printability). After the
whole query is parsed: a missing `hub.mode`, `hub.verify_token` or `hub.challenge` is `MISSING`; a present mode other than
the exact decoded text `subscribe` is `NOT_SUBSCRIBE`; a token that differs is `TOKEN_MISMATCH`; else `ANSWER`. Values may
be empty: an empty mode is `NOT_SUBSCRIBE`, an empty expected token matches only an empty request token, and an empty
challenge is a valid `ANSWER` of length 0.

Limits, each inclusive at the stated maximum and refused at one more:

- query: 2,048 bytes (2,049 gives `TOO_LONG`);
- `hub.verify_token` decoded value and `expected_token`: 256 bytes each (257 gives `TOO_LONG`);
- `hub.challenge` decoded value: 256 bytes (257 gives `TOO_LONG`), and each decoded byte must be printable ASCII 0x20..0x7E;
- output buffer: at least the challenge length (one byte short gives `TOO_LONG`).

The token compare always runs all 256 byte positions and folds the length equality into one accumulator: it never exits
early on a length difference or on the first differing byte. The guards read only bytes present in each slice, so neither
slice is read past its length. The bounds on both token lengths (256) are checked before the compare.

## Stack and wiping

`hooksig_check` uses 136 bytes of stack in the release build (120 under the sanitizers): the 32-byte decoded tag and a
64-byte copy of the hex digits handed to `hmac_hex_decode`. `hooksig_challenge` uses 424 bytes in release (312 under the
sanitizers, plus a 56-byte non-inlined `hooksig_percent_decode` frame under san): a 256-byte scratch for decoded values,
the scan context and locals. The scratch holds decoded `hub.verify_token` bytes; a volatile-store loop clears all 256 bytes
before every return, on success and on every refusal, so no token bytes remain on the stack. The key is never copied into a
module buffer; it goes directly to `hmac_sha256_verify`, which wipes its own key material. The token never leaves the module.

## What the caller must do

- Read the whole body first; never check a prefix or a streaming part. Pass the exact header value of the single signature
  header (`X-Hub-Signature-256`), not a concatenation of several headers of that name.
- Compare the header of exactly one name; ignore other header names and do not fall back to a weaker form.
- Never log the key, the verify token, the signature header value or the body; the module never does.
- Treat every result other than `HOOKSIG_OK` for `hooksig_check` as unauthenticated, and every result other than
  `HOOKSIG_ANSWER` for `hooksig_challenge` as a refusal.
- Supply an `out` buffer whose capacity is at least the challenge you will accept (up to 256 bytes).
