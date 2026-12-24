# lib/ds/textpool

File contents in memory, each stored once and found by its SHA-256. **A view from `textpool_get` is valid until the next
`textpool_put`**: a put may move or overwrite what lies in the pool. Use, drop and get move nothing. One thread, no
clock, no files.

| Part | Content |
|---|---|
| `textpool_memory` | memory of the caller: a byte arena, a table of rows, and the longest text that is taken |
| `textpool_init` | an empty pool over this memory |
| `textpool_put` | checks the digest against the bytes and stores them with one use; a text that is there gets one more use |
| `textpool_use`, `textpool_drop` | one use more or less; false when the text is not there, and a drop also when it has no use |
| `textpool_get` | a view of the bytes; false when the text is not there. Looking is no use |

| Answer of a put | Meaning |
|---|---|
| `TEXTPOOL_STORED` | the text is new in the pool |
| `TEXTPOOL_SHARED` | it was there, with or without a use |
| `TEXTPOOL_WRONG_DIGEST` | the bytes do not have this digest; nothing changed |
| `TEXTPOOL_TOO_LONG` | longer than the limit; nothing changed |
| `TEXTPOOL_FULL` | nothing that may go makes enough room, or the use count is at its end; nothing changed |

- **What goes.** Only a text without a use, the one longest unused first. A text without a use can still be there; who
  needs it again asks with `textpool_use` and puts it when the answer is false.
- **Room.** New bytes go to the end of the arena. When the end is too short, unused texts go until the new text and an
  eighth of the arena are free (or none is left), and the others move together. So bytes are moved now and then and not
  at each put. When texts in use fill more than seven eighths, every put may move the whole arena.
- **The bytes of a put** must not lie in the arena of the pool.

Start values are in the header: 256 MiB, 131,072 rows of 76 bytes (10 MB), 16 MiB for one text. The files of this
repository, about 13,000 with 87 MB, fill a third of it.

`tests/textpool_test.c` covers each rule alone. `tests/textpool_model_test.c` makes 20,000 random steps in each of six
pools that are too small and compares with a plain model after every step; `tests/textpool_fuzz.c` does the same with
free sizes and steps, from an empty pool or from a filled one with every second text dropped.
