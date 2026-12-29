# posting_shapes

The tables of the four posting pages: which rows a page may hold, their columns, and the numbers of rows and columns. `posting_sheets` writes
the rows; a page that draws them reads the same tables.

The numbers are what a sender and a reader share: a number is never used again for something else. `posting_sheets_fuzz` writes rows against
these tables; `posting_shapes_test` checks that each table is sound and that the numbers of the rows stay as they are.
