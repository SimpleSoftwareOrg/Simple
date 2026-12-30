# `screendoc/compute`: the functions of a stored screen

A part of `lib/view/screendoc`, whose README says which functions there are. It reads a function as an object or between `${` and `}` into one
tree of at most `SCREENDOC_NODES_MAX` nodes, without recursion, and answers three questions about it:

| File | Question |
|---|---|
| `screendoc_judge.c`, `screendoc_rule.c`, `screendoc_target.c` | does it belong together, and may its result stand here? |
| `screendoc_sized.c` | how many bytes can its words have at most with the values of this row, and how many of them must the renderer write itself? |
| `screendoc_stands.c` | is this condition surely false for this row? |

`screendoc_functions.c` is the table of the functions: what each takes, gives and how long it can be. A new function is a row there, with a case in
`screendoc_compute_test` and one in `screendoc_sized_test`, where the count is held against the words the renderer really draws.

The room for the tree belongs to one document: the check takes it from its arena or from `scraps`, `screendoc_again` gives each copy a room of its own.

It is tested through the package above it: `//lib/view/screendoc/...`.
