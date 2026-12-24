# lib/fmt/personseal: seal and open the text of one person, and the digest of a mail address

An event is kept for ever (`docs/architecture.md`, 9.5). So a name or an address stands in it only sealed, with a key
of that one person. This package is the pure half: the caller hands in the key. The keys live in
`lib/drv/personkeys`. The package holds nothing, reads no file and draws no random bytes.

## The calls

| Call | What it does |
|---|---|
| `personseal_seal(key, label, text, sealed)` | Seals 1 byte up to the limit of the sort. `key.nonce` is 12 random bytes, new for each text: the same 12 bytes twice with one key would give both texts away |
| `personseal_open(key, label, sealed, text)` | Opens it, only with the same key and the same label |
| `personseal_digest(key, address, digest)` | 32 bytes to compare addresses without opening one; false and zeros when there is no address or it is longer than 254 bytes |
| `personseal_most(text_sort)` | The longest text of a sort, 0 for a sort that does not exist |

The caller gives the place for the result (`personseal_room`). It must not overlap the input. After every refusal its
`length` is 0.

| Answer | When |
|---|---|
| `PERSONSEAL_E_ARG` | Something is missing, the label names nothing, or text and result overlap |
| `PERSONSEAL_E_LENGTH` | An empty text, or one longer than its sort allows |
| `PERSONSEAL_E_ROOM` | The place is too small |
| `PERSONSEAL_DAMAGED` | The sum does not fit: changed, cut, another key, or another label. The sum cannot tell which |
| `PERSONSEAL_E_CIPHER` | mbedTLS refused |

## The bytes

ChaCha20-Poly1305 of the linked mbedTLS (RFC 8439). A sealed text is

    12 random bytes | the covered text, as long as the text | a sum of 16 bytes

So a seal adds `PERSONSEAL_ADDED_BYTES` = 28. The layouts of the events keep room for `PERSONSEAL_SPARE_BYTES` = 40.

These 15 bytes are sealed with the text but are not in it: the words `sealed 1`, the sort of the key, the sort of the
text, the version of the key (one byte each), and the number (4 bytes, smallest first). So a text cannot be moved to
another person or be taken for another sort.

**Sealed texts lie in stored events.** These bytes and the numbers below never change; new sorts are added at the end.
`personseal_pinned_test` holds three sealed texts and three digests. They were computed with a second program that was
written for this from RFC 8439, not with this code.

| Sort of text | Number | Longest |
|---|---|---|
| mail address | 1 | 254 |
| name of a person | 2 | 128 |
| name of a passkey | 3 | 40 |
| name in `keyring` | 4 | 64 |
| title of a notice | 5 | 96 |
| words of a notice | 6 | 480 |
| note to an answer | 7 | 2,000 |
| words of an agent's talk | 8 | 4,096 |
| message to the factory | 9 | 4,096 |
| answer of the factory | 10 | 16,384 |

Sorts of keys: 1 person, 2 invitation, 3 waiting. Person 5 and invitation 5 are two.

## The digest

HMAC-SHA256 (`lib/fmt/hmac`) over the address without blanks around it (space, tab, line ends) and with the 26 ASCII
letters small. Every other byte counts. Two addresses without blanks have one digest exactly when
`caller_email_equal` of the front door calls them equal; the test walks the table of `personmark`. The front door does
not cut blanks, the digest does: the two rows with blanks stand in a test of their own.

The digest is not a seal. Whoever has the key of the digests and already knows an address can check whether it is the
one. Whoever has only the digest learns nothing from it.

## Tests

`personseal_standard_test` (the example of RFC 8439, 2.8.2, against the linked mbedTLS; a right
sum with an impossible length), `personseal_pinned_test`,
`personseal_text_test`, `personseal_digest_test`, and `personseal_fuzz` (opening any bytes; a round of seal, change
and open).
