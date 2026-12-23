# posting.channels gbp_common helper

Values that the request codec and the answer parser of `../gbp` share: civil time and its offset, RFC 3339 times, the number of
characters in UTF-8 text, and the forms of post names and addresses. No state, no events, no module is read.

- `src/gbp_time.c`: times.
- `src/gbp_utf8.c`: text, names, the location in a name, the letters of a place id, and addresses.
- `tests/gbp_common_test.c`: pinned limits, civil time and offset conversion, RFC 3339 parsing, UTF-8 count, post names and URLs.
- `tests/gbp_common_refusal_test.c`: null arguments, boundary values, unsafe characters and overlong names and URLs refused.
