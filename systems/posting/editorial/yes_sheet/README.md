# editorial.yes_sheet

One read for the post page: the approval row of one post, as facts. The words stand in the document `post_approval`.

`yes_sheet_collect` runs `yes_rows_put` into the caller's buffer. The row holds `id`, `yes` (`counts`, `ended` or `none`), `person`, `person_gone`,
`yes_at`, `other_year` and `why` (why it no longer counts, one word of `yes_sheet_table`); a post that is not there has no row. With `hides_person`
the row has no person, as in `yes_rows`. `yes_sheet_parse_id` reads the 32 signs of a post with the same rules as `posting_values_parse_hex_id`.

Bounds: the work and the bounds are those of `yes_rows`.
Tests: `yes_sheet_test` checks each cell, that every reason of `yes_rows` is a state of the table, that a missing post writes no row, and that a
look-only row has no person. `yes_sheet_fuzz` opens every reply with `yes_sheet_table` and checks its bounds and ids.
