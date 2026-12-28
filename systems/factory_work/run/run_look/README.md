# run_look

What the run page shows (#294, #302), from the states in `../run_book`: which parts stand in which column, and the data behind them.
Pure: no I/O, no allocation. The sentences come from `../run_say`, the fixed parts from `../run_parts`.

- `src/run_screen_page.c`: the children of the page, the card and the lists.
- `src/run_screen_data.c`: the data of the run page; `run_screen_other.c` the other runs at work, newest first, `run_screen_earlier.c` the earlier runs.
- `src/run_screen_patch.c`: the page of a patch and of the agent's words.
- `src/run_screen_guard.c`: the line about protected files above Publish: which ones the patch changes and who must agree, nothing when there
  is none, how many files were not compared, and a plain word when no answer is kept (not read yet, no list, or older than the last four).
- `src/run_screen_again.c`: another try with a note: when it is offered, the line about the chain of tries, the field's path and the press.
- `src/run_screen_disk.c`: when the disk page is open, its data and the free space in the heading, from `../disk_page`.

`../run_screen` is the door: `run_screen_render` draws the page with this package, and its README describes the page. The tests of the
page are there too (`../run_screen/tests`), because they look at the whole surface.
