# screenblock: types of the words half of a block

Header only. Rows of the ready blocks of an application, its pages, renamed and removed blocks and the weight limits. The tables are
the application's; no code and no table is here. The document half and the checks of a table are added by the stream that draws blocks.

| Type | Is |
|---|---|
| `screenblock_row` | a block: number (never used again), name, title, `says` (at most 80 bytes), need, reads, pages or `needs_place`, since, settings, weight |
| `screenblock_setting` | key, title, counting word, kind: number (`least`, `most`, `step`), choice (`choices`) or values from a read (`read`); `first` as text |
| `screenblock_need` | kind (basic, own, owner, area), rule (all, any), up to 3 terms of area and level. Same values as the rights module's need |
| `screenblock_weight` | components, kept bytes of settings, drawn parts |
| `screenblock_page` | name, title, need, compiled sheet, since, `most` blocks (12; the menu 40) |
| `screenblock_rename`, `screenblock_gone` | old and new name; a removed block's last title |
| `screenblock_table` | rows, pages, renames, gone, and the page limits `most` with the frame's share `frame` |

`since` is the number of the build that first had the row. A need term, a need and a weight hold no pointer and have fixed sizes
(4, 16 and 8 bytes).
