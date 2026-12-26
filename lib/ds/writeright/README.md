# lib/ds/writeright

Which paths a task may change. Pure: no state, no clock, no file is opened. Whoever holds the tree asks it: the tools, and
the check of an offered change. Reading is always allowed.

`writeright_may` answers for one path; `writeright_say` puts the sentence for the agent into a buffer.

| Answer | Meaning |
|---|---|
| `WRITERIGHT_YES` | below a folder of the task, or that folder itself, and no closed folder stands against it |
| `WRITERIGHT_NO_TABLE` | the table of closed folders is empty or broken: nothing is allowed |
| `WRITERIGHT_BAD_PATH` | an empty part, `.`, `..`, `*`, a control character, or `/` at the start or the end |
| `WRITERIGHT_CLOSED` | in a closed folder that no open task has as its subject |
| `WRITERIGHT_TAKEN` | in a closed folder that another open task holds; task number 0 never holds one |
| `WRITERIGHT_HOLDS` | the path is a folder with a closed one in it |
| `WRITERIGHT_NOT_YOURS` | outside the folders of the task; closed folders are named before this |

Paths are compared by whole parts. A folder is opened only by the task that names exactly this folder; with a star it names
the real folder. That task also needs a folder that covers the path. The first of two tasks holds it until its row is taken
out by the caller. `opened` holds the subjects of all open tasks, in the order in which they were opened.

The caller gives every path that a change writes, moves or deletes, old and new name, file by file, and follows no link. A
folder that holds a closed one is a no as a whole, with one gap: a name with a dot in the place of a star counts as a file.
So `lib/mod/README.md` holds nothing, but a real folder `lib/mod/a.b` gets a yes as a whole too, although each file in its
catalog is closed. Whoever asks file by file does not meet this gap.

The rule sees only the path: a row that a tool put into `tools/evscopes.toml` is a no as well, so whoever checks an offered
change must know such rows himself.

## `closed.txt`

Each line is a folder or file, one blank and a word: `build`, `toolchain`, `headers`, `gate` or `events`. `*` is one whole
part. At most 64 lines, each with a line end. A wrong line refuses the whole list; `writeright_read` returns its number, or 0.
When a catalog lies at a new depth, `closed.txt` needs a line. The rows of a table point into the text that was read.

## Tests

| Test | Covers |
|---|---|
| `writeright_may_test` | each answer, whole parts, stars, one open task at a time, folders above closed ones |
| `writeright_read_test` | good and wrong lines, 64 rows, what our own list closes and leaves open |
| `writeright_say_test` | every sentence, unknown answers, a short buffer |
| `writeright_fuzz` | any text as a table; a yes exactly when a second, simple function says so |
