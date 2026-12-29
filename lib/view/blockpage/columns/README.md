# `blockpage/columns`: the blocks of a page in one column or two

A pure helper package for `lib/view/blockpage`. It gets the names of the blocks, which of them stand on the right (`beside`) and which of those
are only looked up in the narrow column (`aside`), and whether two columns are asked for. There are two when they are asked for and each column
has a block, at the left one that is not `empty`; else there is one, with the names in the order given. Two columns are in thirds, with `weight` 2 on the left and 1 on the right,
when every right block is an `aside`; with a `beside` among them they are halves with `weight` 1 on each side and the `aside` blocks on the right.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_columns_test` | when there are two columns, the names of one, the parts of two and their order, halves unchanged, thirds two to one, mixed halves, an empty left column |
