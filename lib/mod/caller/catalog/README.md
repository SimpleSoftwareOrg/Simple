# caller library catalog

The `caller` library catalog (`EV_SCOPE_LIBRARY`): the conversation by which the front of a server learns who a
signed-in caller is. It defines no kind numbers; a subsystem catalog that lists an entry gives it a kind. Every entry
is external and consumed. The fixed parts and the tails below are the structs of `caller_catalog.h`.

Entries 0 to 3 are those of `plan/wave5/host.md` section 3.5 and carry the address in plain text. Entries 4 to 6 hold the same
conversation without one: a person is named by a digest, and a text is sealed. The four older entries stay as they are.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `caller.ask` | 16 bytes | text, 318 |
| 1 | `caller.known` | 16 bytes | text, 254 |
| 2 | `caller.gone` | 8 bytes | none |
| 3 | `caller.refused` | 16 bytes | text, 254 |
| 4 | `caller.ask_sealed` | 56 bytes | sealed text, 462 |
| 5 | `caller.known_sealed` | 64 bytes | sealed text, 462 |
| 6 | `caller.refused_sealed` | 48 bytes | none |

## caller.ask

Emitted by `mcpserve.serve`; consumed by the directory system. Asks the directory for the caller with an email.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `email_bytes` | u16, 0..254 | tail part 1 |
| 10 | `name_bytes` | u16, 0..64 | tail part 2: the name `caller.c` computes (the email's local part, or `Invoice reader`) |
| 12 | `reader` | u8, 0..1 | 1 for the reader client |
| 13 | `reserved` | u8[3] | zero |

Tail: the email, then the name; at most 318 bytes.

## caller.known

Emitted by the directory system on every add and email change, for every person with an email after every start, and
as the answer to an ask (with the holder when the email was already held); consumed by `caller.directory` (folds) and
`mcpserve.serve` (resumes).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection, 0 when not an answer |
| 8 | `person` | u32 | directory person |
| 12 | `email_bytes` | u16, 0..254 | tail part 1 |
| 14 | `reserved` | u16 | zero |

Tail: the email; at most 254 bytes.

## caller.gone

Emitted by the directory system when an email is cleared or its person removed; consumed by `caller.directory`.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `person` | u32 | the person who has no email now |
| 4 | `reserved` | u32 | zero |

No tail.

## caller.refused

Emitted by the directory system; consumed by `mcpserve.serve`, which answers every call parked on that email.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `conn` | u64 | connection |
| 8 | `email_bytes` | u16, 0..254 | tail part 1 |
| 10 | `reason` | u8, 1..3 | 1 bad email, 2 full, 3 not added: a removed person holds the email, or the add was refused |
| 11 | `reserved` | u8[5] | zero |

Tail: the email; at most 254 bytes.

## The three sealed entries

| Event | Who writes it | Who reads it |
|---|---|---|
| `caller.ask_sealed` | the front of a server (`mcpserve`), once for all calls that wait for the same digest | the one list of people of the application; the driver that has the store of keys, for `waiting` |
| `caller.known_sealed` | the list of people: as an answer, after each start, and after each change of a person | the front and its directory; each system that needs to know who is an owner or how a person is called; the driver with the store of keys, for `waiting_free` |
| `caller.refused_sealed` | the list of people | the front, which answers all calls that wait for this digest; the driver with the store of keys, for `waiting_free` |

No module writes or reads them yet. **A program must be able to read these entries before another one writes them**: first a release
in which every reader folds them, then one that writes them. The same holds when a range grows: a value outside of its range refuses the
whole step of the writer. `caller.gone` holds only a number and serves both forms.

**Who is meant** is `address_digest` together with `digest_key`. The digest is `personseal_digest` (`lib/fmt/personseal`) of the
address. People are found by comparing it, and nothing is opened. Two digests with different numbers of the key are never compared.

**Which start.** `conn` has the number of the start in its upper 32 bits and a counter from 1 in the lower ones. News, which is no
answer, has 0 in the lower half and the start of the list in the upper half. A reader drops an answer, news or a refusal of another start than
its own (`caller_is_of_start`): after a restart an old line can arrive late, and it could make somebody an owner again.

### caller.ask_sealed

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `conn` | u64, 2^32 to 2^63 - 1 | the first connection that waits |
| 8 | `address_digest` | u8[32] | digest of the checked address |
| 40 | `waiting` | u32 | number of the *waiting* key that sealed the text, 0 without a text |
| 44 | `digest_key` | u16, from 1 | number of the key of the digest |
| 46 | `address_bytes` | u16, 0..294 | tail part 1: the address, sealed; 0 not sent |
| 48 | `name_bytes` | u16, 0..168 | tail part 2: the name, sealed; 0 not sent |
| 50 | `seal_version` | u8 | version of the key, 0 without a text |
| 51 | `key_sort` | u8, 3 | sort of the key: 3 waiting |
| 52 | `caller` | u8, 1..4 | who asks, with the numbers of `call_ticket.caller`: 1 a person, 2 the reader of invoices, 3 only claimed (never written), 4 a program. A reader takes a number it does not know for 4 |
| 53 | `spare_byte` | u8, 0 | |
| 54 | `spare` | u16, 0 | |

The text may be missing, and in most applications it is: only a list that takes in whoever asks needs it.

### caller.known_sealed

Each one tells everything anew: it takes the place of all that was known of the person.

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `conn` | u64, 2^32 to 2^63 - 1 | that of the question; for news the start of the list, with 0 in the lower half |
| 8 | `address_digest` | u8[32] | digest of the person in the list |
| 40 | `person` | u32, from 1 | number of the person |
| 44 | `waiting` | u32 | the *waiting* key that the row of this person still needs, with or without a text here; 0 none |
| 48 | `digest_key` | u16, from 1 | number of the key of the digest |
| 50 | `address_bytes` | u16, 0..294 | tail part 1: the address, sealed. No reader needs it, so a writer leaves it 0 |
| 52 | `name_bytes` | u16, 0..168 | tail part 2: the name, sealed; 0 not told |
| 54 | `seal_version` | u8 | version of the key, 0 without a text |
| 55 | `key_sort` | u8, 1..3 | 1 the key of `person`, 3 that of `waiting`; 2 is refused by the check |
| 56 | `is_owner` | u8, 0..2 | 0 the list cannot say yet, 1 no, 2 yes. 0 and every number a reader does not know count as no |
| 57 | `spare_byte` | u8, 0 | |
| 58 | `spare_short` | u16, 0 | |
| 60 | `waiting_free` | u32 | a *waiting* key that no row of the list needs any more; 0 none |

### caller.refused_sealed

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `conn` | u64, 2^32 to 2^63 - 1 | that of the question |
| 8 | `address_digest` | u8[32] | that of the question |
| 40 | `waiting_free` | u32 | `waiting` of the question; 0 when it had none or a row still needs it |
| 44 | `digest_key` | u16, from 1 | that of the question |
| 46 | `reason` | u8, 1..6 | 1 to 3 as in `caller.refused`; 3 is one word for unknown, taken out and erased. 4 on the list of owners, and nobody is an owner yet; 5 invited, and the invitation is open; 6 the digest cannot be compared, ask again. A reader takes a number it does not know for 3 |
| 47 | `spare_byte` | u8, 0 | |

There is never a text.

## Sealed texts and their keys

The form (sort and version of the key, lengths) is that of `lib/mod/members/catalog`, without its field `held`: these entries have no
value for *plain*. Address and name are sealed each for itself, under the same key. A module has no key: it copies sealed bytes or leaves
them out.

Whoever is new has no number yet, so their text is sealed with a key of the sort *waiting*. When the list takes the person in, the
text is sealed anew with the key of the person. A waiting key is destroyed when no row of the list holds it and no question with it is
open. A refusal alone does not destroy the key: the text of a refused question can be opened until no row holds its key and no other
question with it is open.

The digest stays in old events when a person is erased, also that of somebody who only asked. Whoever has the key of the digests and
already knows an address can still test it.

The spare fields are plain fields with the range 0 to 0 and not reserved ones: the hash of an entry holds the role and not the range, so
they can be used later. The lengths can never grow.

## caller_checks.h

`lib/rt/evcat` checks each range alone. These functions hold the rules over more than one field. A writer asks before it writes, a fold
before it uses a stored event. They do not repeat the ranges.

| Rule | ask | known | refused |
|---|---|---|---|
| a length is 0, or 29 and more: a seal adds 28 bytes | yes | yes | |
| `seal_version` is 0 exactly when there is no text | yes | yes | |
| a name comes only with an address | yes | | |
| `waiting` is 0 exactly when there is no text | yes | | |
| `key_sort` is 3 when `waiting` is not 0, and else 1 | | yes | |
| `caller` is not 3 | yes | | |
| `waiting_free` is 0 or another number than `waiting` | | yes | |
| the lower half of `conn` is not 0 | yes | | yes |
| the digest is not 32 zero bytes, which `personseal_digest` leaves when it refuses an address | yes | yes | yes |

A plain text under a wrong `seal_version` cannot be seen here; it shows when somebody opens it.

## Files

`caller.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/caller/catalog`; `caller_lock_test` holds it to the catalog and
the hashes of the four older entries to fixed texts. `caller_sealed_rows_test` holds fields, places and ranges, `caller_sealed_payload_test`
lengths, spare bytes and the edges of each range, `caller_checks_test` the rules above. `caller_stories_test` runs 85 invented events of
19 stories through all checks and pins the bytes of three. `caller_checks_fuzz` compares the checks with a second reading of the bytes.
