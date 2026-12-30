# `blockpage/rename`: prefix JSON paths with a block's key

A pure helper package for `lib/view/blockpage`. It walks a parsed JSON value iteratively with caller-owned storage and writes it again with every
rooted path put under the block's key:

- `blockpage_rename_path` prefixes a path beginning with `/` as `/<key><path>`. Relative paths without a leading `/` are written as given.
- `blockpage_rename_value` walks objects and arrays up to `BLOCKPAGE_RENAME_DEPTH` (16) deep, rewrites `@path` strings with `blockpage_rename_path`,
  and rewrites `${/` inside string values under `args` objects to `${/<key>/`. Everything else is written with `json_write`.
- Depth over `BLOCKPAGE_RENAME_DEPTH` sets `rename->broken` and returns `false`.
- Bounds on hostile input: `blockpage_rename_template` scans the string once, advancing past the 3-byte `${/` mark on each match (`core_str_starts_with`
  checks at most 3 bytes); `blockpage_rename_value` visits each JSON node once up to depth 16 without recursion.

`blockpage_put.h` holds the small pieces of a page that need only a buffer: the address of a button, a comma, the name of a list, the parts around a list.

## Tests

| Test | What it holds |
|---|---|
| `blockpage_rename_test` | rooted, relative, and empty paths; `@path` and `args` templates; literal `${` and `$`; depth 16 succeeds and 17 fails; long `${/` input |
| `blockpage_rename_fuzz` | arbitrary JSON bytes and keys through `blockpage_rename_path` and `blockpage_rename_value` |
