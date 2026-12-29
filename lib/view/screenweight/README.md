# `screenweight`: how heavy is a component for the renderer?

A pure module. The renderer (JUI) keeps the settings of all components of a page in 61,440 bytes and takes 147,456 bytes in one message. A page over
it is not drawn whole. This module counts both from above, so that nobody has to find out on the page.

- `screenweight_add(weight, part)` adds one component. `kept` is for the store, `sent` for the message. False: the value is nested too deep.
- `screenweight_bulk_of(bulk, value)` counts the values, keys, texts and bytes of any JSON value. `written` is what the value takes in a message as
  data: for each value 56 bytes, its whole path and its text, both rounded up to 8. `screenweight_bulk_under` does the same for a value that stands under a
  path of so many bytes. Counted against JUI aedb2173ca53, whose records it equals.

The renderer keeps each setting as a small program, even `true`: 12 bytes, 8 for each step, 8 for each number, and the texts. A text that stands
twice in one setting (a path, the name of an argument, `EUR`) counts once, for the first 16 texts. A path is one step and a function is one. A list,
an object and each key are a step too, and a template has up to two steps for each `$`, `(` and `:`. So a button's action or a date costs far more
than its letters. These numbers wait for the JUI of branch `screens/compute`; until the club has that JUI, a page counted here can be too heavy. Written children cost 13 bytes and 4 for each.

The count is not below the renderer's for every setting a stored screen can have. It **is** below it for two things, which `screendoc` refuses
in a screen and which the page around it must not use:

- a component that holds other components in one more way than `child` and `children`, such as `Tabs` with its list of tabs;
- a template with a `\` in it: the renderer then keeps its text twice.

The limits are not here: `screendoc` has them for a screen, `screenframe` for a whole page, with the pages
at which the real renderer broke.
