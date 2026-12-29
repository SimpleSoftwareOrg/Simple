# `screenweight`: how heavy is a component for the renderer?

A pure module. The renderer (JUI) keeps the settings of all components of a page in 61,440 bytes and takes 147,456 bytes in one message. A page over
it is not drawn whole. This module counts both from above, so that nobody has to find out on the page.

- `screenweight_add(weight, part)` adds one component. `kept` is for the store, `sent` for the message. False: the renderer would refuse the part.
  A setting has more than 768 steps or more than 256 values at once, the part weighs more than 16,384 bytes, or functions in a template stand more than 16 deep.
- `screenweight_deep(part)` is true when the JSON of a part goes more than `SCREENWEIGHT_DEPTH_MAX` (16) levels deep: every list and every object is a level, the
  part itself is the first. `screendoc` refuses such a part by its name; `blockpage` and `screenframe` read a page with the same constant and the levels around a part.
- `screenweight_bulk_of(bulk, value)` counts the values, keys, texts and bytes of any JSON value. `written` is what the value takes in a message as
  data: for each value 56 bytes, its whole path and its text, both rounded up to 8. `screenweight_bulk_under` does the same for a value that stands under a
  path of so many bytes. Counted against JUI aedb2173ca53, whose records it equals.

The renderer keeps a component in 12 bytes and its settings, all together rounded up to 4:

| A setting | bytes |
|---|---|
| a written text | 16 and its bytes, at least 24 |
| a number | 24 |
| `true`, `false`, `null` | 16 |
| written children | 13 and 4 for each |
| children from a list | 9 and the path |
| `@accessibility` | 16, and for each entry 16, its name, and its text (at least 9) or its value |
| anything else | 8, 8 for each step, 8 for each number, and each different text once |

Steps: a value is one, a path is one, a key is one, a list or an object one more, a function two (its arguments and itself). A template becomes the steps of
what stands in it: one for each piece of text and each `${...}`, and one that joins them. `@path`, `@call`, `args`, spaces and signs are gone. So a
date costs far more than its letters, and the same path twice costs little. The names `event` and its braces in an `action` count nothing.

The count was compared with the protocol of JUI bb1871ac9 (branch `screens/compute`): for the 1,094 parts of the blocks of the club 1,013 are equal and none is
below; for 115,000 parts made at random none is below. It is above where a setting has more than 16 different texts: the 17th counts each time. Until the club has
that JUI, a page counted here can be too heavy.

The limits are not here: `screendoc` has them for a screen, `screenframe` for a whole page, with the pages
at which the real renderer broke.
