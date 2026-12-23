# posting_utf8

Pure shared helpers for `systems/posting` on UTF-8 text: how many bytes fit a byte limit without splitting a code point, and
whether a text says anything at all.

`posting_utf8_prefix(bytes, len, limit)` returns the length of the longest valid UTF-8 prefix within `min(len, limit)`.
It stops before an invalid sequence, an overlong or out-of-range code point, a lone continuation byte, a truncated
sequence, or a NUL byte. A NULL pointer or a zero limit returns 0.

`posting_utf8_says_something(bytes, len)` is false for a text of nothing but control characters, spaces, line breaks and
invisible characters (zero-width and direction marks, variation selectors, fillers, the blank braille sign, tag
characters). Bytes that are not UTF-8 count as something, so that the check of the encoding names them.
