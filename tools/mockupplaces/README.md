# `mockupplaces`: where a page holds names, actions and values

    mockupplaces catalogs/common_types.json catalogs/basic_extensions.json functions.json catalogs/basic.json catalogs/chart.json ... \
        > lib/view/mockup/src/mockup_places_table.c

Whoever changes a drawn page (gives its parts other names, takes its actions away) must know every place where a name or an action can stand.
This program reads the JSON Schemas of A2UI's basic catalog, of JUI's more properties for it and of all JUI catalogs, and writes one C table.
The basic catalog comes first, the others follow in the order of the alphabet.

| Kind | What stands there |
|---|---|
| `MOCKUP_PART` | the name of one part. In `id` it is the part's own |
| `MOCKUP_PARTS` | a list of names, or `componentId` with a `path` of the data |
| `MOCKUP_ACTION` | an action: an `event`, or a `functionCall` |
| `MOCKUP_BOUND` | a value that can be written out, bound with `@path`, or computed with `@call` |
| `MOCKUP_PLAIN` | a value that is only written out |

- A place is written `tabs[].child`: `[]` is every row of a list, the dot goes into an object.
- **A property that only holds other places has no row of its own:** `tabs` is not there, `tabs[].title` and `tabs[].child` are. Look for inner
  places before a property is called unknown.
- A property that is bound or written out as a list has both: `rows` and `rows[].key`.
- The component `""` holds what every component can have: `id`, `@catalogId`, `@accessibility`. `@metadata` is left out: it is open for
  anything, so whoever reads a page must refuse it.
- What stands there comes from the name of the type in the schema. A type the program does not know, a schema that mixes two ways to give a
  type, and a place with two kinds stop it with one sentence and exit code 1. It never guesses.
- The arguments of a function have no rows. Most can be bound or computed, some are only written out (`pattern` of `regex`).
  **One of them is the name of a part:** `grid` of `exportCsv` is the `id` of a DataGrid. Whoever gives parts other names must change it too.
- That an address leads outside, or that a field hides what is typed, does not stand in the table.

## Functions

`functions.json` marks each function of each catalog. A function without a mark, and a mark without a function, stop the program.

| Mark | Meaning |
|---|---|
| `computes` | gives a value and does nothing else. One that gives nothing back cannot have this mark |
| `opens` | does something on the device: opens a link, saves a file, changes the route, takes a step back |
| `asks` | asks the server. None does today |

## When the pin changes

Copy the files into `catalogs/` again, write the two commits here, mark new functions, run the program, and change the numbers in the tests.
A new catalog also gets its `c_embed` in `BUCK` and its row in `tests/mockupplaces_kit.c` and `tests/mockupplaces_table_test.c`.

- A2UI `1dec625a065ee1054d797fc96984462e84e77a51` (JUI's `conformance/a2ui.version`): `common_types.json` from `specification/v1_0/json/`,
  `basic.json` from `catalogs/basic/v1/catalog.json`. They have the Apache License 2.0, in `catalogs/LICENSE-APACHE-2.0.txt`.
- JUI `d6a7ed2ad11c1a882c2f4a3b6181b475732f5816`: `basic_extensions.json` from `tools/catalog/`, all others from `catalogs/NAME/catalog.json`.
  They have JUI's Elastic License 2.0, the same as this repository.
