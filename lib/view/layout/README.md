# lib/view/layout

Which panels stand where on a screen, as one short text. Pure; the tree is 404 bytes of plain data and belongs to the caller.

```
row(600:tabs(runs,alarms*),400:column(500:tabs(machines),500:tabs(cost)))
```

| Part | Content |
|---|---|
| `layout_read` | fills the tree or gives the reason of the refusal; the tree is then empty |
| `layout_write` | adds the one spelling of a tree to a buffer; false when the tree is empty or the room too small |

## Grammar

```
layout = part
part   = "row(" share ":" part 1*("," share ":" part) ")"
       / "column(" share ":" part 1*("," share ":" part) ")"
       / "tabs(" name *("," name ["*"]) ")"
share  = 1 to 999, no leading zero
name   = a-z *23(a-z / 0-9 / "_")
```

- The shares of a split add up to 1,000. A split does not stand directly inside one of the same direction.
- `*` marks the open tab, once in a group at most. Without it the first tab is open.
- A panel stands once. There are no spaces, and nothing after the end.
- Limits: 12 panels, 8 groups, 7 splits, 4 splits inside each other, 8 tabs in a group, 512 bytes. The largest layout has 457 bytes.

## The tree

Nodes stand in reading order, so a part comes after the split it belongs to (`parent`). Node 0 is the whole screen, with
share 1,000 and parent 0. Panels stand in reading order too; `group` is the number of their node and `open` the place of the open
tab. Unused places are zero, so two equal layouts are equal byte for byte. `layout_write` expects a tree made by this module.

## Tests

| Test | Covers |
|---|---|
| `layout_text_test` | every line of `tests/layouts.txt`, the tree of one text, repeated names, too little room |
| `layout_limits_test` | each limit at its edge and one over it |
| `layout_text_fuzz` | an accepted text writes back byte for byte, a refused one leaves an empty tree |

A line of `tests/layouts.txt` is `good TEXT` or `bad REASON TEXT`. The renderer reads the same file, so keep it plain. REASON is the
name of the `layout_rc` in lower case; a text with two faults has the reason this reader meets first.
