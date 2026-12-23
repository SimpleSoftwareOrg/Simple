# posting.content shape

Formatter adapter extracted from `systems/posting/shared/posting_content`. It turns one `posting.content`
publication view into `posting_content_shape_out` using `lib/fmt/post` image, title, and text picks.

It holds no state, does no I/O, and calls no clock. The view type stays in
`posting_content.h`; the request, the answer and `posting_content_shape` are declared here.

Tests: posting_content_shape_test.c, posting_content_shape_refusal_test.c, posting_content_shape_fuzz.c.
A refused view returns false and zeroes the output; a null argument leaves it untouched.
