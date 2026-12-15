# knowhow_store: a version's text is kept until its blob is confirmed

The module `knowhow.store` of House's know-how. `knowhow.ask` writes the text of every version as one blob and confirms it when
the blob driver answers in the same start. A stop between the two loses the answer: the driver forgets an open stream and
answers nothing that is delivered again. Without this module such a version stayed "not stored" for good, and once a newer
version replaced it, its text could not be shown or restored. This module writes those versions again after the next start.

| Selector | Type | Bytes | Content |
|---|---|---|---|
| `knowhow.unstored` | `knowhow_store_texts` | 525,328 | the texts of at most 64 versions not yet confirmed, oldest first, in a pool of 512 KiB |

- `knowhow.article_set` adds the text of the new version, unless the version is a restored one (it is confirmed in the same
  step, with the old hash) or is held already. `knowhow.body_stored` with the same article, version and size removes it.
- When the 64 rows or the pool are full the oldest text goes and `dropped` counts it. The pool holds at least the last 8
  unconfirmed texts of the largest size.
- **More unconfirmed texts than fit** (the disk refuses blobs for a while): the current text of every article is in
  `knowhow.text` too, so any number of current versions is still written again after a start. A text is lost only when both
  happen before it is confirmed: it is pushed out here, and its article gets a newer version (before or after that). Then that
  one version stays "not stored"; all others are written.

| Input | Output |
|---|---|
| `rt.started` | the first version left waiting by an earlier start whose text is available: `io.blob_part`, `io.blob_close` |
| `io.blob_stored` for such a version | outcome OK and the right size: `knowhow.body_stored`; then the next one is written, until none is left |

- **One version a step.** The order is the book's: articles as they were created, versions from the oldest. The next write
  waits for the answer to the one before, so a start never writes more than one text (at most 60,000 bytes) in a step.
- A `DISK` answer ends the run, so a full disk is not written to over and over; the next start begins again. After any other
  failure the run goes on with the next version, and the failed one is tried again at the next start.
- A stop during the run loses nothing: what was not confirmed is still held, and the next start goes on with it.
- **Writing the same text twice is harmless.** The stream is `article << 32 | version` and a version's text never changes, so
  the driver finds the same content under the same name and answers with the same hash. An answer for a version that is
  already stored changes nothing.
- Versions saved in the current start belong to `knowhow.ask`; neither module acts on the other's versions.
- With no article, or none left waiting, a start posts nothing, so a file from before this module replays as it was.

Files: `knowhow_store.h` (types, `knowhow_store_text_of`), `src/knowhow_store_glue.c`, `src/knowhow_store_texts.c` (the held
texts), `src/knowhow_store_on.c` (the run). Tests: `tests/knowhow_store_test.c` (the folds by value, the rows and the pool one
past their limit), `tests/knowhow_store_story_test.c` (with the real `knowhow.ask` and `knowhow.keep`: a stop before the
confirmation, then replaced, shown and restored; several unconfirmed versions; failures; stops during the run; a repeated
answer; more texts than the pool or the rows hold, with a disk that refuses them, and the one kind of text that is lost), `tests/knowhow_store_fuzz.c` (the held texts stay sound under random facts),
`tests/knowhow_store_random_test.c` (60 seeded stories of random saves, stops, answers and invented answers: one more start
always ends with every version stored).
