# lib/view/mockuppage

The page on which a person looks at one to three proposals, tries them, marks what is wrong and answers. Pure: no clock, no storing, no network. It draws `lib/view/mockup` (#1618), `lib/view/answerbar` (#1590) and the layers of the JUI catalog `mark`; a remark becomes a mark of `lib/view/marks` (#1593).

- `mockuppage_begin` opens the page: the set, the remarks of the round before (numbers rising, each `MOCKUPPAGE_NEW`, `MOCKUPPAGE_OPEN` or `MOCKUPPAGE_CHANGED`), the width of the window in pixels, phone or not. A bad row opens nothing.
- `mockuppage_read` turns an action into a press; its words live in the event and the room, the line may go. `mockuppage_take` follows it and says what happened. `MOCKUPPAGE_KEPT`: the last row is the new remark, send it out now; `mockuppage_marked` gives it as a `marks_press` (the remark's own number stays in the row), and its part names live in the room of the mockup: write it out before the next press or draw.
- `mockuppage_draw` adds `LookPage` and, when an answer is wanted, `answerbar`. The caller hangs both into its own `root`: `["LookPage","answerbar"]`, so that the bar stays at the foot. The surface has the basic catalog of A2UI 1.0.
- The caller sets `remarks` of the decision to `mockuppage_new_remarks`: old remarks do not count, or "Take A" would rest for ever.

Two proposals stand beside each other when, on every page, both together have at most 380 parts and 55,296 bytes. On a phone, at a fixed width, or when the pair is too large, one proposal is shown with a switch; the page says when size is the reason. With three, each pair can be seen.

Two rules hold everywhere: while *Mark* is on, a tap moves nothing; while it is off, a place is nothing. Both are checked here again, whatever the layer sends. `mock.tap` is never a call.

A dot keeps its place in thousandths of the proposal. At another width than the one it was made at it is quiet, because the part under it may be another one; the list names the part.

Agreed pages: `agreed` is the variant and `digest` what `mockuppage_digest` said of the same files. Another file, another digest: the page does not open. It can be walked and sized, but has no marking and no answer bar. The digest starts with 32 zero bytes; for each file in the order of the bytes of its name it becomes SHA-256 of `digest || SHA-256(name) || SHA-256(text)`.

Limits: 40 remarks of at most 2,000 bytes, numbered below `UINT32_MAX` (no new remark once `next` reaches `UINT32_MAX`); the pair limit of 380 parts and 55,296 bytes keeps the largest page under 480 parts and one 65,536-byte line (the caller sizes the surface). `mockuppage_state` has 83,964 bytes and `mockuppage_sheet` 34,816: static or the caller's, never on the stack.
