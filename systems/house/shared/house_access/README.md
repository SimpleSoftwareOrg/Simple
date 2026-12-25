# house.access

The pure access decision of the house system: who may do what with the incident case files (`cases`, R-10), their
profiles and media, and the know-how base (`knowhow`, R-9). Source: the lane D design
`design-r10-access.md` (features 2026-12-14), its section "Changes after the independent review" binding over the
earlier sections, the plan sections R-9 and R-10 and decision D13.

It is a library, not a module: no writable data, no I/O, no allocation, no event catalog type and no call into another
module. Callers fill plain structs from their own state and get a `house_verdict` back. Every value in those structs may
be anything (ruling T1): unknown values are refused or ignored, never used as an index.

## API (`house_access.h`)

| Function | Decides |
|---|---|
| `house_access_case(caller, house_case_ask)` | one `cases` action (1 `list` .. 21 `media_original`) on a case or a profile |
| `house_access_media_get(caller, house_media_ask)` | getting one media item by its scope |
| `house_access_media_attach(caller, house_media_ask)` | attaching one media item to a case (`into` 1) or a know-how article (`into` 2) |
| `house_access_knowhow(caller, house_knowhow_ask)` | one `knowhow` action (1 `list` .. 13 `require`) on an article |
| `house_access_knowhow_opens(caller)` | whether the know-how menu opens for `caller`: calls `house_access_knowhow` for `list` with no article |
| `house_access_grant_level(case, person, today)` | the caller's live grant level on a case: 0 none, 1 view, 2 contribute |
| `house_access_grant_slot(case, person)` | where a grant to `person` goes: its existing slot, else the next free, else 16 (full) |

`house_verdict` holds `answer`, what the caller is told, and `audit`, the outcome the `cases.viewed` record carries:
1 allowed, 2 refused, 3 not found, and for `answer` also 4 full (audited as refused). A missing target is a `NULL`
pointer.

## Decision table, in order (the first row that matches decides)

### Every function

| # | When | Answer / audit |
|---|---|---|
| 1 | `caller` or the ask is `NULL`; class is not 1 (2 service reader, 3 log mode, anything else); person 0; inactive; role not 1 staff or 2 owner | refused / refused, whatever the target |
| 2 | the action or the `into` value is not a known value | refused / refused |

### `cases` (`house_access_case`)

| # | When | Answer / audit |
|---|---|---|
| 3 | `list`, `search`, `people` | allowed (rows are filtered with `get` and `person`; a staff person without grants sees none) |
| 4 | `bans` | allowed for an owner or a staff person with the door labour role, else refused |
| 5 | `create`, `audit` | allowed for an owner, else refused |
| 6 | `person`, `set_person`, or `erase` when the ask names a profile | the profile rules (rows 12-16) |
| 7 | every other action targets the case: missing or erased | not found / not found, owners too |
| 8 | owner: `grant` with person 0 or a level not 1 or 2; `revoke` with person 0 | refused / refused |
| 9 | owner: `grant` to a person who has no slot among 16 full ones | full / refused |
| 10 | owner | allowed |
| 11 | the caller's live grant level (below) is 0 | not found / refused |
| 11a | `get`, `media_get` with level 1 or 2; `add_entry`, `add_action`, `complete_action`, `media_attach` with level 2 | allowed |
| 11b | any other action of a grantee (`update`, `set_outcome`, `export`, `media_original`, `grant`, `revoke`, `erase`, or contribute actions with level 1) | refused / refused |
| 12 | profile missing: `set_person` by an owner (a new profile) | allowed |
| 13 | profile missing or erased | not found / not found, owners too |
| 14 | owner | allowed |
| 15 | no link (of the first 2,048, `NULL` links skipped) is a case the caller may `get` | not found / refused |
| 16 | `person` | allowed; `set_person` and `erase`: refused / refused |

A live grant: the grant's person is the caller, its level is 1 or 2, and it has no end day or `today <= end_day` (the
end day is the last day of access). Only the first `min(grant_count, 16)` grants are read: a 17th grant can never be
stored (row 9) and a stored count above 16 reads 16. The highest live level of the caller wins.

### Media (`house_access_media_get`, then for attach `house_access_media_attach`)

| # | When | Answer / audit |
|---|---|---|
| 17 | media missing | not found / not found |
| 17a | the scope is not 1 to 4 | refused / refused |
| 18 | scope 1 staff or 4 door (the photo of an active ban) | allowed for any staff person or owner |
| 19 | scope 2 owners | allowed for an owner, else not found / refused |
| 20 | scope 3 case: the case missing or erased | not found / not found, owners too |
| 21 | scope 3 case: owner, or a live grant on the case | allowed, else not found / refused |
| 22 | attach, `into` 2 know-how: scope 3 case or 4 door | refused / refused (know-how never takes case media) |
| 23 | attach, `into` 2 know-how | allowed for an owner, else refused |
| 24 | attach, `into` 1 case: `house_access_case` with `media_attach` on the destination | its verdict unless allowed |
| 25 | attach, `into` 1 case: owner | allowed (an owner may re-scope any media they see) |
| 26 | attach, `into` 1 case: a contributor | allowed only for scope 3 media whose case has the destination's `case_id`, else refused |

### Know-how (`house_access_knowhow`)

| # | When | Answer / audit |
|---|---|---|
| 27 | `list`, `search` | allowed (rows filtered with `get`) |
| 28 | `create`; the article facts are the requested access, or none | an access not 1 staff or 2 owners: refused, owners too; else allowed for an owner; staff: allowed for 1 staff, refused for 2 owners or none |
| 29 | the article is missing | not found / not found |
| 29a | the access is not 1 staff or 2 owners | refused / refused, owners too |
| 30 | owner | allowed |
| 31 | the article is owners-only (access 2) | not found / refused |
| 32 | `get`, `history`, `read` | allowed; every other action (`update`, `attach`, `link`, `archive`, `restore`, `check`, `require`): refused |

## No existence oracle

Whatever the caller may not see answers exactly like what does not exist: answer 3 not found. "Refused" is only told
about a target the caller can already see, or for an action that has no target, so the answer never depends on whether a
hidden thing exists. The audit outcome keeps the truth for the owners' audit view: refused for a hidden thing that
exists, not found for a missing or erased one. `house_access_knowhow_opens` takes only the caller, never an article, a count
or a list, so its answer cannot reveal that a hidden article exists.

## Decisions this package made where the design left a choice

- `list`, `search` and `people` are allowed to every staff person and filtered per row, rather than refused to staff
  without grants: the answer then never depends on grants the caller cannot see.
- `bans` needs the door labour role for staff (the review's recommendation; the caller sets `door` for every staff
  person while the door role is not assigned). The door media scope is open to every staff person, as the task says.
- A 17th grant is refused (answer 4 full) and a stored count above 16 reads 16; a regrant to a person already in the
  table is allowed on a full table.
- `set_person` with no profile is the creation of a profile (owners only); `erase` names a profile or else the case.
- The door scope and the case scope are both case media: know-how refuses both.
- A profile counts at most 2,048 links (the case capacity), the rest is ignored.

## Tests

Six `c_test` suites (69 tests) name every rule above by value, and `house_access_fuzz` compares every decision for
random callers, actions, scopes, grant tables and link lists with extreme values (days at `INT32_MIN` and `INT32_MAX`,
counts at the caps and past them, `UINT32_MAX` persons) against an independent slow model in
`tests/house_access_model.c`, and checks that replacing a not-found target with a missing one changes nothing.
A repeatable local run of the built binary:

```
setarch -R <house_access_fuzz__bin> -seed=1 -runs=200000 -reload=0
```

Recorded run (2026-12-14, `toolchains//:linux_fuzz`): 200,000 runs, no finding, about 1 s (cov 411, ft 1049). Five hand
mutants (end day `>` to `>=`, the 2,048 link cap minus one, the same-case test inverted, `bans` without the role, the
16-grant read cap minus one) each died within this run.
