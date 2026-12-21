# posting_utf8

Pure shared helper for `systems/posting` that measures how many bytes of a UTF-8 string fit a byte limit without
splitting a code point.

`posting_utf8_prefix(bytes, len, limit)` returns the length of the longest valid UTF-8 prefix within `min(len, limit)`.
It stops before an invalid sequence, an overlong or out-of-range code point, a lone continuation byte, a truncated
sequence, or a NUL byte. A NULL pointer or a zero limit returns 0.
