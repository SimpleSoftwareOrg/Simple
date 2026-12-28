# `blockpage/columns`: the blocks of a page in one column or two

A pure helper package for `lib/view/blockpage`. It gets the names of the blocks, which of them stand beside the others, and whether two columns are
asked for. There are two when they are asked for and each column has a block; else there is one, with the names in the order given.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_columns_test` | when there are two columns, the names of one, the parts of two and their order |
