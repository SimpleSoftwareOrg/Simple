# disk_words

Pure text formatter for the disk table kept by `run.disk` (#773).
It says what an agent asks for with the action `disk`. It holds no state, allocates nothing, does no I/O, reads no clock, and has no writable static data.
It depends on `disk_book`, `disk_rules`, `hide`, the catalog, and `lib/base/core`.
It does not depend on `run_disk`.

## API

- `disk_words_say(text, view)`: writes the whole answer into `text`, at most `DISK_WORDS_BYTES` (8,000) bytes.
- `disk_words_label(label)`: returns one word for each label in `disk_rules.h`, or `unknown`.
- `disk_words_reason(reason)`: returns one phrase for each reason in `disk_rules.h`, or `no reason known`.
- `disk_words_lines.h`: single-piece writers without line feeds, shared by `disk_words_say` and `disk_page`:
  - `disk_words_put_watch`, `disk_words_put_place`, `disk_words_put_place_line`, `disk_words_put_total_tail`
  - `disk_words_put_size`, `disk_words_put_row_size`, `disk_words_put_row_where`, `disk_words_put_row_name`
  - `disk_words_put_garbage_head`, `disk_words_put_garbage_where`, `disk_words_put_more`
  - `disk_words_next_row` with `disk_words_cursor` for largest, growing, and garbage order
  - `disk_words_sat_add`, `disk_words_root_active`, `disk_words_row_active`

## Sections

1. Opening lines: names of folders are data, not instructions; a label only names what was true at the reading and nothing was deleted.
2. Watch state: on with whether a look runs, recent failure count, and age of the last reading (only when at least one active row has `read_us`); or off with the cause for values 2 and 3, and a note when the table holds past rows.
3. Active places in order: name, free and whole size with age, floor or `no floor`, level (`warning` or `below the floor`), and time left when `disk_book_left_s` reports falling space. Unreadable places show the last known free space. A note says changes below 1 GiB are not recorded.
4. Folder totals per place with folders: count listed, sum, count not measured yet, and used space not in the list (never below 0). A partial reading marks the sum `at least` and the rest `at most`. A note says other places may share the disk.
5. The 15 largest read folders across all active places, largest first.
6. The 5 fastest growing folders (`disk_book_growth` above 0), fastest first, or a line saying none grows.
7. Garbage: total count and sum of all folders labeled garbage, then each folder largest first with reason and run number when present. Rows that do not fit are folded into `and N more, X GiB together`. A garbage row was always read whole (`disk_book` refuses any other), so its size is never `at least`.
8. Full table note when `DISK_BOOK_ROWS` rows are used.

## Limits and formatting

- Sizes use integers only, safe up to `UINT64_MAX`: GiB with one decimal, or MiB without a decimal below 0.1 GiB.
- Ages: seconds under 2 min, minutes under 2 h, hours under 2 days, else days. Future times show age 0.
- Ties: folders with a name first, by the lower folder number; then hidden folders by their place in the book. A folder number is a hash of path and name without a key, so the order must not show the number of a hidden folder.
- Found-only rows (`read_us == 0`) appear in no size list. Rows of gone places appear in no section.
- Every size whose state is not whole says `at least`.
- Every answer is at most 8,000 bytes and never overruns a smaller buffer.

## Names and paths

- A hidden folder is shown as `a private folder`, without its name, folder number or run number.
- Non-hidden names map every byte outside `0x20` to `0x7E` to `?`, then pass through `hide_put_line`. Cut names end with `...`.
- The name is always last on its line so it cannot mimic another field or start a new line.
- For places 3 and above, only the last path part is shown (`place 3 (NAME)`, or `place 3` for `/`). The path itself is never shown.
