# passkeys library catalog

The `passkeys` library catalog (`EV_SCOPE_LIBRARY`): the passkeys of each person, and who is signed in. It defines no kind numbers;
an application gives them. Every entry is external and consumed. These events are kept for ever: a field never changes, a new event
comes at the end. A range only grows, but the bytes of a text cannot grow where that raises the longest tail: the hash of the entry
contains the longest tail.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others): `passkey.added` of the plan is
`passkeys.added` here.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `passkeys.added` | `passkey.added` | 96 | id (1,023), name (80) | the driver of the sign-in pages |
| 1 | `passkeys.used` | `passkey.used` | 24 |  | the driver of the sign-in pages |
| 2 | `passkeys.refused` | `passkey.refused` | 16 |  | the driver of the sign-in pages: the first at once, then one line a minute |
| 3 | `passkeys.removed` | `passkey.removed` | 16 |  | the module `passkeys`; the driver of the sign-in pages after a rescue |
| 4 | `passkeys.session_opened` | `session.opened` | 56 |  | the driver of the sign-in pages |
| 5 | `passkeys.session_kept` | `session.kept` | 16 |  | the driver of the sign-in pages: once a day for a session in use |
| 6 | `passkeys.session_ended` | `session.ended` | 8 |  | the driver of the sign-in pages when somebody signs out; else the module `passkeys` |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `added` | 0 `point_x` u8[32]; 32 `point_y` u8[32]; 64 `act` u64, 0 to 2^63 - 1; 72 `key` u32, not 0; 76 `person` u32, not 0; 80 `counter` u32; 84 `id_bytes` u16, 16 to 1,023; 86 `name_bytes` u16, 0 to 80; 88 `how` u8, 1 to 4; 89 `flags` u8; 90 `name_held` u8, 1 to 2; 91 `seal_version` u8; 92 `reserved` u8[4] |
| `used` | 0 `act` u64, 0 to 2^63 - 1; 8 `key` u32, not 0; 12 `person` u32, not 0; 16 `counter` u32; 20 `purpose` u8, 1 to 2; 21 `flags` u8; 22 `reserved` u8[2] |
| `refused` | 0 `key` u32; 4 `times` u32, not 0; 8 `reason` u8, 1 to 13; 9 `purpose` u8, 1 to 2; 10 `reserved` u8[6] |
| `removed` | 0 `key` u32, not 0; 4 `person` u32, not 0; 8 `by_person` u32, not 0; 12 `why` u8, 1 to 3; 13 `reserved` u8[3] |
| `session_opened` | 0 `until_us` i64, 1 to 2^63 - 1; 8 `session` u32, not 0; 12 `person` u32, not 0; 16 `key` u32, not 0; 20 `kind` u8, 1 to 2; 21 `reserved` u8[3]; 24 `token_digest` u8[32] |
| `session_kept` | 0 `until_us` i64, 1 to 2^63 - 1; 8 `session` u32, not 0; 12 `reserved` u8[4] |
| `session_ended` | 0 `session` u32, not 0; 4 `how` u8, 1 to 6; 5 `reserved` u8[3] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `until_us` counts like the time in the head:
  microseconds since 1970.
- Passkeys (`key`) and sessions are numbered from 1; a number is never given twice. `point_x` and `point_y` are the public key on the curve P-256.
- **The name** of a passkey is typed in by a person and often holds their own name, so it is held like one: `name_held` 1 plain (tests
  and invented people only), 2 sealed with the key of `person` in the version `seal_version`, as `lib/mod/members/catalog` describes
  it (`key_sort` 1), with a sort of text of its own, *passkey*. It has at most 40 bytes; the length leaves room for 40 more.
- **What stays after an erasure.** The id and the public key are made by the device and hold no name. They stay in plain bytes, because a
  sign-in looks for them, and they are not gone when the person is erased: who has the events and meets the same device again can still
  recognise it.
- `act` is the number of the `acts.asked`, 0 when there was none (a sign-in, a code, an invitation).
- `counter` and `flags` are what the device sent, unchanged. The bits of `flags` are judged before the event, by the check of a touch.
- `how` in `added`: 1 code of the first owner, 2 invitation, 3 touch of another passkey, 4 rescue. `purpose`: 1 sign-in, 2 act.
- `reason` in `refused`: 1 data that cannot be read, 2 unknown passkey, 3 passkey of another person, 4 type, 5 challenge, 6 origin, 7 inside
  a foreign frame, 8 hash of the address, 9 nobody present, 10 person not verified, 11 backup flags, 12 signature, 13 counter. `key` is 0 when
  the passkey is unknown. `times` is how often since the last such line.
- `why` in `removed`: 1 by hand, 2 rescue, 3 its person was removed. `kind`: 1 browser, 2 window of a program.
- `how` in `session_ended`: 1 signed out, 2 late, 3 ended by its person from another session, 4 pushed out by a newer one, 5 its passkey is
  gone, 6 its person is gone.
- **No secret.** A session token is 32 random bytes; only its SHA-256 is here.

`lib/rt/evcat` checks the ranges. It cannot check one field against another: an `added` by touch without an act is for the module to
refuse.

## State types

| Type | Bytes | Content |
|---|---|---|
| `passkeys_keys` | 614,408 | 512 rows `passkeys_key` (1,200), at most 8 for one person; `used_us` the last use, 0 for never; `refused` the refusals of the day `refused_day` (days since 1970, UTC) |
| `passkeys_sessions` | 28,680 | 512 rows `passkeys_session` (56) |

The first `count` rows are in use. `last` is the highest number given so far. A zeroed table is the empty one. State types are not
part of the lock.
An application provides 643,088 bytes of static memory for them; its group, window and step hold no state (`lib/mod/members/catalog`).

## Rules to read the lists by

`passkeys_rules.h` (target `:rules`) answers from the two states, so that nobody has a second copy of a rule. It lies here because modules
and the edge may use a library catalog and not the module. **Who writes an event asks first**: a stored event cannot be taken back.

| Question | Answer |
|---|---|
| `passkeys_may_touch` | *needs a second* for an owner with one passkey, but for the act that adds one |
| `passkeys_may_add` | not for an id that is known, whoever has it; not a ninth of one person; not when 512 are there |
| `passkeys_may_remove` | not the last of a person, and *needs a second* for the last two of an owner |
| `passkeys_may_open` | only when all 512 sessions are taken and none is the person's own: no |
| `passkeys_may_end`, `passkeys_other_session` | an own session; one after the other all others of the same person |
| `passkeys_session_good`, `passkeys_session_end` | good before its end and never without a time; the end is 30 days after the last use |
| `passkeys_refused_on` | the refusals of a passkey on the day of a time |

Whether somebody is an owner stands in `members`; the caller says it in `passkeys_holder`.

## Files

`passkeys.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/passkeys/catalog`; `passkeys_lock_test` holds it to the
catalog. `passkeys_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range
at its edges. `passkeys_rules_test` tries the rules at their edges.
