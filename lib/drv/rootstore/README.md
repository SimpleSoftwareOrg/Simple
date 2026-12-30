# rootstore: the key store of a program

The root of a program (`lib/drv/root`) calls this package to use `lib/drv/keystore`.

| Call | When | What it does |
|---|---|---|
| `root_store_take` | after the credentials file is read | without any of the lines `KEYSTORE_SOCKET`, `KEYSTORE_ROLE` and `KEYSTORE_SECRET` nothing at all. With one of them the store has to begin, or the program refuses to start with one line, which names the lines and never a value. Any other name that begins with `KEYSTORE_` stops the start too, with one line that names it. The rule table goes to `secrets_keys_apart`, so that the bots are compared also in a program without a key page |
| `root_store_seat` | with the other drivers | gives the store the place before the socket driver, which stays last |
| `root_store_of` | when the HTTPS driver starts | the store, or `NULL` |
| `root_store_end` | on every way out | closes the connection and wipes the whole driver |

`root_config.key_store` says which keys are in the store (the rule table), the store's folder, and how its picture becomes an event. A
`write` that gives 0 bytes pushes nothing: the driver looks at the store, and nobody hears of it.

The role and the secret stay in the memory of the credentials file, which the root wipes at its end too.

Tests: `lib/drv/root/tests/root_key_store_test.c` (every way out), and `apps/club/clubd/tests/key_store_test.c` runs the whole program with a made-up store.
