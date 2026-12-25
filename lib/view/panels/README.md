# lib/view/panels

A page of ready panels that a person can arrange: a table of panels and a layout text (`lib/view/layout`) become one A2UI surface. Pure; all
memory belongs to the caller.

| Part | Content |
|---|---|
| `panels_row` | one ready panel: name, title, function that draws it, the most parts it may have, whether it scrolls itself |
| `panels_page` | the table (at most 24 rows), the layout text, the standard, the revision, the panels the page knows, room to work in |
| `panels_frame` | optional: what stands around the dock. The children of `root`, a function that draws them, and how many parts they take from the 440 |
| `panels_render` | fills a surface of `lib/view/a2ui`. When it fails the surface is empty |
| `panels_can_take` | says no to a change that adds a panel which is not in the table |
| `panels_part` and the others | how a panel draws |

## The page

```
root Column
  Bar Row: Add (Popover with the closed panels), Undo, Standard
  Dock: Mark, then one content for each tab
```

- `Dock` and `DockMark` come from the catalog `io.github.simplesoftwareorg.jui.dock.v1`, `Popover` from the renderer's overlay catalog.
- Every button and every drag sends the action `layout.change` with `change` (a line of `lib/view/layout`) and `base` (the revision shown).
- The renderer's `Dock` cannot draw side panels, tiles and the order for narrow screens (`phone`) yet; the page already sends them.
- The data: `/dock/layout`, `/dock/revision`, `/closed` (the panels that can be added) and `/adding` (is the list open). `/closed` stands
  apart, so a change there never resets `/dock`.
- The page's own ids start with an upper-case letter, except `root`. The content of panel `runs` is `runsC`, its other parts are `runsC_...`,
  its data stand below `/runsC`.

## A frame around it

Without a frame `root` holds `Bar` and `Dock`. With one it holds what `children` says; `Bar` and `Dock` must stand somewhere below it. The
frame is drawn after the page's own parts and before the panels, so its bytes and its storage are counted like theirs. `parts` is the most
components and drawn parts it can have; the panels get what is left of 440. A fault of the frame ends the render.

## What the page knows

**Tabs and children only grow.** A closed panel stays in them and the layout text hides it. So a move, a close or a step back is two or
three lines of data, and nothing is drawn anew. The caller keeps two surfaces and `known`:

1. Call `panels_render` with the `known` of the page that is shown.
2. Send the difference (`a2ui_view_emit_diff`), or all of it the first time.
3. When that was sent, take `room.known` over as the new `known`.

At a 17th tab, or when closed panels take the room of an open one, only the open panels are drawn, in the order of the layout. The
difference then sends the whole page anew.

## Limits

- All panels together have at most 440 components and 440 drawn parts. The renderer holds 512 of each; the rest is for the bar. **A panel
  behind another tab counts too.**
- Components are counted here. The number of drawn parts is what the draw function returns: rows of lists count, each with all its parts.
- The components of a page go out as one line, and so does each value of a panel. A line has at most 65,536 bytes
  (`A2UI_MAX_OUTBOUND_LINE`), so the bytes count too: 440 parts with texts of 100 signs do not fit, about 370 do.
- A panel over its own `parts_max` or with more than one line holds, or over what is left, is one sentence that says so. The others stay.
  What is left is also the storage of the surface; the page's own data and the sentences have their room kept.
- So a page that was drawn can be sent, by difference and anew. The caller's answer buffer must hold one full line, all text of the
  surface and about 100 bytes for each row of data.
- A content that does not scroll itself is put into a List, `runsC`; the panel's first part is then `runsC_Body`. The List counts as a part.
- Give the surface room for 512 components.

A panel that is in the layout but not in the table is left out. When none is left in the centre, or the text cannot be read, the standard is
shown. When that fails too, the answer is `A2UI_VIEW_BAD_ARG`. The number of a bar counts in the text that is shown, so a `share` line can
mean another bar in a stored text with a panel that is gone. Take such panels out of the stored text first.
An `add` with a name that is not in the table is valid for `lib/view/layout` and shows nothing. Ask `panels_can_take` before a change is
applied and stored, and refuse what it refuses.

## Drawing a panel

The first part has the name `""`, every other one a name of its own of at most 24 signs `a-z 0-9 _`. The first fault stays and ends the
render.

```
static uint32_t draw_runs(panels_pen *pen, const void *context) {
    panels_part(pen, "", "List");
    panels_list(pen, "rows", "row");
    panels_part(pen, "row", "Text");
    panels_prop(pen, "text", "{\"@path\":\"words\"}");
    panels_data(pen, "rows", rows_of(context));
    return 1 + rows_in(context);
}
```

The application checks each read for the person who looks. An approval is never a panel.

## Tests

| Test | Covers |
|---|---|
| `panels_diff_test` | what a move, also on a full page, a close, a step back, an added panel and a 17th tab send |
| `panels_limits_test` | each limit at its edge and one over it, long texts, full storage |
| `panels_page_test` | ids, the List around a content, panels that are not in the table, a frame around the dock, sides and tiles, a text of 640 bytes, the closed ones, faults of a panel |
| `panels_fuzz` | any text, any sizes: a page inside the limits that can be sent anew |
