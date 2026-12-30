# `pageblocks/holds`: parse the browser's held surface list

A pure helper package for `lib/view/pageblocks`. It reads the comma-separated `holds` string (`<surface>.<16-char stamp>.<components>.<values>.<bytes>[.<kept>]`)
into `page->surfaces`, `page->stamp`, `page->held`, and `page->surface_count`:

- Accepts 0, 1, or 2 entries (`BLOCKPAGE_SURFACES`); a 3rd entry is rejected.
- A 3-number weight defaults `kept` to `SCREENFRAME_ROOM_KEPT`.
- Checks the resulting surface list with `screenframe_surface_next`.
- Bounds on hostile input: `pageblocks_holds_read` accepts at most 2 comma-separated entries and `pageblocks_holds_weight` reads at most 4 dot-separated
  numbers, advancing strictly forward over `holds` with `core_str_split_once`.

## Tests

| Test | What it holds |
|---|---|
| `pageblocks_holds_test` | empty holds, one entry with 3 and 4 weights, two entries, 3rd entry rejected, bad stamp length (15 and 17), bad weight count (2 and 5), trailing comma |
| `pageblocks_holds_fuzz` | arbitrary bytes through `pageblocks_holds_read` |
