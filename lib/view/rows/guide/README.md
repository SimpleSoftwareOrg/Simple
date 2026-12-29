# `rows/guide`: what a read gives, as text

Writes the lists and columns of one read as an indented tree, one column a line: its name, what kind of value it is, the words of a state, and the
sentence that explains the fact. After a fact with `with` stands "Only together with ...": a screen that uses it must use those facts too. An agent that writes a screen document reads it to know which paths there are.

`rows_guide(table, out)` is false when the table is not sound, its lists go deeper than `ROWS_LEVELS_MAX`, or `out` is full. A column without a
fact is named "finished words": it is text from the server and cannot be calculated with.
