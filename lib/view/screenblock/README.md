# screenblock: types of the words half of a block

Target `:screenblock`, header only. Rows of the ready blocks of an application, its pages, renamed and removed blocks and the weight limits. The tables are
the application's; no code and no table is here. The document half and the checks are in `:drawn`, below, so that who only needs the words does not take in the drawing.

| Type | Is |
|---|---|
| `screenblock_row` | a block: number (never used again), name, title, `says` (at most 80 bytes), need, reads, pages or `needs_place`, since, settings, weight, whether it is a card, `beside` or `aside` |
| `screenblock_setting` | key, title, counting word, kind: number (`least`, `most`, `step`), choice (`choices`) or values from a read (`read`); `first` as text |
| `screenblock_need` | kind (basic, own, owner, area), rule (all, any), up to 3 terms of area and level. Same values as the rights module's need |
| `screenblock_weight` | components, kept bytes of settings, drawn parts |
| `screenblock_page` | name, title, need, compiled sheet, since, `most` blocks (12; the menu 40) |
| `screenblock_rename`, `screenblock_gone` | old and new name; a removed block's last title |
| `screenblock_table` | rows, pages, renames, gone, and the page limits `most` with the frame's share `frame` |

`since` is the number of the build that first had the row. A need term, a need and a weight hold no pointer and have fixed sizes
(4, 16 and 8 bytes).

## The document half and the checks (`screenblock_drawn.h`, target `:drawn`)

`screenblock_drawn` has the same number and name as the words half, the document, its sources (`face_source`, at most three) and, for a joined list, `join`
with the columns it writes (`joined`). It is pure.

| Function | Says |
|---|---|
| `screenblock_words_check` | number, name, title (40 bytes), `says` (80 bytes), need and settings of the words half are sound; a key stands once |
| `screenblock_halves_check` | both halves have one number, name and count of reads; there is a document; the sources are sound; `join` and `joined` come together |
| `screenblock_need_derive` | the need that follows from the reads and the columns |
| `screenblock_need_check` | the need written in the words half is the derived one; nobody writes a need by hand and gets away with it |
| `screenblock_setting_takes` | whether a setting takes a value; if not, one sentence: `"How many" takes 3 to 40 books.` |
| `screenblock_join_run` | runs `join` over the sources that were read, as data of a page: at most 40 rows, the rest counted; `now_utc` of the asker goes with the sources, and `cut` says of each one whether its read had more rows than are here |

**The derived need** is all of: the need of each read, and the need of the class of each column that the document shows, that `also` sends beside
it, or whose value goes on as an argument of a later source (`from`). The application hands in both tables (`screenblock_rights`; one need for each of the nine classes of `lib/view/rows`).

- Owner covers everything; an area stands above own, own above basic. Two levels of one area become the higher one.
- "One of these areas" stays when nothing else is asked, and is covered when one of its areas is asked anyway. Together with another area it cannot be
  written in one need: `SCREENBLOCK_NEED_UNSAYABLE`, as are more than three areas. Such a block is cut in two.
- A joined list asks for the classes of **all** columns of its sources, because no check can see which of them `join` copies into a column of another class.
- A read or a class without a sound need is `SCREENBLOCK_NEED_MISSING`; a document whose sources are not those of the block, or a `from`
  that names no column of an earlier source, is `SCREENBLOCK_DOCUMENT_DIFFERS`.
