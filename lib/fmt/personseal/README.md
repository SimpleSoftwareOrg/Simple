# lib/fmt/personseal: seal and open the texts of one person, and the digest of a mail address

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
| `personseal_pieces_seal`, `personseal_pieces_open`, `personseal_pieces_next` | Cut a long text into pieces and join them again, see below |
| `personseal_sealed_bytes(length)`, `personseal_opened_bytes(length)` | How long a text is in its sealed pieces, and back; 0 for a length that no sealed text has |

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

The texts of a person that are kept, each with its sort. A sort gets the longest open text that a catalog allows for it; the catalog
of a text can allow less and checks that itself.

| Sort of text | Number | Longest | Who uses it |
|---|---|---|---|
| mail address | 1 | 254 | `members` |
| name of a person | 2 | 128 | `members` |
| name of a passkey | 3 | 40 | `passkeys` |
| name in `keyring` | 4 | 64 | `keyring` |
| title of a notice | 5 | 96 | `notice` |
| words of a notice | 6 | 480 | `notice` |
| note to an answer | 7 | 2,000 | `notice`, questions (#1476) |
| words of an agent's talk | 8 | 4,096 | `talk` of the crew |
| message to the factory | 9 | 4,096 | `desk` of the crew |
| answer of the factory | 10 | 16,384 | `desk` of the crew |
| title or first line of a question | 11 | 96 | questions (#1476) |
| the question in full | 12 | 4,096 | questions (#1476) |
| words of a request | 13 | 16,384, longer in pieces | work items (#1454) |
| standing yes | 14 | 500 | questions (#1476) |
| proof | 15 | 16,384, longer in pieces | work items (#1454) |
| remark on a page | 16 | 2,000 | papers (#1477) |
| reason, one sort for all reasons | 17 | 2,048 | questions (240), documents (256, #1188), an exception for a fault (2,048), work items, papers |
| name of a purse | 18 | 64 | `work` of the crew (#1400) |
| piece of a file | 19 | 16,384 | voice and pictures of a note (#1476) |

A notice can take over the first line of a question with its seal. Such a title was sealed as sort 11 and opens only as 11, not as 5.

Sorts of keys: 1 person, 2 invitation, 3 waiting. Person 5 and invitation 5 are two.

## Long texts

A text above `PERSONSEAL_PIECE_BYTES` = 16,384 bytes is cut into pieces of this length, the last one shorter. Each piece is sealed for
itself, with 12 random bytes of its own, and the sealed pieces stand one after another in one blob. So the number of pieces follows
from the length, and a text of one piece has the same bytes as without pieces. Only a sort whose longest text is 16,384 can have more
than one piece; for the others the seal refuses the piece.

The helper needs no key, so it goes with `personkeys_seal` and `personkeys_open` as well:

    personseal_rc begun = personseal_pieces_seal(&pieces, text, &sealed);
    personkeys_rc result = PERSONKEYS_OK;
    while (personseal_pieces_next(&pieces)) result = personkeys_seal(store, &label, pieces.piece, &pieces.part);
    bool joined = begun == PERSONSEAL_OK && result == PERSONKEYS_OK;

`personseal_pieces_open` begins the way back, with `personkeys_open` in the loop. These two beginnings answer with the table above.
After a refusal of theirs the loop does not run. In the loop `personkeys` answers with an enum of its own: it has more answers
(`ERASED`, `WRONG_KEY`, `E_FILE` and others) and other numbers, so the two answers need two variables. The loop ends after the
last piece or after the first one that was refused. `sealed.length` is 0 until all pieces are joined; after a refusal it stays 0,
and what was written before is wiped. Go on until `personseal_pieces_next` says false, or nothing is joined or wiped.

**The seal does not know the place of a piece.** Pieces that were left out at the end, changed places or came from another text of the
same person and sort open without a complaint. So the digest of the whole blob is stored beside it and compared before opening.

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
`personseal_text_test`, `personseal_pieces_test`, `personseal_digest_test`, and `personseal_fuzz` (opening any bytes, also as
pieces; a round of seal, change and open, short and in up to three pieces).
