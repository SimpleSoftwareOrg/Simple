# disk_page

Pure JSON page formatter and button text formatter for `run.disk`.
It holds no state, allocates nothing, does no I/O, reads no clock, and has no writable static data.
It only reads and only names. Nothing here deletes, orders, or offers to.
It builds its text from `disk_words_lines.h` so the page uses the same words and numbers as `disk_words_say`.

## API

- `disk_page_put(writer, view, words)`: writes one JSON object to `writer`. `words` needs at least `DISK_PAGE_WORDS` (256) bytes. If `writer` or `words` is NULL, or `words` is smaller, nothing is written.
- `disk_page_free(text, view)`: writes at most `DISK_PAGE_BUTTON_BYTES` (27) bytes for the button (`90 GiB free`, `Getting low: 11 GiB free`, `Low space: 3 GiB free`) and returns a tone constant (`DISK_PAGE_TONE_NONE`, `DISK_PAGE_TONE_PLAIN`, `DISK_PAGE_TONE_WARNING`, `DISK_PAGE_TONE_ERROR`).

- `disk_page_has(view)`: which members of that object have something to say (`watched`: the watch is on; `places`; `note`; `folders`: `largest`; `garbage`: `rows`), so that a page leaves out the parts that stay empty.

## JSON members

Every member is always present. An empty text is `""`. An empty list is `[]`.

Every item of `places`, `largest` and `rows` has an `id`, its first member. No two items of one list have the same.

- `p` and the number of the place.
- `f` and the folder number, for a folder whose name is on the page.
- `h` and the place in the book, for a hidden folder. Never its number: that is a hash of path and name without a key, and a guessed name could be checked against it. When a hidden folder goes, another one can get the same `id`.
- `more` for the line that counts what is not shown.

The members:

- `state`: the watch line from `disk_words`. When `view` or `view->book` is NULL, it says `The disk is not watched by this factory`. When the watch is off, it says only the cause and every other member is empty.
- `places`: active places in order of number. `t` is the place line. `u` is the totals tail without the place name, or `""` when the place has no folders.
- `note`: says no folder has a size yet when folders were found and none was read; else `""`.
- `largest`: up to 10 read rows, largest first, with `s` (size, `At least` when partial), `n` (name), and `w` (place, label unless `keep`, age, and `, grows X/h` from 1 MiB an hour on). Then up to 3 unread rows (`read_us` 0), in the order `disk_words` gives ties, with `s` = `Size not read yet`, `n` (name), and `w` (place). Extra unread rows fold into one row with `s` and `n` empty and `w` = `And N more, size not read yet`.
- `garbage`: `Can go, by fixed rules: N folders, X GiB. Nothing is deleted from here.` (singular `1 folder`), or `No folder can go, by fixed rules`.
- `rows`: up to 6 garbage rows, largest first, with `s`, `n`, and `w` (place, reason, and run number when present, not hidden and not already in the name). Extra garbage rows fold into one row with only `w` = `And N more, X GiB together`.

## Budget

All string values but the `id`s, which are not drawn, stay within `DISK_PAGE_BYTES` (5,888) bytes together, counted as text before JSON escapes.
A row is written whole or not at all.
A stretch of a folder's name with no space or hyphen is cut after 24 characters and ends with `...`, so the window does not clip it without a sign; the tool says the name in full. Only garbage rows give way. The longest texts of all else, with 10 read and 3 unread folders, stay below 5,500 bytes together.
The count in `And N more` covers every row not shown, for any reason.

## Button

`disk_page_free` picks the active readable place nearest to its floor:
`RUN_DISK_BELOW` before `RUN_DISK_WARNING` before other levels, then smallest free space above the floor, then lower place number.
Gone and unreadable places do not count.
It prints whole GiB rounded down, whole TiB from 10,000 GiB, and whole PiB from 10,000 TiB.
When the watch is off, state is missing, or no eligible place exists, it leaves `text` empty and returns `DISK_PAGE_TONE_NONE`.
