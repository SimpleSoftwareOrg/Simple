# keybook: outside-service keys with their previous values

A pure library. It holds up to 32 keys in one fixed-size `keybook` (no pointers), each with its current and previous value,
and turns the book into file bytes and back. It does no I/O and no allocation; the caller owns the book and the file buffer.
The credentials file (`lib/fmt/credfile`) is hand-written text and stays as it is.

## Calls

| Call | What it does |
|---|---|
| `keybook_rules_ok(rules, count)` | Checks a caller's constant table of keys |
| `keybook_form_ok(rule, value)` | Whether a pasted value has the form of the rule |
| `keybook_new(book, salt)` | Wipes the book and takes the 32-byte salt |
| `keybook_set(book, name, value, by)` | Current becomes previous, `value` becomes current |
| `keybook_back(book, name, by)` | Exchanges current and previous; there must be a previous |
| `keybook_remove(book, name, by)` | Wipes both values; the row keeps its name, person, time and new change number |
| `keybook_value(book, name)` | The current value, a view into the book, or `{NULL, 0}` |
| `keybook_holds(book, name)` | Whether the book has a row for the name, removed rows included |
| `keybook_facts(book, name, fact)` | Set or not, has previous, source, person, time, change number, fingerprint |
| `keybook_write` / `keybook_read` | Book to file bytes and back |
| `keybook_wipe(book)` | Overwrites the whole book |

`value` may be a view from `keybook_value` or the start of a row's previous value; no other view into the book.

The name and host rules are those of `lib/fmt/credfile`, written here again because its parse index does not fit a library's
stack limit; `keybook_credfile_test` holds the two equal. The fingerprint is HMAC over `mbedtls` in three parts, because
`lib/fmt/hmac` takes one buffer and the joined message does not fit that limit either; the tests pin its values.

`by` is the person, UTC seconds and source (1 a person, 2 renewed by the server). Each change takes the next value of one
book-wide counter. `set` and `remove` stamp the current value with `by`. `back` stamps the value that becomes current with
`by`; the value that becomes previous keeps the stamp it had.

## Limits

32 names; a name is a credentials-file secret name of at most 64 bytes (so none ends in `_HOSTS`); a value is 1 to 1,024
bytes of any kind (`keybook_form_ok` is where the caller refuses bytes that are not visible ASCII).

A rule has a `number` 1 to 32, a unique `name`, 0 to 4 different hosts that the credentials file would accept, a form, an
account (0 none, 1 test, 2 live, 3 staff) and the texts `service`, `title`, `hint` of at most 80 bytes each. A table has at most 32 rows.

Forms take only bytes 0x21 to 0x7E. 1 bot token: 6 to 12 digits, `:`, 30 to 64 of `A-Z a-z 0-9 _ -`. 2 number: 1 to 32
digits. 3 long key: 16 to 1,024 bytes. 4 short secret: 12 to 256 bytes.

Fingerprint: the first 8 bytes of HMAC-SHA-256, keyed with the salt, over the name, one zero byte and the value. All zero
when the key is not set.

## Failure cases

A refused call changes nothing. `KEYBOOK_SAME`: the value is already current, or there is nothing left to remove.
`KEYBOOK_FULL`: a 33rd name. `KEYBOOK_ABSENT`: no such row. `KEYBOOK_NO_PREVIOUS`. `KEYBOOK_SPENT`: the change counter
is at its maximum. `KEYBOOK_BAD_ARG`, `KEYBOOK_BAD_NAME`, `KEYBOOK_BAD_VALUE`. `KEYBOOK_NO_HASH`: the hash library failed.

`keybook_write` refuses a buffer under 69,848 bytes (`KEYBOOK_SHORT`) and a book that breaks its own rules
(`KEYBOOK_BAD_BOOK`). `keybook_read` refuses another size, magic, version or sum, a length above its maximum, a repeated
name, an impossible stamp or name, and non-zero bytes after a name, a value or the last row. A refused read leaves a wiped,
empty book. Rows with names that no table knows are kept.

The library cannot make a file replacement atomic: that is the writer's work. A mix of old and new bytes is refused by the sum.
The sum finds damage, not a forger.

## Wiping

A replaced, removed or wiped value is overwritten in the book, and so are the library's temporary copies. The file buffer
given to `write` or `read` holds values in clear: the caller wipes it.

## File layout

69,848 bytes, little-endian, always the same bytes for the same book.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 8 | `SKEYBOOK` |
| 8 | 4 | layout version, 1 |
| 12 | 4 | rows in use |
| 16 | 8 | change counter |
| 24 | 32 | salt |
| 56 | 32 x 2,180 | rows; unused rows are zero |
| 69,816 | 32 | SHA-256 of all bytes before it |

A row: name length (4), name (64, zero padded), current value (1,056), previous value (1,056).
A value: person (8), seconds (8), change number (8), source (4), length (4), bytes (1,024, zero padded).
