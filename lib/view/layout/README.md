# lib/view/layout

Which panels stand where on a screen, as one short text. Pure; the tree is 404 bytes of plain data and belongs to the caller.

```
row(600:tabs(runs,alarms*),400:column(500:tabs(machines),500:tabs(cost)))
```

| Part | Content |
|---|---|
| `layout_read` | fills the tree or gives the reason of the refusal; the tree is then empty |
| `layout_write` | adds the one spelling of a tree to a buffer; false when the tree is empty or the room too small |
| `layout_change` | changes a tree by one line, or gives the reason of the refusal; the tree is then as it was. `spare` is room of the caller |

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

## Changes

One line of at most 96 bytes, words parted by one space:

```
move cost into runs 0      move cost left runs      move cost bottom .
add cost                   add cost right runs      close cost
share 2 437
```

- **A group is named by any panel in it**, also by the moved one. `.` is the whole screen. The sides are `left right top bottom`.
- `into runs 0`: the place the panel has afterwards, counted from 0. `add` takes the same places as `move`; `add cost` alone puts the
  panel at the end of the first group with room.
- **The open tab.** A moved or added panel is open. When the open tab leaves a group, the first one is open.
- **A new part** takes half of its target, or half of the screen. In a split of the same direction it then stands beside the target. A panel
  that is alone in its target stays where it is.
- `share B N`: of the two parts beside bar B the first gets N of 1,000 (0 to 1,000, held between 50 and 950), the second the rest. Other
  parts keep their shares. Bar B stands at the B-th comma between two parts in the text, so `share 2` moves the inner bar in
  `row(600:tabs(a),400:column(500:tabs(b),500:tabs(c)))`.
- **Afterwards** an empty group goes and the parts beside it share its place in proportion. A split with one part becomes that part. A split
  inside one of the same direction is joined and its shares are multiplied.
- **Rounding.** Every computed share is rounded down, but is at least 1. What is missing from 1,000, or over it, goes to or comes from the
  largest part, the first one on a tie.

A moved panel leaves first and the tree is tidied; then it gets its new place. So a screen with 8 groups can still be rearranged.

## The tree

Nodes stand in reading order, so a part comes after the split it belongs to (`parent`). Node 0 is the whole screen, with
share 1,000 and parent 0. Panels stand in reading order too; `group` is the number of their node and `open` the place of the open
tab. Unused places are zero, so two equal layouts are equal byte for byte. `layout_write` expects a tree made by this module.

## Tests

| Test | Covers |
|---|---|
| `layout_text_test` | every line of `tests/layouts.txt`, the tree of one text, repeated names, too little room |
| `layout_limits_test` | each limit at its edge and one over it |
| `layout_change_test` | every kind of change, joined shares byte for byte, every reason of refusal |
| `layout_random_test` | 100,000 random changes: a valid layout with the expected panels that reads back the same |
| `layout_change_fuzz` | any line: a refused one changes nothing, an accepted one leaves a valid layout |
| `layout_text_fuzz` | an accepted text writes back byte for byte, a refused one leaves an empty tree |

A line of `tests/layouts.txt` is `good TEXT` or `bad REASON TEXT`. The renderer reads the same file, so keep it plain. REASON is the
name of the `layout_rc` in lower case; a text with two faults has the reason this reader meets first.
