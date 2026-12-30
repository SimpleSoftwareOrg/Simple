# apps/club/screens: the screens of the club as documents

- `clubd_screens`: checks a text before it is stored (`clubd_screens_check`), gives the built-in ones by kind and name (`clubd_screens_standard`) and the address
  of a try. It is what `systems/screens` asks through `screens_club.h`.
- `clubd_screens_blocks`: a page names at least one block, each of the program or kept (`clubd_screens_blocks_there`); what a kept page needs is not taken away
  (`clubd_screens_may_leave`), and pages that only lose it are named.
- `clubd_program`: the reads, joins, areas and rules a document of the club may name.
- `clubd_pages`: the table of addresses, built-in and kept pages together. It is made anew when the number of changes in the store moved. A kept page of a built-in name
  keeps the address and may change the rest; a new page takes any address that clashes with none.
- `closed/`: reads and columns no document may take, with the sentence that says why.
