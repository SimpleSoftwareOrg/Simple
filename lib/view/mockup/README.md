# `lib/view/mockup`

Today only the table of places: where a drawn page holds names of parts, actions, bound values and plain ones, for A2UI's basic catalog and
all catalogs of JUI. `mockup_places.h` has the types.

`src/mockup_places_table.c` is written by `tools/mockupplaces`. Never change it by hand: a test there compares it byte for byte. Its README
says what each kind means and how to make the table again.
