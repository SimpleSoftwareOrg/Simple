# may: who may see or do something

Pure: no clock, no files, no state, no allocation. One question, one answer, the same for both doors. The tables of areas and needs are the
caller's; this module holds none and knows no name of a system. Closed by default: what it does not know, it refuses.

## Contract

| Function | Result |
|---|---|
| `may_decide(needs, asking, action)` | `allowed`, or a sentence in `text` (`""` when allowed); `hold`: allowed, but a person has to say yes first |
| `may_argument(needs, asking, action, argument)` | whether this argument may be given: the action must be allowed, the argument must have a row, and the term of its rows be held |
| `may_holds(areas, asking, area, level)` | whether this one area is held at `level` |
| `may_need_of`, `may_area_of`, `may_area_named` | a row, or NULL |
| `may_person_read(areas, head, records, &person)` | true and `person` set, or false and `person` as it was |
| `may_person_write(areas, person, records, capacity)` | the bytes written; 0 for an empty list, a list of another form or too little room |
| `may_people_put(areas, people, person)`, `may_people_find(people, person)` | the book of 128 people; a refused list only adds 1 to `ignored` |
| `may_needs_sound(needs, &problem)` | for a test of the tables: true, or the first fault as a sentence |

`asking` is `{person, now_s, caller, door}`. `caller` is the class of `lib/mod/call/catalog`. `now_s` is `INT64_MAX` when the time is
not known: rights with an end then count as ended, and so they do for a time of 0 or less.

**Every time here is in whole seconds since 1 January 1970, UTC**: `now_s` and `until_s`. The head of an event carries microseconds: divide
by 1,000,000 before asking or storing.

## A person

`may_person` is a head of 8 bytes and up to 16 rights of 16 bytes, always the whole list. Flags: 1 owner, 2 active. A right is
`{area, level, until_s}`: level 1 sees, 2 changes and sees, `until_s` 0 is without end, else the right holds while `now < until_s`.
`may_person_read` refuses: a person outside 1 to 128, an unknown flag, more than 16 rights, a length that is not 16 bytes a right, areas
that are repeated or not ascending, an area without a row in `areas` (a right to a later area cannot be stored before that area exists), a
level other than 1 or 2, a reserved byte that is set, and an end that cannot be seconds: below 0 or above 4,102,444,799 (the last second of
2099), as milliseconds and microseconds of today are.

A list is looked at in the same way each time it is asked: one of another form, however it came into memory, counts as no list, and the
person is refused at both doors, an owner too.

## A need

`{action, kind, rule, writes, door, term[3]}`, exactly one row an action. The terms stand from the front without a gap.

| Kind | Asks |
|---|---|
| `MAY_BASIC` | an active person |
| `MAY_OWN` | an active person; the system that answers decides the rest |
| `MAY_OWNER` | the owner mark, and with one term also that its area is in force |
| `MAY_AREA` | `MAY_ALL` or `MAY_ANY` of 1 to 3 terms `{area, level}` |

`door`: `MAY_DOOR_ANY`, `MAY_DOOR_PAGE_ONLY` (refused at Claude's door), `MAY_DOOR_HELD` (allowed at Claude's door with `hold`).

**Arguments.** Every argument of an action has a row of its own, `{action, argument, term}`; one without a row is refused, at both doors. A row
with an empty term (`{0}`) says that the argument needs no more than its action.

## The viewer

`caller` may be `MAY_CALLER_VIEWER` (200): a login of the page that is no person and only looks. It is a class of this module, never stored and no caller of a call. It is allowed
exactly this: at the page's door, without a person, an action that does not write **and** that is named in `needs.viewer`, whatever its need asks of a person. A changing action stays refused
also when somebody names it, and `may_needs_sound` calls such a list a fault. It holds no area, so `may_holds` is false and no argument with a row is its own. A table without a
list, and every action that is new, is closed for it. The sentence is `Not for this login.`

## The order of `may_decide`

1. No need for the action, a need that is not understood, an unknown door or caller, the reader: refused.
2. The logged caller (a server that does not check who calls): refused on the page; at Claude's door it reads, and a write is refused where
   its need is in force.
3. No list for the person, a list of another form, a person who left: refused at both doors, whatever the need.
4. A deed of the page asked at Claude's door: refused.
5. Basic and own: allowed. Owner and area: by the table below. The sentence is that of the first term that is missing.

| | Claude's door | The page |
|---|---|---|
| area in force | an owner, or a right with the level that has not ended | the same |
| area not in force | this module does not limit it | held by nobody, an owner included |
| `MAY_ALL` | every area in force is asked | every term is asked |
| `MAY_ANY` | from the first area in force on, one term must really be held, also one whose area is not in force yet | one term is held |
| owner need with an area | asked once the area is in force | the owner mark and the area in force |
| owner need without an area | always asked | always asked |

An owner is who carries the mark in their list. When the list of owners is empty nobody carries it, and every owner need is refused.

## Limits

3 terms, 16 rights a person, 128 people, 16 areas. A table with more than 16 areas is not read: every area is then unknown and refused.
Finding a row walks the list. A row that stands twice is found by `may_needs_sound`, not by `may_decide`, which takes the first.

## Files

`src/may_decide.c` (the order and the sentences), `_holds.c` (one area), `_people.c` (lists and the book), `_rows.c` (finding rows),
`_check.c` (forms of the tables). `tests/may_cells_test.c` writes out every kind of need against every kind of asker, both doors, with no,
one and all areas in force.
