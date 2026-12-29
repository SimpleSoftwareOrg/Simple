# approval

Pure package that shapes the approval row of one post into a card for the `post_approval` block.

`face_approval_table` is the joined read `club.approval`: an outer card row with `id` and `yes_words`,
and optional lists `who` (the person and the moment, or only the moment for a look-only login) and `why`
(the short clause when an approval ended). `face_approval_fill` reads the single row of `posting.one_yes`
and writes the card and its lists. It holds no state, reads no clock, performs no I/O and allocates no
memory.
