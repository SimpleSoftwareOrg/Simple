# lib/fmt/resultsay

Turns the result of a build into a few lines that an agent can act on: at most 4,096 bytes of plain ASCII. Pure: no I/O, no memory of its own. It decides nothing: the caller says what is new, `lib/fmt/buildask` says the verdict.

| Part | Line |
|---|---|
| first line | verdict or state, edit, version, first place, sentence |
| errors | `error at PLACE`, with others ` and in N more`; then the quote |
| tests that turned red | `STATUS NAME`, with a file ` at FILE:LINE:COLUMN`; then the quote |
| red as before | `red as before: N` |
| changed on the latest | `changed on the latest: FILE` |
| move hint | `to go on: ws move` |
| tests that turned green | `green again NAME` |
| still running | `still runs: WHAT, about N s more` or `still runs: WHAT, its end is not known` |
| not covered | `not covered: WORDS` |
| left out | `left out: ...; see all of it: ws results` |

A line that begins with `> ` is text out of a test or a compiler. Control bytes are taken out of it, and letters beyond ASCII become `?`.

What found no room is counted in the last line; `ws results` shows it.

Example (`tests/say_not_on_latest.txt`):

```
NOT ON THE LATEST edit 7 on version 2201, first at lib/a/src/a.c:30:12: yours is right, but it no longer fits version 2207
error at lib/a/src/a.c:30:12
> too few arguments to function call, expected 3, have 2
changed on the latest: lib/b/b.h
changed on the latest: lib/b/src/b.c
to go on: ws move
```

| Target | Covers |
|---|---|
| `resultsay_text_test` | the twelve texts, first line, quoted output, control bytes, quick coverage, duplicate errors, unnamed place |
| `resultsay_limit_test` | row and byte limits, 300-byte line cut, largest result, small buffer, unknown enum values |
| `resultsay_fuzz` | byte set, line length, line prefixes, quote count, and 4 KiB limit for any input |
