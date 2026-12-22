# house.roles

A pure module of the house system (F533), run as a shared instance (`house_system.shared`), so every House subsystem reads
the same people book. It folds the Venue people facts routed into House (`house.foreign` 4 to 8: `people.added`, `named`,
`email_set`, `removed`, `owners_seeded`) into the selector `house.roles` (`house_roles_book`, 20,760 bytes): up to 128
people (number, active, name and email of at most 64 bytes each, with the source number of the fact that set each) and up to
4 owner emails of 3 to 64 bytes with the source number of their list.

Fold contract (F534, lane A backfill): history reaches House after live facts, so an older fact can arrive after a newer
one. Each person is keyed by number and each part (active, name, email) keeps the fact with the highest source number
(`ev_source_seq` of the head, the number the fact has in Venue's log); a tie goes to the later delivery; time decides
nothing. A removal is a tombstone: it keeps the person with `active` 0 and its number, so an earlier `added` delivered
later does not bring them back. A `named`, `email_set` or `removed` for a number not seen yet keeps that part for when the
earlier `added` arrives. The owner list is one row with the same rule. Nothing is counted: facts that lose to a higher
number change nothing and are not `unapplied`.

`owners_seeded` replaces the owner list; it is applied only when its count is at most 4, each listed length is 3..64, the
unlisted lengths and the reserved bytes are zero and the lengths add up to the tail. A fact that does not apply (a person
0 or past 128, a bad length) is counted in `unapplied` and changes nothing else.

| Function | Gives |
|---|---|
| `house_roles_caller(book, ticket)` | the `house_caller` that `house_access` decides on: the ticket's person and caller class, its door, and the role: owner when the person is active and their email matches an owner email (ASCII case ignored), staff when active, none when removed or unknown |
| `house_roles_by_email(book, email, &person)` | how many active people have the email (ASCII case ignored); `person` is set only when it is exactly one, else 0. An empty email or one over 64 bytes matches nobody, also not a person without an email |
| `house_roles_name(book, person)` | the person's name, empty when unknown |
| `house_roles_active(book, person)` | whether the person is in the book and not removed |

Files: `house_roles.h`, `src/house_roles_glue.c` (folds, selector), `src/house_roles_fold.c`, `src/house_roles_owners.c`,
`src/house_roles_caller.c`; `tests/house_roles_order_test.c` (a wrong or unset clock cannot keep a right), `tests/house_roles_test.c` (the folds and the caller by value, an earlier fact after a later one, ties),
`tests/house_roles_fuzz.c` (random people facts with random source numbers and random times against a model book), `tests/house_roles_bench.c` (the kit with the five foreign kinds).
