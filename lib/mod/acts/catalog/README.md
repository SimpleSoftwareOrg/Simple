# acts library catalog

The `acts` library catalog (`EV_SCOPE_LIBRARY`): what needs a person's touch, the yes with its proof, and the end. It defines no
kind numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field never
changes, a new event comes at the end. A range only grows, but the bytes of a text cannot grow where that raises the longest tail:
the hash of the entry contains the longest tail.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others): `act.asked` of the plan is `acts.asked` here.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `acts.asked` | `act.asked` | 72 | text shown (2,088), scope (128) | the system that wants the act |
| 1 | `acts.agreed` | `act.agreed` | 32 | the proof: random bytes (32), device data (256), client data (1,024), signature (72) | the driver of the sign-in pages after a checked touch, and nobody else |
| 2 | `acts.ended` | `act.ended` | 24 |  | the driver of the sign-in pages or the module that asks (refused), the module `acts` (late), the asking system (withdrawn, done, failed) |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `asked` | 0 `subject_digest` u8[32]; 32 `until_us` i64, 1 to 2^63 - 1; 40 `reference` u64; 48 `asker` u32; 52 `whose` u32; 56 `kind` u16, 1 to 11; 58 `text_bytes` u16, 1 to 2,088; 60 `scope_bytes` u16, 0 to 128; 62 `asker_class` u8, 1 to 3; 63 `asking_part` u8, 1 to 5; 64 `seal_key` u32; 68 `text_held` u8, 1 to 2; 69 `reserved` u8[3] |
| `agreed` | 0 `act` u64, 1 to 2^63 - 1; 8 `reference` u64; 16 `person` u32, not 0; 20 `key` u32, not 0; 24 `random_bytes` u8, always 32; 25 `asking_part` u8, 1 to 5; 26 `device_bytes` u16, 37 to 256; 28 `client_bytes` u16, 1 to 1,024; 30 `signature_bytes` u16, 8 to 72 |
| `ended` | 0 `act` u64, 1 to 2^63 - 1; 8 `reference` u64; 16 `by_person` u32; 20 `how` u8, 1 to 5; 21 `asking_part` u8, 1 to 5; 22 `reserved` u8[2] |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `until_us` counts like the time in the head:
  microseconds since 1970. **`act` is the number of the `acts.asked`.**
- **Which question was answered.** An asker in another system does not know the number of the act. So `agreed` and `ended` repeat
  `reference` and `asking_part` of `asked` unchanged. `reference` is the asker's own number, and any value is allowed. Two askers can use the
  same one; `asking_part` tells them apart: 1 questions to a person, 2 limits for money, 3 keys and openers, 4 people and passkeys, 5 an
  action of the application itself. 0 is refused; new parts come behind them.
- `kind`: 1 new version for all users, 2 key, 3 machine in, 4 machine out, 5 new owner, 6 new passkey, 7 delete for good, 8 standing yes,
  9 money limit (set or raised), 10 another paper opener, 11 a person into the team of a project. New kinds come behind them.
- `asker` is the person asking or in whose name a program asks, 0 for nobody. `asker_class`: 1 person, 2 agent (also a program with a
  person's token), 3 machine. `whose` is the person it belongs to, 0 for nobody.
  **For a new version (kind 1) it is not a person but the project the change is for**: any person of its team may agree. For kind 11 it
  is the person who comes into the team. The asking system fills it from its own facts, never from a request.
- **Kind 11.** `reference` is the bytes 8 to 15 of the `members.team_joined` that follows: `person` (u32), then `project` (u32), each with the
  lowest byte first. As a number it is `person + project * 2^32`. `agreed` and `ended` repeat it. `subject_digest` is the SHA-256 of
  these 8 bytes.
- `subject_digest` is the SHA-256 of what the act is about. For a new owner (kind 5) it is the `address_digest` of `members`, because anybody
  could try addresses against a digest without a key.
- **The text** is shown whole to the person and has at most 2,048 bytes. When it holds a name or a mail address, it is sealed: `text_held` 1
  plain, 2 sealed with the key `seal_key`, as `lib/mod/members/catalog` describes it; the length leaves room for 40 more. A module
  cannot seal, so it writes people by their number; then plain is right. When the key is destroyed, a sealed text cannot be shown again,
  and the proof cannot be checked against it any more. `scope` never holds a name or an address.
- **The proof** in `agreed` is four parts, each with its length: 32 random bytes, the device data (37 to 256), the client data (1 to
  1,024, the most that is read of it), the signature (8 to 72). A record without one of them is refused. A proof is no secret: it is
  good for one challenge only.
  `random_bytes` is always 32. It stands where the plan has a spare byte, because all lengths together must give the text behind the event.
- `how` in `ended`: 1 refused, 2 late, 3 withdrawn, 4 done, 5 failed. `by_person` is who ended it, 0 for nobody.

`lib/rt/evcat` checks the ranges. It cannot check one event against another: a reference that differs from the question's is for the
module to refuse.

## State types

`acts_waiting` (147,464 bytes) holds 64 rows `acts_open` (2,304); the first `count` are in use. `person` and `agreed_us` say who agreed and
when, 0 while nobody has. A zeroed table is the empty one. State types are not part of the lock.

## Files

`acts.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/acts/catalog`; `acts_lock_test` holds it to the catalog.
`acts_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range at its edges.
