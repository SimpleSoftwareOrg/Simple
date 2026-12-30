# press catalog

Permanent library catalog for `press.asked` and `press.answered`.

- `press.asked`: 96 fixed bytes plus a text tail of at most 65,408 bytes (32 + 96 + 65,408 = 65,536). The module currently accepts at most 4,096 argument bytes; a longer text goes as a blob and only its digest into the arguments.
- `press.answered`: 32 fixed bytes, no tail. Outcome 1 done, 2 refused, 3 not known, 4 waits.
- `conn` carries bit 63 set, bit 62 always clear (both together mean a look, `rows_looked` in `lib/view/rows`), `starts` in bits 32 to 61 (1 to 1,073,741,823), and a counter in bits 0 to 31.
- A number is never reused; at most one final answer may follow a 4, never two. Its way is still open (a new entry in this catalog, never a change to these two).
