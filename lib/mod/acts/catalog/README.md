# acts library catalog

The `acts` library catalog (`EV_SCOPE_LIBRARY`): what needs a person's touch, the yes with its proof, and the end. It defines no
kind numbers; an application gives them. Every entry is external and consumed. These events are kept for ever: a field never
changes, a new event comes at the end. A range only grows, but the bytes of a text cannot grow where that raises the longest tail:
the hash of the entry contains the longest tail.

A library's name stands in front of each of its entries (`lib/rt/evcat` refuses others): `act.asked` of the plan is `acts.asked` here.

| Index | Entry | In the plan | Bytes | Text behind it | Who writes it |
|---|---|---|---|---|---|
| 0 | `acts.asked` | `act.asked` | 64 | text shown (2,048), scope (128) | the system that wants the act |
| 1 | `acts.agreed` | `act.agreed` | 32 | the proof: random bytes (32), device data (256), client data (1,024), signature (72) | the driver of the sign-in pages after a checked touch, and nobody else; **only the module `acts` hears it** |
| 2 | `acts.ended` | `act.ended` | 24 |  | the driver of the sign-in pages or the module that asks (refused), the module `acts` (late, or refused), the asking system (withdrawn, done, failed) |
| 3 | `acts.accepted` | | 88 | | the module `acts`, and nobody else: a yes counts. **This is what an asker waits for** |
| 4 | `acts.not_counted` | | 32 | | the module `acts`, and nobody else: a yes does not count, and why; the act stays as it was |

## Fields

Each field with its place, type and range. A field without a range takes every value.

| Entry | Fields |
|---|---|
| `asked` | 0 `subject_digest` u8[32]; 32 `until_us` i64, 1 to 2^63 - 1; 40 `reference` u64; 48 `asker` u32; 52 `whose` u32; 56 `kind` u16, 1 to 11; 58 `text_bytes` u16, 1 to 2,048; 60 `scope_bytes` u16, 0 to 128; 62 `asker_class` u8, 1 to 3; 63 `asking_part` u8, 1 to 5 |
| `agreed` | 0 `act` u64, 1 to 2^63 - 1; 8 `reference` u64; 16 `person` u32, not 0; 20 `key` u32, not 0; 24 `random_bytes` u8, always 32; 25 `asking_part` u8, 1 to 5; 26 `device_bytes` u16, 37 to 256; 28 `client_bytes` u16, 1 to 1,024; 30 `signature_bytes` u16, 8 to 72 |
| `ended` | 0 `act` u64, 1 to 2^63 - 1; 8 `reference` u64; 16 `by_person` u32; 20 `how` u8, 1 to 5; 21 `asking_part` u8, 1 to 5; 22 `reserved` u8[2] |
| `accepted` | 0 `subject_digest` u8[32]; 32 `until_us` i64, 1 to 2^63 - 1; 40 `act` u64, 1 to 2^63 - 1; 48 `reference` u64; 56 `asker` u32; 60 `whose` u32; 64 `person` u32, not 0; 68 `kind` u16, 1 to 11; 70 `asker_class` u8, 1 to 3; 71 `asking_part` u8, 1 to 5; 72 `spare_number` u64, 80 `spare_mark` u32, 84 `spare_code` u32, each 0 to 0 |
| `not_counted` | 0 `act` u64, 1 to 2^63 - 1; 8 `reference` u64; 16 `person` u32, not 0; 20 `why` u8, 1 to 6; 21 `asking_part` u8, 1 to 5; 22 `spare_code` u16, 24 `spare_number` u64, each 0 to 0 |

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
  person's token), 3 machine. `whose` is the person it belongs to, 0 for nobody. **For a new version (kind 1) it is not a person but
  the project the change is for**: any person of its team may agree. For kind 11 it is the person who comes into the team. The asking
  system fills it from its own facts, never from a request.
- **Kind 11.** `reference` is the bytes 8 to 15 of the `members.team_joined` that follows: `person` (u32), then `project` (u32), each with the
  lowest byte first. As a number it is `person + project * 2^32`. `agreed` and `ended` repeat it. `subject_digest` is the SHA-256 of
  these 8 bytes.
- `subject_digest` is the SHA-256 of what the act is about. For a new owner (kind 5) it is the `address_digest` of `members`, because anybody
  could try addresses against a digest without a key.
- **The text** is shown whole to the person. Neither the text nor `scope` ever holds the name or the mail address of a person: people are
  named by their number, and the page writes the name beside it. The same holds for every name that `lib/mod/keyring/catalog` seals (a
  machine, a paper, a login, an own key): the text gives its number. So nothing here has to be sealed.
- **The proof** in `agreed` is four parts, each with its length: 32 random bytes, the device data (37 to 256), the client data (1 to
  1,024, the most that is read of it), the signature (8 to 72). A record without one of them is refused. A proof is no secret: it is
  good for one challenge only. `random_bytes` is always 32. It stands where the plan has a spare byte, because all lengths together
  must give the text behind the event.
- **`accepted`** repeats digest, reference, asker, class, `whose`, kind and asking part of `asked` as they were stored, so an asker in another system
  needs no second event. `person` is who agreed. `until_us` is the first moment at which the yes is no longer good. `asker`, `whose` and `reference`
  can be 0 and mean the same as in `asked`; no other field of it is ever 0.
- **`not_counted`** repeats `act`, `reference`, `asking_part` and `person` of the `agreed` it answers, also when they fit no act. `why`: 1 no right
  (not in the list, not theirs, no passkey of this person, an owner without a second one), 2 the act is over, 3 it has its yes already, 4 no such
  act is open, 5 reference or asking part belong to another question, 6 the time is not known. New reasons come behind them.
- **The spare fields** of both are plain fields that take only 0 today. 0 means "nothing said". Their range can grow, their place and hash cannot
  change. A reader that knows no meaning for a value treats it like 0.
- `how` in `ended`: 1 refused, 2 late, 3 withdrawn, 4 done, 5 failed. `by_person` is who ended it, 0 for nobody.

`lib/rt/evcat` checks the ranges. It cannot check one event against another: a reference that differs from the question's is for the
module to refuse.

## State types

`acts_waiting` (144,904 bytes) holds 64 rows `acts_open` (2,264); the first `count` are in use. `person` and `agreed_us` say who agreed and
when, 0 while nobody has. `until_us` is the end of the act, and after the yes the end of the yes. A zeroed table is the empty one. State types are not part of the lock.
An application provides 144,904 bytes of static memory for them; its group, window and step hold no state (`lib/mod/members/catalog`).

## Rules to read the list by

`acts_rules.h` (target `:rules`) answers from the states of `acts`, `members` and `passkeys`, so that nobody has a second copy of a rule. It lies here
because modules and the edge may use a library catalog and not the module. **Who writes an event asks first**: a stored event cannot be taken back.

| Question | Answer |
|---|---|
| `acts_may_ask` | is this question new, known already, too late, or is there no place for it; acts that are over do not count |
| `acts_may_agree` | may this person agree to this act now, or why not |
| `acts_yes_fits` | does this yes belong to an open act that waits for it, at this time |
| `acts_yes_allowed` | is the passkey of the yes one of this person, and may the person agree |
| `acts_yes_good` | may the act be done now: it has its yes, and 10 minutes are not over |
| `acts_end_asked`, `acts_end_agreed` | the end of a question, 7 days at most; the end of a yes, 10 minutes after it |
| `acts_over` | is this act over; a row stays in the list until the clock comes |
| `acts_wiring_good` | does an application keep to who hears and writes what (below) |
| `acts_listed` | the open acts one after the other, without those behind a question to a person |

## Who hears what

Every asker, in this or another system, hears `accepted` and `ended`; the page that asked for the touch hears `not_counted`. `agreed` is for the module
`acts` alone. The runtime cannot say so: `lib/rt/evcat` refuses an internal event in a library catalog, and an internal event may only
not cross a subsystem, while other modules of it still hear it. So `acts_wiring_good` answers it for a whole application: no route, no outlet and no
other module takes `agreed`, no other module writes one of these three, and no driver pushes `accepted` or `not_counted`. **The wiring test of each
application that links the module `acts` has to call it.** Nothing forces that yet.

## Files

`acts.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/acts/catalog`; `acts_lock_test` holds it to the catalog.
`acts_payload_test` tries for each entry its smallest and largest record, wrong lengths, each spare byte and each range at its edges. `acts_rules_test`
tries the rules at their edges, `acts_wiring_test` each way on which `agreed` could get out.
