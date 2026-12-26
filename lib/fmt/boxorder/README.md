# lib/fmt/boxorder

The order a keeper reads before it runs a program in a box, and the names of the keeper's files. Pure: no I/O, no allocation, no writable
static data.

**An order holds paths, never a secret.** A program that needs a login gets the path of a file. This module cannot see a secret; the rule is the
caller's.

## The text

At most 16,384 bytes. The lines stand in this order, each ends with a line break, and nothing follows `end`.

| Line | How many | Content |
|---|---|---|
| `boxorder 1` | 1 | the version |
| `cwd PATH` | 1 | the folder the program starts in, an absolute path |
| `env NAME=VALUE` | 0 to 32 | the whole environment of the program |
| `arg WORD` | 1 to 96 | the program and its arguments; the first word is an absolute path |
| `clear WORD` | 0 to 16 | the command that makes sure the box is gone; the first word is an absolute path |
| `end` | 1 | |

- A value is what stands between the first space and the line break, spaces included. It may be empty where no path and no name is asked for.
- Refused, when reading and when writing: a control byte (0 to 31, 127) in a value, a path that is not absolute, an `env` without a name or
  without `=`, one entry too many, a text that is too long. When reading also: an unknown line, another order of the lines, a missing `end`,
  bytes after it. The words themselves are not judged.
- `boxorder_read` copies the text into the caller's `store` and sets the lists of `boxorder` on words in it. Each list ends with NULL, as
  `lib/io/posix_proc` wants it. The `store` must live as long as the `boxorder` and must not be the text itself. After a refusal the `boxorder`
  is all zeros.
- `boxorder_write` gives the number of bytes, 0 after a refusal. An order that was read is written back as the same bytes.

## Names

`boxorder_name` puts `.order`, `.hold` (the lock), `.out`, `.err` or `.stop` behind the stem of `lib/fmt/attemptfile` for the same key, for
example `c1-e1-a48213.order`. These names are only written; `attemptfile_name_read` refuses them.
