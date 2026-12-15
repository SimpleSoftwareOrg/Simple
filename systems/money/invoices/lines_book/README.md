# money.invoices lines_book

The `invoices.lines_book` fold module of Money's `invoices` subsystem (F523, R-8). It folds `invoices.lines_set` into the
selector `invoices.lines`, so that `get_invoice_lines` can show what a supplier invoice listed. It has no handler, emits nothing
and reads nothing.

## State

`lines_book_book` (221,200 bytes):

- a ring of 256 submissions (`lines_book_set`, 32 bytes): the invoice, the `issued` day, the supplier EIK, the number of the
  first line written, the line `count`, the `parts` announced and the parts `seen`;
- a ring of 2,048 lines (`lines_book_line`, 104 bytes: the invoice and the `invoices_line`);
- counters: lines `written`, sets `submitted`, parts `kept` and parts `refused`.

## Fold

- Part 0 starts a new submission in the next ring place: a later submission for the same invoice replaces the earlier one
  (`lines_book_find` returns the newest).
- Part k (k > 0) joins the newest submission only when it is for the same invoice, announces the same number of parts and is the
  next part expected; any other part is counted in `refused` and changes nothing.
- A part whose invoice, part numbers or count are out of range, or whose tail is not `count` lines, is refused the same way.
- Lines are written in order into the line ring. A submission's lines are kept while no more than 2,048 lines were written since
  its first one (`lines_book_kept`); after that `lines_book_line_at` returns NULL and the view says the lines are no longer kept.
  The log still holds every `lines_set`, so a replay with a larger ring would show them again.

## Files

| File | Content |
|---|---|
| `lines_book.h` | the state, the module and the three accessors |
| `src/lines_book_glue.c`, `src/lines_book_part.h` | the glue: one selector, one fold |
| `src/lines_book_fold.c` | the fold and the accessors |
| `tests/lines_book_test.c` | module pins, parts in order, replacement, both rings, broken parts |
| `tests/lines_book_fuzz.c` | random parts: every found set holds its invariants and every part is kept or refused |
