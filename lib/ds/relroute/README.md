# lib/ds/relroute

Which version serves this customer while a release grows, the old or the new one? Pure, whole numbers only, no state.

## The share: `relroute_version_of`

The parts of a `relroute_share` add up. A customer gets the new version when one of them holds him, and a share of zeros holds
nobody.

| Field | Who gets the new version |
|---|---|
| `always` | the customer with this number. Alone it is the step "one person" |
| `property`, `value` | customers whose property (0 to 3) has this value |
| `parts` | customers whose hash of customer number and `release`, modulo 10,000, is below it: 1,000 are 10% |
| `all` | everybody, also an event without a customer number |

- **Nobody goes back while a release grows** (rule R1), as long as the caller only adds: `always` stays when a country begins,
  the country stays when 10% begin, and `parts` only rises. Then 10% come on top of the country. A caller who clears a field
  or names another value sends those customers back.
- **`release` stays the same for the whole release.** It is in the hash so that not the same customers are always first.
- **0 means not known.** An event without a customer number gets the old version until `all`. A property of 0 matches no share.
- **A property must belong to the customer, not to the event.** When one customer sends two countries, or one kind of event
  carries no country, his events go to different versions. This module sees one event at a time and cannot notice it.
- The hash is fixed for ever: another one would move customers in the middle of a release.

## The key: `relroute_key`

The caller has one row for each kind of event: where the customer number and up to 4 properties stand, as offset and width in
the bytes he hands in. A width is 1, 2, 4 or 8 bytes, smallest byte first, without a sign; 0 means the event does not have it.

| Answer | When |
|---|---|
| `RELROUTE_READ` | the numbers are in `known` |
| `RELROUTE_NO_ROW` | the table does not name this kind. The first row of a kind counts |
| `RELROUTE_REFUSED` | a field of the row ends outside the event, or has another width |

After the last two `known` is all zeros, so the event gets the old version until `all`. They are mistakes in the table: a
kind that carries a customer and has no row breaks R1.

## Tests

`relroute_version_test` covers each rule and counts over 100,000 numbers. `relroute_key_test` covers each field and width at
the last byte of the event and one after it. `relroute_fuzz` takes any table, bytes and share, and compares with a second plain
computation; only the hash itself is not computed twice there, its values stand in the first test.
