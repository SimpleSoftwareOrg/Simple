# cases.file

The folding module of the case files' people, entries, actions and outcomes (house system 6, `cases` slot 2; feature
plan R-10, F537). It has no handler and emits nothing. It folds the recorded-only kinds of the `house.cases` catalog
that F536 declared, so F537 added no kind. State 329,784 bytes, all static, in three selectors:

| Selector | Bytes | Folds | Holds |
|---|---|---|---|
| `cases.people` | 88,088 | `person_set`, `person_role`, `related`, `erased` (a profile) | 512 profiles (16 bytes each), 1,024 profile roles (12), 256 links between cases (8), a 65,536-byte pool of aliases, descriptions and contacts |
| `cases.entries` | 163,856 | `entry_added` | 1,024 entries (32 bytes each), a 131,072-byte text pool |
| `cases.actions` | 77,840 | `action_set`, `action_done`, `outcome_set` | 512 actions (36 bytes each), 256 outcomes (104), a 32,768-byte pool of what, result, authority and reference texts |

Cases are kept indefinitely, so nothing here is evicted: a fold that would not fit leaves the selector as it was, and
`cases.ask` refuses the call before it with a clear text. A profile holds an alias, never a real name; contacts are for
owners only. An erased profile keeps its row and loses its texts (F538 writes `cases.erased`).

## Rules of the folds

- `person_set` makes a profile or replaces its three texts in place (the pool is compacted, so a change never leaks
  bytes); a new profile needs an alias.
- `person_role` adds, changes or (role none) removes a profile's role in a case; a profile is part of at most 32 cases.
- `related` links two different cases once (either order) or unlinks them.
- `entry_added` appends; entries are never changed. The entry number is the case's count plus one.
- `action_set` adds the case's next action or changes one in place; `action_done` sets the result and done or open.
- `outcome_set` keeps one outcome per profile and case, changed in place. A ban keeps its window and scope only when
  `ban_from` ≤ `ban_to` and the scope is all or series with 1 to 4 series; anything else keeps no window.

`cases_file.h` has the read helpers `cases.ask` and `cases.due` use: profile, link, pair, entry, action and outcome
lookups, the room left in each pool and `cases_file_ban_holds`.

## Its text side

`cases_file_show.h` writes what these selectors hold (moved from `cases.ask` in F538, which had grown past 2,000 code
lines): the words of a role, an outcome, a ban's series and a profile's alias, the fill of the nine tables, and the bans
active this club night, 50 a page. It also reads a ban's series ids from text (1 to 4 ids of 32 hex digits).
`cases_file_series_test` pins the ids by value and every refusal. Since F555 (moved from `cases.ask`, which had 3 lines left) it also writes
the people, related cases and actions of a case, a profile, and the list of profiles, 50 a page. Whether the caller may ask at all is checked by `cases.ask` first;
what a text leaves out for a viewer is decided by the rule below.

## Who may see which profile

`cases_file_access.h` is the one place that says it, from its arguments alone: the caller, the day, the book of cases and the people. An owner sees every profile
that isn't erased. Staff see one that is part of a case they may view today. An erased case gives nobody access to its profiles, an erased profile is there for nobody.
The caller lends the room for the facts of 32 cases. `cases_file_access_test` has the table: owner, granted, not granted and removed, against a case
that is open, closed, erased, not granted, granted until yesterday and until today, and a profile in two cases, in none, erased and unknown.

`cases_file_profile_cases` only counts cases and doesn't look at the profile: for an erased one it still gives a number. Never show that number without asking
`cases_file_may_see_profile` first. The list of profiles, its only caller, does: it skips an erased profile before it counts.

## Tests

`tests/cases_file_kit.c` folds invented records (aliases such as `guest-a`) and checks that each pool's slices add up
to its used bytes and that its tail is zero. `cases_file_people_test` and `cases_file_actions_test` pin each fold and
every full table (512 profiles, a full pool keeps the old texts, 32 cases a profile, 1,024 roles, 256 links, 1,024
entries, a full entry pool, 512 actions, 256 outcomes, ban validation); `cases_file_fuzz` folds random records of each
kind and checks the same soundness.
