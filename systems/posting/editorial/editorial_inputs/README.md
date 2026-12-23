# editorial.inputs

Helper for `systems/posting` subsystem `editorial` that holds the editorial input entries, their
structs and sizes, and the shared editorial scope and identity constants used by the catalog and its consumers.

| Part | Content |
|---|---|
| headers | `editorial_inputs.h`; `editorial_forms.h` (entries 67..69 and two checks) |
| kinds | entries 16..46, 61..62, 66..69 and 73 with `EDITORIAL_SCOPE` base constants |
| depends | `lib/rt/evdecl` only |

The catalog `systems/posting/editorial/catalog` re-exports this header through `editorial_catalog.h`; entry
definitions and the lock stay in the catalog package.

## Checks

The catalog's value check knows ranges of single fields. Two pure functions check what it cannot:

| Function | True when |
|---|---|
| `editorial_route_form_valid(form)` | all ranges hold; `lang_two` is absent or two letters `a-z`; exactly `variant_count` names, zero padded, letters `a-z0-9-`; with `enabled` 0 every other setting is zero |
| `editorial_image_prefix_valid(prefix, length)` | length 0, or up to 160 bytes 0x21..0x7E without `?`, `#`, `..` and a leading `/`, ending in `/`; or such a folder, `*` for the picture's path, and `.jpg` or `.jpeg` (`jpeg/*.jpeg`). For the fold: an older `*` before a last `/` is a plain letter |
| `editorial_image_prefix_settable(prefix, length)` | the same, but no `*` except in the second form. For the writer |

A NULL form, or a NULL prefix with a length, is not valid. The functions do not look at whether the route exists.
