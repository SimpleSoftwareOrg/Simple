# `screendoc/judge`: what every rule of a stored screen stands on

A part of `lib/view/screendoc`, whose README says what a screen may have. Here are the types of a checked document and the pieces all rules share.
Nobody outside `screendoc` uses this package on its own.

- `screendoc_say`, `screendoc_refuse`: a reason is one line, `part x, text: ...`. At most `SCREENDOC_REASONS_MAX` are written, the rest are counted.
- `screendoc_names_*`: the lists of names a reason offers, and which of them is close to what was written.
- `screendoc_column_named`: the only place where a path becomes a column of a read. It marks the column as shown.
- `screendoc_piece_next`: cuts a text into words and `${...}`. A closing `}` inside quotes ends nothing.
- `screendoc_literal`: written words: length, lines, marks nobody sees, addresses.

It is tested through the package above it: `//lib/view/screendoc/...`.
