# editorial.yes_sheet

One read for the post page: the approval row of one post, with the words of its state beside it.

`yes_sheet_collect` runs `yes_rows_put` into the caller's buffer and adds the cell `yes_words` to the same
row. The row holds `id`, `yes`, `yes_words`, `person`, `at` and `why`; a post that is not there has no row.
With `hides_person` the row has no person, as in `yes_rows`. `yes_sheet_parse_id` reads the 32 signs
of a post with the same rules as `posting_values_parse_hex_id`. `yes_sheet_words_of` maps `counts` to
`Approved`, `ended` to `That approval no longer counts.` and any other state to
`Nobody has approved this text yet.`. `yes_sheet_moment_of` reads the moment of the cell `at` back from its digits. When the words
can not be put beside the state, `yes_sheet_collect` answers false; it never gives a row without them.

Bounds: the work and the bounds are those of `yes_rows`, plus one walk of the single row that was written.
Tests: `yes_sheet_test` checks that every cell of `yes_rows` stands unchanged, that `yes_words` follows its
state, that a missing post writes no row, and that a look-only row has no person. `yes_sheet_fuzz` opens
every reply with `yes_sheet_table` and checks its bounds and ids.
