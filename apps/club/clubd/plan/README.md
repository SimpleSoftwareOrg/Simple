# plan: which blocks a page of the club has, and what it may read

A part of `apps/club/clubd` in a package of its own. It draws nothing and takes no press.

- `clubd_page_plan`: the sheet of an address (`apps/club/face/addresses.c`), the blocks this person sees on it, their words, and the pages an owner left off. The title of `"tonight"` is always `"Tonight"` at every width.
- `clubd_page_reads`: the state behind a read, who is signed in, that person's rights and the owners.
- `clubd_page_ways`: the way back with its night filled in, and whether this look leads to the money of the night.
- `clubd_page_need`: who sees a link of `PAGE_LINKS` (`everyone`, `owner`).

The tests are in `apps/club/clubd/tests`, because they need the whole program.
