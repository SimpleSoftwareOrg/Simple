# disk_page

Pure JSON page formatter and button text formatter for `run.disk`.
It holds no state, allocates nothing, does no I/O, reads no clock, and has no writable static data.
It only reads and only names. Nothing here deletes, orders, or offers to.
It builds its text from `disk_words_lines.h` so the page uses the same words and numbers as `disk_words_say`.

## API

- `disk_page_put(writer, view, words)`: writes one JSON object to `writer`. `words` needs at least `DISK_PAGE_WORDS` (256) bytes. If `writer` or `words` is NULL, or `words` is smaller, nothing is written.
- `disk_page_free(text, view)`: writes at most `DISK_PAGE_BUTTON_BYTES` (14) bytes for the button and returns a tone constant (`DISK_PAGE_TONE_NONE`, `DISK_PAGE_TONE_PLAIN`, `DISK_PAGE_TONE_WARNING`, `DISK_PAGE_TONE_ERROR`).

## JSON members

Every member is always present. An empty text is `""`. An empty list is `[]`.

- `state`: the watch line from `disk_words`. When `view` or `view->book` is NULL, it says `the disk is not watched by this factory`. When the watch is off, it says only the cause and every other member is empty.
- `places`: active places in order of number. `t` is the place line. `u` is the totals tail without the place name, or `""` when the place has no folders.
- `note`: says no folder has a size yet when folders were found and none was read; else `""`.
- `largest`: up to 10 read rows, largest first, with `s` (size, `at least` when partial), `n` (name), and `w` (place, label, age, and `, grows X/h` when growing). Then up to 3 unread rows (`read_us` 0), lowest number first, with `s` = `size not read yet`, `n` (name), and `w` (place). Extra unread rows fold into one row with `s` and `n` empty and `w` = `and N more, size not read yet`.
- `garbage`: `Garbage by fixed rules: N folders, X GiB. Nothing is deleted from here.` (singular `1 folder`), or `no folder is known to be garbage`.
- `rows`: up to 6 garbage rows, largest first, with `s`, `n`, and `w` (place, reason, and run number when present and not hidden). Extra garbage rows fold into one row with only `w` = `and N more, X GiB together`.

## Budget

All string values together stay within `DISK_PAGE_BYTES` (5,888) bytes, counted as text before JSON escapes.
A row is written whole or not at all.
Only garbage rows give way. The longest texts of all else, with 10 read and 3 unread folders, have at most 5,665 bytes together.
The count in `and N more` covers every row not shown, for any reason.

## Button

`disk_page_free` picks the active readable place nearest to its floor:
`RUN_DISK_BELOW` before `RUN_DISK_WARNING` before other levels, then smallest free space above the floor, then lower place number.
Gone and unreadable places do not count.
It prints whole GiB rounded down, whole TiB from 10,000 GiB, and whole PiB from 10,000 TiB.
When the watch is off, state is missing, or no eligible place exists, it leaves `text` empty and returns `DISK_PAGE_TONE_NONE`.
