# apps/club/screens: the screens of the club as documents

- `clubd_screens`: checks a text before it is stored (`clubd_screens_check`), gives the built-in ones by kind and name (`clubd_screens_standard`) and the address
  of a try. It is what `systems/screens` asks through `screens_club.h`.
- `clubd_screens_blocks`: a page names at least one block, each of the program or kept (`clubd_screens_blocks_there`); what a kept page needs is not taken away
  (`clubd_screens_may_leave`), and pages that only lose it are named.
- `clubd_program`: the reads, joins, areas and rules a document of the club may name.
- `clubd_pages`: the table of addresses, built-in and kept pages together. It is made anew when the number of changes in the store moved. A kept page of a built-in name
  keeps the address and may change the rest; a new page takes any address that clashes with none.
  A page comes into the menu only while one of its 15 places is free (`clubd_pages_menu_takes`), at a try, a keep and a way back; one that stands in the menu may always
  change. Pages that `PAGE_OFF` closes count too, because the tool does not know the switch.
- `clubd_screens_room.h`: the same functions with the room they work in (`_in`), 1.2 MB. The caller owns it; `clubd_screens_open` starts it, and what lies in it
  before does not matter. The screens tool takes it from the host's scratch, for one call.
- `clubd_screens_held`: the one room of the page and of the tests, and the short names that work in it. Texts and pages of an answer stay valid until the next call.
- `closed/`: reads and columns no document may take, with the sentence that says why.
