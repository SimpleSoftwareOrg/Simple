# measureparts

Makes the list of names of `docs/measurements.md` from the A2UI lines that the screen tests of an application write, and says what changed between two lists. The labels and texts of a screen are read past and never printed.

`measureparts list FOLDER FILE [FOLDER FILE...]` prints the list; FOLDER is the source folder of the screens in FILE. `measureparts diff OLD NEW` prints `came`, `went` and `type` lines. Exit 0 done (also with differences), 1 a file or the output broke, 2 something was refused.

A name has 1 to 48 signs of ASCII and no digit: a name with a digit is mostly a number of a person or an order, and must not get into a measurement. Such a name, two names with one number, one element with two types and one screen in two folders are named on the error output, and no list is printed. Give the element a fixed name; the row of a list is counted by its template.

A person can press an element when it has an `action` or a `juiSelection`, or its type reacts by itself (`pressed_types` in `src/measureparts_screens.c`: all with `press`, `tap` or `drag` in JUI's `catalogs/hover.tsv`, but for `List` and `Toast`). A new control of JUI is added there.

Limits: 512 screens, 8,192 elements, 65,535 bytes for a line; a file must be smaller than 16 MiB. More is refused, never cut.
