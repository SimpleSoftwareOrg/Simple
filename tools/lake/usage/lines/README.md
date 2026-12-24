# tools/lake/usage/lines

Gives the whole lines of a file one after another, through a window of the caller. The file is read through a table with one
function, `read_at(context, path, piece)`, so this package opens nothing itself and a test can hold its files in memory.

- A line has to fit into the window together with its end. A longer one is skipped and counted in `too_long`.
- Reading stops at `size`, also when the file has grown. An unfinished last line is not given and not counted.
- `whole` is the place behind the last whole line, a skipped one included.
- A file that cannot be read, or that ends before `size`, sets `failed`. The lines before that were given.
- A line points into the window and is good until the next call.
- Reading begins at `from`, which is 0 or the `whole` of an earlier reading.

The caller fills `files`, `path`, `size` and `from`, then calls `usage_lines_start`. `usage_files_of` reads the tables of a
state folder (`ports_kfs_t`) in the same way; `usage_file_size` gives 0 for a table that is not there.

## Tests

`usage_lines_test`, and `usage_lines_fuzz`: against a simple loop over the whole text, with windows and pieces of 1 to 16 bytes.
