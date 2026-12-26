# lib/view/screenmerge

Puts a page together for one person: the compiled standard, the sheet of the club over it, then rights. Pure, no allocation. A
person's own sheet, renames, removed blocks and the weight of a page are later parts.

| Function | Gives |
|---|---|
| `screenmerge_lay(page, input, room)` | the blocks in order, each with its settings and width. False, with an empty page: there is no such page for this person |
| `screenmerge_names(menu, input, room)` | only the names, up to 40: for the menu, whose entries the caller hands in as rows of the table |

`room` is memory of the caller. The title and the values point into it and into the table, so it must stay as it is while `page` is used.

## Rights

`input.asker.sees(person, need)` is asked once for the page and once for each block; this module knows nothing else about rights.
Without a function nobody sees anything. A block the person may not see is in no list, no count and no note, and takes no place of
the 12. Rights come last: they change nothing in the order of the others.

## Settings

A value comes from the sheet of the club, else from the compiled standard, else it is the first value of the block. A value the block
does not allow (any more) is passed over. At most 8 settings of a block are given. The width is `full` unless a sheet says otherwise.

## Limits

At most 12 blocks (fewer when the page's `most` is lower) and 12 reads. Blocks are taken in the order of the page; one that does not
fit goes to `left_out`, and later ones that fit still stand. A look never fails for this.

A sheet of the club that cannot be read counts as empty and sets `club_unreadable`. Lines of a newer version change nothing.
