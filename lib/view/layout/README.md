# lib/view/layout

Which panels stand where in a window, as one short text. Pure; the tree is 552 bytes of plain data and belongs to the caller.

```
left(280:tabs(items,agents));bottom(-220:tabs(log,search));row(620:tabs(runs,alarms*,queue),380:tiles(2:machines,1:limits,1:review));phone(alarms,runs)
```

| Part | Content |
|---|---|
| `layout_read` | fills the tree or gives the reason of the refusal; the tree is then empty |
| `layout_write` | adds the one spelling of a tree to a buffer; false when the tree is empty or the room too small |
| `layout_change` | changes a tree by one line, or gives the reason of the refusal; the tree is then as it was. `spare` is room of the caller |

## Grammar

```
layout  = ["left(" side ");"] ["right(" side ");"] ["bottom(" side ");"] part [";phone(" name *("," name) ")"]
side    = ["-"] size ":" part
part    = "row(" share ":" part 1*("," share ":" part) ")"
        / "column(" share ":" part 1*("," share ":" part) ")"
        / "tabs(" name *("," name ["*"]) ")"
        / "tiles(" columns ":" name *("," columns ":" name) ")"
size    = 160 to 960, no leading zero
share   = 1 to 999, no leading zero
columns = 1 to 4
name    = a-z *23(a-z / 0-9 / "_")
```

- **Areas.** The sides come first, in this order, each once at most. The part after them is the centre; it is always there. A side holds one
  `tabs`, or a `column` of tabs (left, right), or a `row` of tabs (bottom).
- **Size** of a side: its width, or the height of `bottom`, in px. `-` means folded; the size is kept. How wide a side is drawn on a small
  screen is the matter of the renderer.
- **Tiles** are small panels that are all visible. The number is the width in columns. They stand in the centre only.
- **`phone`** says what comes first on a narrow screen. Each name stands in the layout, and once in the list.
- The shares of a split add up to 1,000. A split does not stand directly inside one of the same direction.
- `*` marks the open tab, once in a group at most. Without it the first tab is open. Tiles have none.
- A panel stands once in the whole layout. There are no spaces, and nothing after the end. One layout has one text.
- Limits: 16 panels, 8 groups together with the sides, 7 splits, 4 splits inside each other, 8 tabs or tiles in a group, 640 bytes.
- **The longest text** without `phone` has 593 bytes. A long `phone` can pass 640 bytes; such a text is refused, and so is a change that
  would lead to it (`LAYOUT_LONG`). With panel names of at most 12 letters every allowed layout fits: it has at most 616 bytes, also when
  `phone` names all 16 panels. With names of 24 letters it can need 725 bytes with five names in `phone`, and 1,000 with all of them.

## Changes

One line of at most 96 bytes, words parted by one space:

```
move cost into runs 0      move cost left runs      move cost bottom .
add cost                   add cost right runs      close cost
share 2 437
```

| Line | Meaning |
|---|---|
| `move cost side left`, `add cost side left` | to that side: `left`, `right`, `bottom` |
| `side left 320` | the size of a side, held between 160 and 960; more than four digits (`side left 10000`) are refused as `LAYOUT_WORD` |
| `side left fold`, `side left unfold` | folds a side or opens it; the size is kept, and a second `fold` changes nothing |
| `tile cost 2` | the width of a tile in columns, 1 to 4 |
| `tiles cost`, `tabs cost` | the group of this panel becomes tiles of 1 column, or tabs with the first one open; the order stays |
| `open alarms` | this tab is the open one; among tiles it changes nothing |
| `phone alarms 0`, `phone alarms -` | the place of a panel in `phone`, counted from 0 as it is afterwards, or out of it |

A panel comes to the end of the first group with room on its side. A missing side is made, 320 px wide or 220 px high. A folded one stays
folded, also when its size changes.

- **A group is named by any panel in it**, also by the moved one. `.` is the whole centre. The directions are `left right top bottom`.
- `into runs 0`: the place the panel has afterwards, counted from 0. `add` takes the same places as `move`; `add cost` alone puts the
  panel at the end of the first group with room; the centre comes before the sides.
- **The open tab.** A moved or added panel is open. When the open tab leaves a group, the first one is open.
- **A new part** takes half of its target, or half of the centre. In a split of the same direction it then stands beside the target. A panel
  that is alone in its target stays where it is.
- `share B N`: of the two parts beside bar B the first gets N of 1,000 (0 to 1,000, held between 50 and 950), the second the rest. Other
  parts keep their shares. Bar B stands at the B-th comma between two parts in the text, so `share 2` moves the inner bar in
  `row(600:tabs(a),400:column(500:tabs(b),500:tabs(c)))`. The bars inside the sides count too.
- **Afterwards** an empty group goes and the parts beside it share its place in proportion. A split with one part becomes that part. A split
  inside one of the same direction is joined and its shares are multiplied.
- **Areas.** A side whose last panel leaves is gone. The last panel of the centre cannot leave it. In a side a panel splits only in the
  direction the text allows. A closed panel also leaves `phone`. A moved tile keeps its width; a panel new among tiles has 1 column.
- **Rounding.** Every computed share is rounded down, but is at least 1. What is missing from 1,000, or over it, goes to or comes from the
  largest part, the first one on a tie.

A moved panel leaves first and the tree is tidied; then it gets its new place. So a screen with 8 groups can still be rearranged.
`move X side S` to a side that already stands is the exception: the tree is tidied only at the end, so X can come back into the group it left.

## The tree

Nodes stand in reading order, so a part comes after the split it belongs to (`parent`). A node that is its own parent is a whole area, with
share 1,000: first the sides whose `size` in `sides` is not 0, then the centre, always the last one. Panels stand in reading order too; `group`
is the number of their node, `open` of a node the place of the open tab, `columns` the width of a tile (0 among tabs) and `phone` the place in
the order for narrow screens, counted from 1 (0: not in it). Unused places are zero, so two equal layouts are equal byte for byte.
`layout_write` expects a tree made by this module.

## Tests

| Test | Covers |
|---|---|
| `layout_text_test` | every line of `tests/layouts.txt`, the tree of two texts, sides out of order or twice, repeated names, `phone`, too little room |
| `layout_limits_test` | each limit at its edge and one over it, the longest texts with names of 12 and of 24 letters |
| `layout_change_test` | every kind of change, joined shares byte for byte, every reason of refusal |
| `layout_lines_test` | sides, tiles, the open tab and `phone`, each line by examples |
| `layout_random_test` | 100,000 random changes with all lines: a valid layout with the expected panels that reads back the same |
| `layout_change_fuzz` | any line: a refused one changes nothing, an accepted one leaves a valid layout |
| `layout_text_fuzz` | an accepted text writes back byte for byte, a refused one leaves an empty tree |

A line of `tests/layouts.txt` is `good TEXT` or `bad REASON TEXT`. The renderer reads the same file, so keep it plain. The standard
layouts of the first application stand in it as good lines. REASON is the name of the `layout_rc` in lower case; a text with two faults
has the reason this reader meets first.
