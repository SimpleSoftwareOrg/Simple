# `lib/view/pagediff`

Compares two A2UI v1.0 pages (JSON lines): the page a person agreed to and the page the finished software draws. Names each missing or new part, moved part, changed kind, order, words, action, or setting. A page that cannot be read is never equal to anything, not even to itself.

## Sorts and weights

| Sort | Meaning | Weight |
|---|---|---|
| `missing` | Part reached in agreed page, absent in finished page | `PROMISE` |
| `new` | Part reached in finished page, absent in agreed page | `PROMISE` |
| `kind` | Different component name | `PROMISE` |
| `parent` | Different parent part | `PROMISE` |
| `order` | First pair of children out of order under one parent | `PROMISE` |
| `words` | Different text after filling in data (or list row count) | `PROMISE` |
| `action` | Different action | `PROMISE` |
| `setting` | Different other property (including unknown properties) | `DETAIL` |

## Interface

- `pagediff_compare(&ask, &room, &answer)` returns `answer->equal` (`true` only when both pages are `PAGEDIFF_READ` and `counted == 0`).
- `ask.weights` is a bitmask of `PAGEDIFF_PROMISE` (1) and `PAGEDIFF_DETAIL` (2).
- `ask.loose` names up to 32 agreed part ids whose `words` changes are recorded in `answer->loose[i].differs` instead of counted as findings. Other sorts still count.
- States: `PAGEDIFF_READ`, `PAGEDIFF_TOO_LONG`, `PAGEDIFF_NOT_JSON`, `PAGEDIFF_NOT_A_PAGE`, `PAGEDIFF_NOT_KNOWN`, `PAGEDIFF_NO_ROOT`, `PAGEDIFF_TWO_PLACES`, `PAGEDIFF_TOO_MANY`.
- Limits: 1 MiB per page, 512 parts, 65,535 values, 1,024 object members, depth 28, 8 path steps, 64 fill frames, 4 nested data lists, 32 loose names, 64 named findings (all counted), 1 MiB filled value, 64 KiB formatted text, 16,777,216 work units per side.

## Rules and borders

- Only what `root` reaches is a part.
- Words are compared after the data are filled in, so a bound text and a written one can be the same; where a field keeps what is typed is not compared.
- Bindings in actions and settings are compared by the value they have now too: two bindings with the same value, or with none, are the same.
- When a list from the data has no rows on one side or on both, what its template writes out is compared once; a place in the row has no value then.
- A data update with `null` takes a member of an object away, leaves an empty place in a list, and changes nothing where nothing is.
- A data update makes what is missing on its way: a list when the next step is a list number, else an object; an object that is there stays one. A number behind the end of a list, also of a new one, makes the page unreadable.
- Numbers and texts are the same when they look the same, `1` and `1.0` are not.
- A missing property is the same as an empty text, and not the same as its usual value written out.
- A function is not computed: its name and its filled-in arguments are compared; other arguments of `formatString` than `value` are not looked at.
- When a list in a list has another number of rows, the parts in it can be named too.
- What a property is comes from `lib/view/mockup/mockup_places.h`; a component that is not there makes the page unreadable.
- Without equal names a part is found by kind and place; a part taken out in front of it then moves the others, and they are named.
- Pictures, colours and whether a difference is good are not judged.
- A long text bound outside of all lists is not asked for `work`: such a page ends and stays inside its memory, but may take long; the time was not measured.

## Tests

- `tests/pagediff_kinds_test.c`: equal pages, line/key order, all eight sorts, weights, unknown properties.
- `tests/pagediff_words_test.c`: data binding, `formatString`, nested lists, data updates, escaping, non-binding data, part names.
- `tests/pagediff_data_test.c`: `null` updates, rows one by one, lists and objects made on the way, lists without rows, bindings by value.
- `tests/pagediff_match_test.c`: matching by kind and place, nested unmatched parents, loose parts.
- `tests/pagediff_refused_test.c`: unreadable pages, tree/line refusals, invalid `ask`.
- `tests/pagediff_limits_test.c`: part count, finding cap, page size, depth, members, list nesting, work limit.
- `tests/pagediff_fuzz.c`: raw and line-based fuzzing for self-equality, symmetry, and pool bounds.
