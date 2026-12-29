# keycard

Pure package: the card about the keys for posting, for owners. It takes a picture of the key store (open, locked, away, refuses us; per key there,
missing or unusable), which keys are in use, and whether the store's pages have an address, and fills `keycard_table`.

| State | Card |
|---|---|
| not known (no store, or nothing heard yet) | none |
| open, all there | one calm line, "3 keys there", with the way to the store's own page, where a key is replaced |
| open, a key missing or unusable | card that needs you; a button for each such key; the others are one line, "2 keys there" |
| open, the store refuses one name | card that needs you; that key is named in the line, no button |
| locked | card that needs you, button to unlock, no rows |
| away, refuses us | card that needs you, no button, no rows |

`show` says which card a place wants: `KEYCARD_SHOW_WRONG` (above the posts) only when something is wrong, `KEYCARD_SHOW_FINE` (below them) only when all is
fine, `KEYCARD_SHOW_NOW` (the page of the evening) only when a key in use is wanting, or, while the store is not open, when any key is in use. That one
counts and names only keys in use and has one button and no rows. `keycard_go` and `keycard_adds` say where the buttons lead.
Without an address (`linked` false) there are no buttons and the line names the wanting keys. The names of the keys stand in one table in
`src/keycard_words.c`: one for a row, one for a sentence. No value of a key, and no part of one, ever comes here.
While posts wait for a missing key the card also says how late a post may be and still go out at once; the limit is `late_limit_s`, the setting.
That promise is only for channels that are on: `off` says for each key whether some or all of its channels are switched off, and the card then says
that such a channel stays off until a person switches it on.

The card is there only while this process runs a store. The key of the staff bot counts as used while the staff messages are on, or are off only
because that key is missing. `PAGE_LINKS` takes the store as `https://` and a host; an address with a path, `?` or `#` is left out with a line at the start.
