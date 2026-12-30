# shelf: documents that were read and checked once

A look at a page draws many documents that did not change since the look before. The shelf keeps what `screenfile` made of a text, so a text is read,
checked and weighed once and not at every look.

| Function | Does |
|---|---|
| `screenshelf_block`, `screenshelf_page`, `screenshelf_glance` | the same answers as `screenfile_block_read`, `screenfile_page_read` and `screenfile_glance_at` |
| `screenshelf_clear` | an empty shelf |
| `screenshelf_stand` | what is there now stays until `screenshelf_clear`: the documents that come with the program |
| `screenshelf_make_room` | when the shelf is full, takes away what does not stand |

- **Found by its own bytes.** A place is found by the name, the whole text, the number and the form (wide, narrow, pressed: variants written in the
  document). The text is compared at each look, so after a keep, an undo, a try or a new start an older text cannot answer. Nothing has to be told.
- **Nothing of a look.** No person, no day, no width and no fact is on the shelf. A look copies the document before it writes facts into it.
- **Full is no fault.** Without room or without a free place the text is read as without a shelf, into the room of the caller. A text that is not sound
  is not kept.
- **One owner.** The state is one `screenshelf`, about 8.4 MB: 8,388,608 bytes for documents and 256 places. The caller holds it and hands it in; NULL reads as
  without a shelf. In the club's server it belongs to the desk of the pages (`clubd_page_blocks.c`). The documents of the program take 3.7 MB of it in 57 places.
- **When to make room.** What was handed out points into the shelf. `screenshelf_make_room` is called only while no look is being drawn.

| Test | What |
|---|---|
| `screenshelf_test` | one text is read once, other words are another document, each form has its place, a full shelf reads as without one and an almost full one keeps the same document, what stands stays |
