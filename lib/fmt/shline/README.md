# lib/fmt/shline

Reads a command line of the usual shell (bash without extra options) into a flat list of steps. Pure: no I/O, no allocation, no writable static
data. It runs nothing, finds no files and does not judge the words themselves.

## Three answers

| Answer | Meaning | What is left |
|---|---|---|
| `SHLINE_READ` | The whole line was understood | `nodes`, `text` |
| `SHLINE_NOT_OURS` | A form of the shell that is not in the list below, or a limit. Not an error: hand over the whole line | `place`, `reason`; no node, no text |
| `SHLINE_BROKEN` | bash refuses this line too | `place`, `reason`; no node, no text |

Reading stops at the first place that decides. After `NOT_OURS` the rest was not judged, so a mistake may still stand there.

## What is read

- Words with `'..'`, `".."`, `\`; comments; a line that goes on after `\`.
- `;`, a line break, `&&`, `||`, `|`, and `!` in front of a pipe.
- `>` and `>>` for channel 1 or 2, `<` for channel 0, and `>&1`, `>&2` for channel 1 or 2, such as `2>&1`.
- Here documents, plain (`<<E`) and quoted (`<<'E'`).
- `NAME=value` in front of a command (signs for patterns and choices are plain text in the value), `$NAME`, `${NAME}`, `$?`.
- `*`, `?`, `[...]`, `{a,b}`.
- `for NAME in ...; do ...; done`, `if ...; then ...; else ...; fi`, `( ... )`, each also with `>`, `<` and so on behind it.

Everything else is `NOT_OURS`. Close to the list, and still not ours:

- `~` at the start of a word or behind `=`, `:`, `,`, `{`, `}`; a single `$` outside of quotes; `$_`; `elif`; `<<-`; `<<<`; `&>`; a here document without its end.
- `$NAME` directly beside a sign of a choice, as in `$A{b,c}` or `{$A,b}`: the shell joins the letters first. `${A}{b,c}` is read.
- A pair of braces without a choice, such as `{}` or `{b}`, that is not inside of another pair, when a later `}` in the same word closes no pair
  and a `,` or `..` that is not inside of a pair stands between the two, as in `x{},b}` or `{b},c}`: bash goes on to that `}`. Signs in quotes do
  not count. `x{},b` and `{b},{c,d}` are read, and so is `{},b}` with the `{}` at the very start of the word.
- `[...]` with a quote, `\`, `$`, `/`, `{` or a second `[` inside; a `[` without its `]` that has a `$` behind it; each `[` inside of braces.
- A pattern or a choice as the file of `>` or `<`.

## The steps

A node is followed by all nodes below it; `end` is the number of the first node after them. So the first child of `n` is `n + 1`, the next one
stands at the `end` of the first, until `end` of `n`. Node 0 is the whole line. `place` is the byte in the source where the form begins.

| Kind | Below it | Fields |
|---|---|---|
| `LIST` | `PIPE`, any number | |
| `PIPE` | commands and forms, joined by a pipe | `join`: run it always, or only after success or failure of what ran before; `negated` |
| `COMMAND` | `ASSIGN`, `WORD`, `REDIRECT`, in the order of the line | |
| `GROUP` | `LIST`, then `REDIRECT` | |
| `FOR` | `WORD`, then one `LIST`, then `REDIRECT` | text: the name |
| `IF` | two or three `LIST` (condition, then, else), then `REDIRECT` | |
| `ASSIGN` | pieces | text: the name |
| `WORD` | pieces | |
| `REDIRECT` | pieces: the file | `flow`, `channel`; `source` for `COPY`; `body` for `HERE`: the number of its `BODY` |
| `BODY` | pieces | stands behind the end of node 0, never inside of it |

The pieces of a word are put together without a gap:

| Piece | Fields |
|---|---|
| `TEXT` | text, quotes and `\` already taken away. It is never a pattern |
| `VARIABLE`, `STATUS` (`$?`) | text: the name; `quoted` |
| `STAR`, `QUESTION`, `CLASS` | `CLASS`: text between `[` and `]` |
| `BRACE` | `CHOICE`, two or more; below each its pieces |

`shline_text` gives the text of a node.

## Left to the caller

- A `VARIABLE` that is not `quoted` is split at blanks, and its value may hold patterns. In an `ASSIGN` and in a `BODY` neither happens.
- A word without a `TEXT` and without a `quoted` piece that comes out empty is no word. `''` gives an empty `TEXT`.
- bash treats arguments of `export`, `declare` and the like as assignments. Here they are ordinary words.

## Limits

65,536 bytes of source, 512 nodes, 8 forms inside one another (groups, loops, conditions and pairs of braces together). To find the end of `{` and
`[` it looks ahead at most 262,144 bytes in one line. A line above a limit is `NOT_OURS` with
`SHLINE_TOO_LARGE`. A zero byte is `NOT_OURS` too.
`text` cannot overflow: each byte of the source is stored at most once.
