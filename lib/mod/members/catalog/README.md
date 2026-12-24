# members library catalog

The `members` library catalog (`EV_SCOPE_LIBRARY`): who belongs here, who is an owner and who is invited. It defines no kind
numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field never
changes, a range only grows, a new event comes at the end.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others), so the events have longer names here
than in the plan. In C everything here begins with `people_`, because C keeps names that begin with `mem` for its own library.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `members.owners_set` | `owners.set` | 8 | the mail addresses, 64 bytes each, at most 8 | the application, at each start, from its configuration |
| 1 | `members.owner_accepted` | `owner.accepted` | 16 |  | the driver of the sign-in pages after a code; the module `members` after a touch |
| 2 | `members.person_added` | `person.added` | 24 | address (64), name (64) | the driver of the sign-in pages |
| 3 | `members.person_removed` | `person.removed` | 16 |  | the module `members` |
| 4 | `members.invite_made` | `invite.made` | 56 | address (64), name (64) | the driver of the sign-in pages |
| 5 | `members.invite_ended` | `invite.ended` | 8 |  | the module `members` |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `owners_set` | 0 `count` u8, 0 to 8; 1 `reserved` u8[3]; 4 `bytes` u32, 0 to 512 |
| `owner_accepted` | 0 `act` u64, 0 to 2^63 - 1; 8 `person` u32, not 0; 12 `how` u8, 1 to 2; 13 `reserved` u8[3] |
| `person_added` | 0 `act` u64, 0 to 2^63 - 1; 8 `person` u32, not 0; 12 `by_person` u32; 16 `invite` u32; 20 `address_bytes` u16, 1 to 64; 22 `name_bytes` u16, 0 to 64 |
| `person_removed` | 0 `person` u32, not 0; 4 `by_person` u32, not 0; 8 `why` u8, 1 to 2; 9 `reserved` u8[7] |
| `invite_made` | 0 `until_us` i64, 1 to 2^63 - 1; 8 `invite` u32, not 0; 12 `by_person` u32, not 0; 16 `code_digest` u8[32]; 48 `address_bytes` u16, 1 to 64; 50 `name_bytes` u16, 0 to 64; 52 `reserved` u8[4] |
| `invite_ended` | 0 `invite` u32, not 0; 4 `how` u8, 1 to 3; 5 `reserved` u8[3] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `until_us` counts like the time in the head:
  microseconds since 1970.
- People and invitations are numbered from 1; a number is never given twice. `by_person` is who did it. In `person_added`,
  `by_person` and `invite` 0 mean: nobody invited this person, it is the first owner with a code.
- `act` is the number of the `acts.asked` that was agreed, 0 when there was none.
- `how` in `owner_accepted`: 1 code, 2 touch of an owner. `why` in `person_removed`: 1 taken out by an owner, 2 left. `how` in
  `invite_ended`: 1 used, 2 withdrawn, 3 late.
- `owners_set`: each address fills its 64 bytes with zeros at the end. A reader goes by `count`, which is checked against the length;
  `bytes` is `count` times 64 and is not checked against it.
- `invite_made` carries the name that the owner gave with the invitation, because `person_added` needs it days later. 0 bytes: no
  name was given. The plan's table has the address only.
- **No secret.** An invitation code is 32 random bytes; only its SHA-256 is here. The one-time code of an owner is short, so not even
  its digest is stored.

`lib/rt/evcat` checks the ranges. It cannot check one field against another: a touch without an act is for the module to refuse.

## State types

| Type | Bytes | Content |
|---|---|---|
| `people_table` | 17,416 | 128 rows `people_person` (136): number, owner or not, address, name |
| `people_invites` | 5,896 | 32 open invitations `people_invite` (184) |

The first `count` rows are in use. `last` is the highest number given so far. A zeroed table is the empty one. State types are not
part of the lock.

## Files

`members.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/members/catalog`; `members_lock_test` holds it to the
catalog. `members_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range
at its edges.
