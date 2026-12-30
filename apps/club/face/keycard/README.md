# keycard

Pure package: the card about the keys for posting, for owners. It takes a picture of the key store (open, locked, away, refuses us; per key there,
missing or unusable), which keys are in use, and whether the store's pages have an address, and fills `keycard_table`.

| State | Card |
|---|---|
| not known (no store, or nothing heard yet) | none |
| open, all there | only `KEYCARD_SHOW_FINE`; the way to the store's own page, where a key is replaced |
| open, a key missing or unusable | card that needs you; `keycard_adds` says which keys have a button |
| open, the store refuses one name | card that needs you; no button for that key |
| locked | card that needs you, button to unlock, no rows |
| away, refuses us | card that needs you, no button, no rows |

`show` says which card a place wants: `KEYCARD_SHOW_WRONG` (above the posts) only when something is wrong, `KEYCARD_SHOW_FINE` (below them) only when all is
fine, `KEYCARD_SHOW_NOW` (the page of the evening) only when a key in use is wanting, or, while the store is not open, when any key is in use. That one
counts and names only keys in use and has one button and no rows. `keycard_go` and `keycard_adds` say where the buttons lead.
Without an address (`linked` false) there are no buttons. No value of a key, and no part of one, ever comes here.
The table holds facts: the state of the store and of each key, how many keys are missing, unusable, refused, there or not looked at yet, which posts wait
(`posts_wait`), how much of what they go to is switched off (`off`), and how late a post may be and still go out (`late_count` in `late_unit`, from the setting).
All words stand in the documents `blocks/keys_wrong.json`, `keys_now.json` and `keys_fine.json`; the promise that a late post still goes out is theirs
to make, and only while `off` is not `all`.

The card is there only while this process runs a store. The key of the staff bot counts as used while the staff messages are on, or are off only
because that key is missing. `PAGE_LINKS` takes the store as `https://` and a host; an address with a path, `?` or `#` is left out with a line at the start.
