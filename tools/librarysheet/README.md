# tools/librarysheet

The "already exists" sheet for coding agents: which modules `lib/` has, and their public signatures.

```sh
sh tools/librarysheet/librarysheet.sh index [TIER...]           # one line per module, of all of lib/ or of some tiers
sh tools/librarysheet/librarysheet.sh show textpool fmt/jstr   # signatures of named modules
sh tools/librarysheet/tests/librarysheet_test.sh             # CI, job checks
```

A module is a folder below `lib/` with a `BUCK` file (not below `tests/`). Its line of purpose comes from the README's title after `:`, else the
README's first sentence, else the first comment of a header, else the first comment of `BUCK`; it is cut to 80 characters. A module with none of these is listed as `(no purpose stated)`. `lib/**/catalog` modules
are only named. Nothing is committed, so nothing goes stale. It is an error, never a gap: a folder `lib/TIER/NAME` without any `BUCK`, a header the reader cannot
follow (`show`). The table at the end of the whole index is `write-this.md`, written by hand.

`show` reads the `*.h` files directly in the module's folder. It prints declarations, `static inline` signatures, function-pointer typedefs and the
function-pointer members of structs. It cannot see: macros, what a macro declares, types without function pointers (read the header), and whether a
folder without a `BUCK` file below a module belongs to it. It does not run a preprocessor, so both sides of an `#if` are read.
