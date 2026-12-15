# house.roles

A pure module of the house system (F533), run as a shared instance (`house_system.shared`), so every House subsystem reads
the same people book. It folds the Venue people facts routed into House (`house.foreign` 4 to 8: `people.added`, `named`,
`email_set`, `removed`, `owners_seeded`) into the selector `house.roles` (`house_roles_book`, 17,680 bytes): up to 128
people (number, active, name and email of at most 64 bytes each) and up to 4 owner emails of 3 to 64 bytes.

`owners_seeded` replaces the owner list; it is applied only when its count is at most 4, each listed length is 3..64, the
unlisted lengths and the reserved bytes are zero and the lengths add up to the tail. A fact that does not apply (a person
past 128, an unknown number, a bad length) is counted in `unapplied` and changes nothing else.

| Function | Gives |
|---|---|
| `house_roles_caller(book, ticket)` | the `house_caller` that `house_access` decides on: the ticket's person and caller class, its door, and the role: owner when the person is active and their email matches an owner email (ASCII case ignored), staff when active, none when removed or unknown |
| `house_roles_name(book, person)` | the person's name, empty when unknown |

Files: `house_roles.h`, `src/house_roles_glue.c` (folds, selector), `src/house_roles_fold.c`, `src/house_roles_owners.c`,
`src/house_roles_caller.c`; `tests/house_roles_test.c` (the folds and the caller by value), `tests/house_roles_fuzz.c` (random
people facts against a model book), `tests/house_roles_bench.c` (the kit with the five foreign kinds).
