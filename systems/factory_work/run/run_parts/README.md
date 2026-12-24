# factory_work/run/run_parts: the parts of the run screen

The table of the run screen's components (#302), split off `../run_screen`: every component with its type, its fixed properties as JSON,
and what about it follows the run (`run_screen_live`; the look of `../run_screen` fills that in). Pure data, no dependency. The names keep
the prefix `run_screen_`.

`run_screen_part_at(index)` gives the parts in the order in which they are sent, and NULL after the last one. A new part or property
also needs its room: `RUN_SCREEN_COMPS` and `RUN_SCREEN_PROPS` in `../run_screen/run_screen_look.h` (`run_look_test` compares them).

`src/run_parts.c` has the parts of the run and of its patch, `src/run_parts_again.c` the file list, the two sides of the patch page and the field for another
try, `src/run_parts_disk.c` the heading's button and the disk page; the function goes from table to table in this order.

`tests/run_parts_test.c`: every part has a name of its own and a type, and every part that a fixed `child` or `children` names is in the
table.
