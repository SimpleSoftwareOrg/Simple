# editorial.inputs

Header-only helper for `systems/posting` subsystem `editorial` that holds the editorial input entries, their
structs and sizes, and the shared editorial scope and identity constants used by the catalog and its consumers.

| Part | Content |
|---|---|
| header | `editorial_inputs.h` |
| kinds | entries 16..46 and 61..62, 66 with `EDITORIAL_SCOPE` base constants |
| depends | `lib/rt/evdecl` only |

The catalog `systems/posting/editorial/catalog` re-exports this header through `editorial_catalog.h`; entry
definitions and the lock stay in the catalog package.
