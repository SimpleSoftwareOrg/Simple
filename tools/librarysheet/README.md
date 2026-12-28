# tools/librarysheet

The "already exists" sheet for coding agents: which modules `lib/` has, and their public signatures.

```sh
sh tools/librarysheet/librarysheet.sh show textpool fmt/jstr   # signatures of named modules
sh tools/librarysheet/librarysheet.sh write                    # rewrite docs/library-index.txt
sh tools/librarysheet/librarysheet.sh check                    # red when that file is out of date (CI, job checks)
sh tools/librarysheet/tests/librarysheet_test.sh
```

A module is a folder below `lib/` with a `BUCK` file (not below `tests/`). Its line of purpose comes from the README's title after `:`, else the
README's first sentence, else the first comment of a header, else the first comment of `BUCK`; it is cut to 44 characters. `lib/**/catalog` modules
are only named. It is an error, never a gap: a folder `lib/TIER/NAME` without any `BUCK`, a module without a purpose, a header the reader cannot
follow (`show`). The last table of the index is `write-this.md`, written by hand.

`show` reads the `*.h` files directly in the module's folder. It prints declarations, `static inline` signatures, function-pointer typedefs and the
function-pointer members of structs. It cannot see: macros, what a macro declares, types without function pointers (read the header), and whether a
folder without a `BUCK` file below a module belongs to it. It does not run a preprocessor, so both sides of an `#if` are read.
