# screenfile: one reader for the documents of blocks and pages

Pure. It reads the whole text of a block file or a page file, checks it and gives what the drawing needs. Storing and drawing use the same reader, so
what was accepted is what can be drawn. It knows no application: the caller hands in the reads with their needs, the joins, the areas, the rules of
documents and the classes of columns (`screenfile_program`).

| Function | Does |
|---|---|
| `screenfile_block_read` | a block: its words, need, settings and sources, and its document bound in one of the forms wide, narrow, pressed |
| `screenfile_page_read` | a page: address, title, need, menu, and 1 to 12 blocks with width, title, settings and optional `when` (`wide`, `narrow`, `broad` or `not_broad`) |

- NULL is "not sound"; then `desk->why`, when it is there, has every fault as `path: words`, one line each, at most 1,024 bytes.
- Reads are found by name in the list of the program when the text is read. A read or a fact that is not there is a fault with the nearest names.
- The need written in a document must cover the need of its reads and of the columns it shows. A document can ask for more rights than its reads, never for less;
  whether a person has them is decided elsewhere, at each look.
- `desk->room` keeps the result, `desk->scratch` (393,216 bytes) is free again after each call. A text has at most 32,768 bytes, a document at most 160 parts.

To read a text once and not at every look: [shelf](shelf/README.md).

| Test | What |
|---|---|
| `screenfile_test` | what a block and a page may say, each refusal with its place, 160 parts and not one more, money is not for everybody |
| `screenfile_fuzz` | any bytes as a block and as a page |
