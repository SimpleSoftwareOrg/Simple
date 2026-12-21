# posting.content shape

Formatter adapter extracted from `systems/posting/shared/posting_content`. It turns one `posting.content`
publication view into `posting_content_shape_out` using `lib/fmt/post` image, title, and text picks.

It holds no state, does no I/O, and calls no clock. The public declaration and view types stay in
`posting_content.h`; this helper implements `posting_content_shape` for the shared content selector tests.
