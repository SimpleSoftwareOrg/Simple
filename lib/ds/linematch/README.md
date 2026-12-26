# lib/ds/linematch

Searches in a line as `grep`, `grep -E` and `grep -F` do. No pattern can make it hang. Pure: no I/O, no allocation, no writable static data.

`linematch_compile(pattern, options, program)` turns a pattern into a program, or says why not. `linematch_find(program, line, memory)` looks from
`from` on. After `true` the match is `found[0]` to `found[1]` and group N is `found[2N]` to `found[2N + 1]`, `linematch_none` when it took no part.
Places count from the start of the line; `^` and `\b` look at the whole line. The line must have less than `UINT32_MAX` bytes.

## What a pattern means

| Written | Meaning |
|---|---|
| `( ) { + ?` and the bar extended, with a backslash in front basic; `*` in both | groups, "or", repeats. The other form is the plain sign |
| `{m}` `{m,}` `{,n}` `{m,n}` | up to 255. Extended: a `{` that begins no count is plain |
| `^` `$` | extended: always begin and end. Basic: only where they can be one, else plain |
| `.` | any sign but a line feed |
| `[...]` | as in grep: a backslash is plain, names like `[:alpha:]` |
| `\w \W \s \S \d \D`, `\b \B \< \>` | kinds of signs, edges of a word |
| line feed | "or", in all spellings |

Options: ignore case (Latin letters), whole word, whole line. When both are set, whole line counts.

**Which match:** the smallest begin, then the largest end. The groups are those of the first way to that end, when the left side of an "or" is tried
before the right one and a repeat goes on before it stops.

**What is unclear is refused**, so that the caller can run the real program. A refused program is all zero and matches nothing. Refused are unknown
escapes, back references, look-around, broken groups, sets and counts, and these, where grep is at odds with itself or with others:

- a sign beyond ASCII in brackets, or anywhere outside of them together with "ignore case";
- ignore case: a range with small letters and other signs too, such as `[A-z]`, unless it begins at `A` or before and ends behind `z`;
- extended: `a{}`, `a{1,2,`, and a `{` with nothing in front that begins no count;
- extended: a `)` without its group together with "whole word" or "whole line". Else it is plain;
- `[:alpha:]` and `[^:alpha:]` without the outer brackets.

## Limits, memory, time

2,048 steps, 128 different sets, 15 open groups, counts up to 255; above that `LINEMATCH_TOO_LARGE`. Groups after the ninth work but are not told.
A program has about 37 KB, a memory about 385 KB: keep both static. A memory is all zero before its first use, then it serves any number of programs.
Each step is walked at most once for each place. The place behind the last byte is one too, so at most (bytes + 1) times steps are walked.
`visited` counts them. A pattern that begins with plain text is searched by that text (`prefix`) first.

## Not like the others

- Every sign beyond ASCII counts as part of a word in `\w`, `\b` and "whole word", a dash or a quote beyond ASCII too. `[:alpha:]` knows ASCII only.
- `rg` takes the first alternative and not the longest one.
- With "whole word" grep passes over some empty matches; this module tells them. The caller sees it: begin and end are equal.
- `digit_escape`: the pattern has `\d` or `\D`. grep reads a plain `d`, `rg` and this module a digit.
- `backslash_in_set`: a backslash stands in brackets. grep and this module read it as plain, `rg` as an escape. Who plays grep or `rg` asks both flags.

## Tests

- `linematch_grep_test`: 236 cases with the answers of GNU grep 3.12 (`LC_ALL=C.UTF-8`, options `-ob`).
- `linematch_match_test`: which match, groups, counts, `from`, line feeds, flags, the number of signs in each name, the text in front.
- `linematch_refusal_test`: every refusal, strange patterns that are good, each limit and one above.
- `linematch_time_test`: counted steps of a nasty pattern, no step twice at one place, the text in front, one memory for many programs.
- `linematch_fuzz`: built patterns against a slow matcher that knows only sets of ends; raw bytes as a pattern.
