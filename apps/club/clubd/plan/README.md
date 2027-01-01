# plan: which blocks a page of the club has, and what it may read

A part of `apps/club/clubd` in a package of its own. It draws nothing and takes no press.

- `clubd_page_plan`: the page of an address, its title and menu, the pages an owner left off, and `clubd_plan_sources_at_in` (event homes plus non-event watch flags). The title of `"tonight"` is always `"Tonight"` at every width.
- `clubd_page_blocks_plan`: the blocks of a page document for this person: the text (tried, kept, built in), the rights, the form for the column, the words. A kept page without any block that can be shown gives way to the one
  of the program; owners read a note.
- `clubd_page_try`: the number behind `?try=`, whether it is Before or After, who may see it, and the words when it is over.
- `clubd_page_strip`: what the strip of a try says on this page: the changes against what stands, the pages where something differs, the marks, which deeds there are.
- `clubd_page_reads`: the state behind a read, who is signed in, that person's rights and the owners.
- `clubd_page_ways`: the way back with its night filled in, and whether this look leads to the money of the night.
- `clubd_page_next`: the pages behind the rows that a phone may ask for ahead, at most four, each only when this person may open it; none for an address with a name behind `?`.
- `clubd_page_need`: who sees a link of `PAGE_LINKS` (`everyone`, `owner`).

The tests are in `apps/club/clubd/tests`, because they need the whole program.
