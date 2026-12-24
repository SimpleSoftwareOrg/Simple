# tools/lake/command/kind

Turns a shell command into its **kind**: at most two program names, for example `buck2 build+count.py`. Commands of one kind can be
compared with each other, and no argument, folder or value is kept. Pure: no files, no clock.

`command-kind [--pass NAME]...` reads one command text per line and writes one kind per line.

## Rules

- Here-documents and quoted text are not commands. Read are the inside of `$( )` and `<( )`, also between double quotes, and the text
  after `bash -c` or `sh -c`, one level deep: a second `bash -c` inside the first is `bash`. Text in backticks and `$( )` in a
  here-document are not read.
- `cd` and other words of the shell, assignments, `timeout`, `env`, `nice` and the like are passed over with their options. So are
  the programs named with `--pass`. Their options are not known: one with a value must be written `--name=value`.
- An interpreter with a script file is the script, else the interpreter: `python3 -u y.py` is `y.py`, `python3 -c ...` is `python3`.
- Only the file name of a program counts. Programs in the table of `src/command_rules.c` (`git`, `gh`, `docker`...) get their next
  plain word.
- An option the table does not know may have a value. Then the next word is not used: `git --new x log` is `git`, and
  `timeout --new 5 make` gives nothing.
- The first two different programs count. Light ones (`grep`, `cat`, `sed`...) count only when nothing heavier is there.
- `sleep:` in front: there is a loop with a `sleep` in it.
- A word that is not `[A-Za-z0-9_.+-]{1,24}`, begins with `-` or has more than 5 digits is `?`. So is a command without a program.

This is no complete shell. A wrong kind is possible for odd text; an unclosed quote gives no program.

## Limits

| What | Number | Over it |
|---|---:|---|
| Command text | 64 KiB | kind `?` |
| Quotes and brackets in each other | 32 | kind `?` |
| Here-documents that begin in one line | 8 | kind `?` |
| Names to pass over | 16, each a word as above | `command_kind` returns false, the program ends with 1 |

`command_scan` (about 70 KB) and `command_kinds` (about 135 KB) are the caller's memory. Exit codes of the program: 0 done, 1 usage,
2 the input cannot be read, 6 the output cannot be written.

## Tests

`command_kind_test`: the table of commands and kinds. `command_private_test`: marker words appear in no kind, limits.
`command_kinds_test`: one line for each line. `command_kind_fuzz`: a kind has allowed characters only.
