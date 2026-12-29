# keycard

Pure package: the card about the keys for posting, for owners. It takes a picture of the key store (open, locked, away, refuses us; per key there,
missing or unusable), which keys are in use, and whether the store's pages have an address, and fills `keycard_table`.

| State | Card |
|---|---|
| not known (no store, or nothing heard yet) | none |
| open, all there | calm card, one row per key |
| open, a key missing or unusable | card that needs you; each row leads to its key; a button only when exactly one is wanting |
| open, the store refuses one name | card that needs you; that key is a plain line, no button |
| locked | card that needs you, button to unlock, no rows |
| away, refuses us | card that needs you, no button, no rows |

`show` says which card a place wants: `KEYCARD_SHOW_WRONG` (above the posts) only when something is wrong, `KEYCARD_SHOW_FINE` (below them) only when all is
fine, `KEYCARD_SHOW_NOW` (the page of the evening) only when a key in use is wanting, or, while the store is not open, when any key is in use. Without an address (`linked` false) there are no buttons and the rows are plain lines. The names of the keys stand in one table in
`src/keycard_words.c`: one for a row, one for a sentence. No value of a key, and no part of one, ever comes here.
