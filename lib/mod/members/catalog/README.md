# members library catalog

The `members` library catalog (`EV_SCOPE_LIBRARY`): who belongs here, who is an owner, who is invited and who is in the team of a
project. It defines no kind numbers; an application gives them. Every entry is external and consumed. These events are kept for
ever: a field never changes, a new event comes at the end. A range only grows, but the bytes of a text and the number of addresses
cannot grow where that raises the longest tail: the hash of the entry contains the longest tail.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others), so the events have longer names here
than in the plan. In C everything here begins with `people_`, because C keeps names that begin with `mem` for its own library.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `members.owners_set` | `owners.set` | 8 | a keyed digest of each mail address, 32 bytes each, at most 8 | the application, at each start, from its configuration |
| 1 | `members.owner_accepted` | `owner.accepted` | 16 |  | the driver of the sign-in pages after a code; the module `members` after a touch |
| 2 | `members.person_added` | `person.added` | 64 | address (294), name (168) | the driver of the sign-in pages |
| 3 | `members.person_removed` | `person.removed` | 16 |  | the module `members` |
| 4 | `members.team_joined` | `team.joined` | 16 |  | the module `members`, after the touch of an owner |
| 5 | `members.team_left` | `team.left` | 16 |  | the module `members`; when a person is removed, once for each team, in the same step |
| 6 | `members.invite_made` | `invite.made` | 96 | address (294), name (168) | the driver of the sign-in pages |
| 7 | `members.invite_ended` | `invite.ended` | 16 |  | the module `members` |
| 8 | `members.person_sealed` | - | 56 | address (294), name (168) | the driver that has the store of keys |
| 9 | `members.invite_sealed` | - | 56 | address (294), name (168) | the driver that has the store of keys |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `owners_set` | 0 `count` u8, 0 to 8; 1 `reserved` u8; 2 `digest_key` u16, not 0; 4 `bytes` u32, 0 to 256 |
| `owner_accepted` | 0 `act` u64, 0 to 2^63 - 1; 8 `person` u32, not 0; 12 `how` u8, 1 to 2; 13 `reserved` u8[3] |
| `person_added` | 0 `act` u64, 0 to 2^63 - 1; 8 `person` u32, not 0; 12 `by_person` u32; 16 `invite` u32; 20 `address_bytes` u16, 1 to 294; 22 `name_bytes` u16, 0 to 168; 24 `address_digest` u8[32]; 56 `digest_key` u16, not 0; 58 `held` u8, 1 to 2; 59 `seal_version` u8; 60 `key_sort` u8, 1; 61 `reserved` u8[3] |
| `person_removed` | 0 `person` u32, not 0; 4 `by_person` u32, not 0; 8 `why` u8, 1 to 3; 9 `reserved` u8[7] |
| `team_joined` | 0 `act` u64, 1 to 2^63 - 1; 8 `person` u32, not 0; 12 `project` u32, not 0 |
| `team_left` | 0 `person` u32, not 0; 4 `project` u32, not 0; 8 `by_person` u32, not 0; 12 `why` u8, 1 to 3; 13 `reserved` u8[3] |
| `invite_made` | 0 `until_us` i64, 1 to 2^63 - 1; 8 `invite` u32, not 0; 12 `by_person` u32, not 0; 16 `code_digest` u8[32]; 48 `address_digest` u8[32]; 80 `address_bytes` u16, 1 to 294; 82 `name_bytes` u16, 0 to 168; 84 `digest_key` u16, not 0; 86 `held` u8, 1 to 2; 87 `seal_version` u8; 88 `key_sort` u8, 2; 89 `reserved` u8[7] |
| `invite_ended` | 0 `invite` u32, not 0; 4 `by_person` u32; 8 `how` u8, 1 to 3; 9 `why` u8, 0 to 3; 10 `reserved` u8[6] |
| `person_sealed` | 0 `address_digest` u8[32]; 32 `person` u32, not 0; 36 `by_person` u32; 40 `address_bytes` u16, 1 to 294; 42 `name_bytes` u16, 0 to 168; 44 `digest_key` u16, not 0; 46 `held` u8, 1 to 2; 47 `seal_version` u8; 48 `key_sort` u8, 1; 49 `why` u8, 1 to 3; 50 `reserved` u8[6] |
| `invite_sealed` | 0 `address_digest` u8[32]; 32 `invite` u32, not 0; 36 `by_person` u32; 40 `address_bytes` u16, 1 to 294; 42 `name_bytes` u16, 0 to 168; 44 `digest_key` u16, not 0; 46 `held` u8, 1 to 2; 47 `seal_version` u8; 48 `key_sort` u8, 2; 49 `why` u8, 1 to 3; 50 `reserved` u8[6] |

## Names and mail addresses

These events are kept for ever, so a name or an address of a real person never stands in them in plain text. Erasing a person is
destroying their key (`docs/architecture.md`, 9.5).

- `held` says how address and name are kept, both in the same way: 1 plain, 2 sealed. **Plain is for tests and invented people only.** The
  edge seals before it writes. The module never opens anything and keeps the bytes as they are.
- **Which key.** Keys lie in a store outside of the events (`lib/drv/personkeys`, #1554), with versions. A key is found by its sort and
  its number together: `key_sort` 1 is the key of `person`, 2 the key of `invite`. Each sort has numbers of its own, so destroying the
  key of invitation 5 never touches person 5. When a person comes of an invitation, the texts are sealed anew for the person, and the key of
  the invitation is destroyed; also when it ends unused. `seal_version` is the version of the key, from 1, and 0 for plain texts. Older
  versions stay until the key is destroyed, because older events need them.
- **Sealed** is ChaCha20-Poly1305 of the pinned mbedTLS: 12 random bytes, the text, a sum of 16, in this order, each text for itself.
  The number of the person (or of the invitation), the sort of the text (address or name) and the version of the key are sealed in as
  well: they are not in the text, and nobody can open it without giving the same three. `lib/fmt/personseal` (#1554) fixes their bytes.
- An address has at most 254 bytes and a name 128. Each length leaves room for 40 more, 28 of them are used. An empty name stays empty.
- `address_digest` is the HMAC-SHA256 (`lib/fmt/hmac`) of the address in small letters (only the 26 ASCII letters change, as in
  `caller_email_equal`), without blanks around it and without an end byte. Its key is one for all addresses, used for nothing else, and lies
  outside of the events; `digest_key` is its number, from 1. Two digests can be compared only when this number is the same. So the module
  can answer *is this address an owner, or invited already* without opening anything.
- A digest in an old event stays when a person is erased. Without its key it says nothing; who has the key can still test an address
  they already know.

## When a key or a text changes

`person_sealed` puts a new address, name, digest and their numbers in the place of what is known of `person`; both texts always stand
there whole. It is written when the key of the digests changes, when a person gets a new version of their key, and when a name or an
address changes. `invite_sealed` is the same for an open invitation: a new `invite_made` would need a new number and a new code, and the
link that was sent would end. For a person or an invitation that is not in the list any more, both change nothing. Neither changes who is an
owner.

`why` in both: 1 a new key of the digests, 2 a new version of the key, 3 the name or the address changed. `by_person` is who did it, 0 the
machine. **With `why` 3 it is never 0**: a reader refuses such an event, because `lib/rt/evcat` cannot check one field against another.

**A new key for the digests** goes in this order, at the start of the application, before it lets anybody in:

1. The new key is stored beside the old one, with the next number.
2. `person_sealed` for each person in the list whose `digest_key` is another one, then `invite_sealed` for each open invitation, in the same
   way. Who was removed or erased is not in the list.
3. `owners_set` with the new number, last.
4. The old key is destroyed.

A start after a crash does the same again: the rows show what is left to do, so nothing is lost and nothing is written twice. **Two digests are
compared only when their `digest_key` is the same.** Until step 3 is done, who looks for an address makes one digest with each of the two
keys. A row with another number than `owners_set` is not judged by that list: who was an owner stays one. `owners_set` takes the right only
from a row that has its number and is not on it. An open question for a new owner (`acts.asked`, kind 5) has the old digest as its subject
and has to be asked again.

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `until_us` counts like the time in the head:
  microseconds since 1970.
- People and invitations are numbered from 1; a number is never given twice. `by_person` is who did it. In `person_added`,
  `by_person` and `invite` 0 mean: nobody invited this person, it is the first owner with a code.
- `act` is the number of the `acts.asked` that was agreed, 0 when there was none.
- `how` in `owner_accepted`: 1 code, 2 touch of an owner. `why` in `person_removed`: 1 taken out by an owner, 2 left, 3 erased: the
  key of the person is destroyed, and only the number stays. 3 can also come for a person who was removed before. `how` in
  `invite_ended`: 1 used, 2 withdrawn, 3 late. Only for 2 there are `by_person`, who withdrew it, and `why`: 1 by hand, 2 a newer
  invitation for the same address, 3 the person who invited was removed. Both are 0 when it was used or ran out.
- **Teams.** From `team_joined` on, `person` belongs to the team of `project`, until `team_left`. **An owner belongs to every team
  without a row**, so no event says it. `project` is the application's own number of a project, from 1, because 0 in `whose` of
  `acts.asked` means nobody. `act` is never 0: only a touch brings somebody in. `why` in `team_left`: 1 taken out by an owner, 2 went,
  3 removed as a person. `by_person` is who did it, the person for 2.
- `owners_set`: the digests stand one after the other. A reader goes by `count`, which is checked against the length; `bytes` is `count`
  times 32 and is not checked against it. With a new key for the digests it comes last, after `person_sealed` and `invite_sealed` (above).
- `invite_made` carries the name that the owner gave with the invitation, because `person_added` needs it days later. 0 bytes: no
  name was given. The plan's table has the address only.
- **No secret.** An invitation code is 32 random bytes; only its SHA-256 is here. The one-time code of an owner is short, so not even
  its digest is stored.

`lib/rt/evcat` checks the ranges. It cannot check one field against another: a touch without an act is for the module to refuse.

## State types

| Type | Bytes | Content |
|---|---|---|
| `people_owners` | 264 | the last `owners_set`: 8 digests `people_owner` (32) and the number of their key |
| `people_members` | 65,544 | 128 rows `people_person` (512): number, owner or not, a mark of the event that added them or made them an owner (`made_by`: the lower 40 bits of its number XOR its stamp), digest of the address, address and name as they are held |
| `people_teams` | 24,584 | 1,024 rows `people_team_row` (24), one for each person and project, at most 32 for one person: since when, and `act`, through which the person who took them in is found (`acts.agreed`) |
| `people_invites` | 17,672 | 32 open invitations `people_invite` (552) |

The first `count` rows are in use. `last` is the highest number given so far. A zeroed table is the empty one. State types are not
part of the lock.

**What an application provides:** static memory for these states, 108,064 bytes here (about 1 MB with `passkeys`, `acts` and `keyring`), and
nothing more in its group, window or step, because those hold records and never a state; only a host with `check_states` reads all
states at each call of a handler, which costs time.

## Rules to read the lists by

`members_rules.h` (target `:rules`) answers from the states, so that nobody has a second copy of a rule. It lies here because modules and
the edge may use a library catalog and not the module. **Who writes an event asks first**: a stored event cannot be taken back.

| Question | Answer |
|---|---|
| `people_address_same` | only with the same key number, and never for a digest of zeros |
| `people_may_come` | a new number and address, room, and an open invitation to this address; without one only while nobody is an owner, for an address on the list |
| `people_may_own` | on the list; by a code only while nobody is an owner |
| `people_may_remove` | not an owner when no other owner has a passkey |
| `people_may_join`, `people_in_team`, `people_asker_in_team` | at most 32 teams for one person; an owner is in each; only a person is in one |
| `people_may_invite`, `people_invite_good`, `people_invite_end` | only an owner, for somebody who is not here, at most 32; good before its end, 7 days at most, never without a time |
| `people_may_seal`, `people_may_seal_invite` | what may change, and who may change it: the own address or name, and an owner all; an invitation only an owner |

## Files

`members.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/members/catalog`; `members_lock_test` holds it to the
catalog. `members_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range
at its edges. `members_change_test` folds a small list, changes the key of the digests, stops after each event and starts again. Its fold is
a small one of the test; the module has its own. `members_rules_test` asks the rules. The module is `../people_book`.
