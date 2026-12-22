# channels/chan_keys

What the posting system knows about the keys of outside services: which exist, whether each is set, who changed it and when.
No value of a key is in any event, state, answer or refusal of this module; it has no field that could hold one.

## State (`channels.keys`)

Two entries of the `channels` catalog, both pushed by a driver of the application, are folded:

- `channels.key_changed`: one key of the table in `systems/posting/shared/posting_keys` was set, brought back, removed, renewed,
  found at start or found missing at start. A key number that is not in the table is ignored. An event whose values do not fit
  together (`channels_key_changed_valid`) changes nothing and is counted.
- `channels.key_page`: the address of the page where keys are entered. An empty address means that the page is off.

An event is older, and ignored, when its change number is lower and its time is not later than the stored one. A lower number with
a later time is taken: a new key book counts from 1 again. `missing at start` always counts: it sets the stored number to 0, so
whatever comes next is taken, and a key that was set is listed as missing with the person and time of its last change. A removed
key stays removed and a key never seen stays not set.

`chan_keys_row_of`, `chan_keys_change_of`, `chan_keys_page_of`, `chan_keys_unapplied_count` read the state. `chan_keys_owner_of` gives the
person number of the one active owner with an e-mail (ASCII letter case ignored), or 0. `posting_system.h` offers three of them to drivers.

## Tool `posting_keys` (action `keys`, tool index 4 of `channels`)

No arguments. Only an active owner who is signed in as a person gets the list (the check of `chan_setup`, whose table holds the tool
row). Every call for this tool writes one `channels.setup_audited` (action 4, setting kind 7) and one reply; calls for other tools
are left alone. The answer has one line for each key: service, title, test or live, state, person number, UTC time, the first four
bytes of the fingerprint and whether a previous value is kept; then the page's address, or that there is none for now.

| Refusal | Audit outcome, reason |
|---|---|
| caller is not a person | 2, 1 |
| person is not an active owner | 2, 2 |
| any argument, or arguments that are not an empty object | 4, 3 (one fixed sentence; nothing of the arguments is repeated) |
| state or scratch space is unavailable, or the list does not fit | 2, 4 |

A key that stands only in the server's credentials file is shown as not set.

## Tests

- `tests/chan_keys_fold_test.c`: order of changes, a new book, missing, unknown keys, values that do not fit, the page.
- `tests/chan_keys_list_test.c`: the exact words for each state.
- `tests/chan_keys_gate_test.c`: who is refused, one audit for each call, arguments.
- `tests/chan_keys_owner_test.c`: the owner's number by e-mail.
- `tests/chan_keys_silence_test.c`: a marked value goes through a real key book; every run of 8 of its bytes is searched for in events,
  answers, state and journal.
- `tests/chan_keys_fuzz.c`: random events, pages and calls keep the state's rules.
