# lib/ds/shtext

The text tools behind a pipe (`sed`, `sort`, `uniq`, `cut`, `tr`, `tac`, `rev`, and `paste -s`), answered from memory without a process.
Pure: no I/O, no allocation, no writable static data.

| Answer | Meaning |
|---|---|
| `SHTEXT_DONE` | finished; `exit_code` is 0 |
| `SHTEXT_MORE` | budget used up; call `shtext_turn` again |
| `SHTEXT_FULL` | output or errors full; empty it and call again |
| `SHTEXT_NOT_OURS` | throw away all output of this call (also earlier `SHTEXT_FILE` results) and run the real program |
| `SHTEXT_FILE` | `sed -i` only: output since the last `SHTEXT_FILE` is the new text of `memory->files[run->file].path`; `run->counts` holds the counts |

| Word | Options |
|---|---|
| `sed` | `-n`, `-E`, `-r` (as `-E`), `-i` (last letter in its word), `-e` |
| `sort` | `-n`, `-r`, `-u`, `-h`, `-k F[nrh][,L[nrh]]`, `-t C` |
| `uniq` | `-c`, `-d`, `-u` (at most one operand) |
| `cut` | `-b`, `-c`, `-f` (exactly one, once), `-d C` (with `-f` only) |
| `tr` | `-c`, `-d`, `-s` (ranges, classes, octal escapes up to 377, `\\`, `\n`, `\t`, `\r`) |
| `tac` | none |
| `rev` | none |
| `paste` | `-s` (required), `-d C` (one byte, `\n`, `\t`, or `\\`) |

## `sed`

- Commands: `s///` (delimiters `/,#@:!%~;=_|`, flags `g`, `p`, `i`, `I`, and a number from 1), `p`, `d`, `q` (single address only), `=`, `a`, `i`, `c`.
- Addresses: line number from 1, `$`, `/x/`, `/x/I`, ranges, `+N` as second address, and `!`.
- With `-i`, `run->counts` counts `replaced`, `deleted`, and `added` lines (deletions and lines cut off by `q` are counted as `deleted`;
  a line feed added by `q` counts as `replaced`). After each `SHTEXT_FILE`, `sed -i` writes one line to `errors`:
  `sed: PATH: N lines changed (R replaced, D deleted, A added)` (`1 line changed` for 1). The real `sed -i` is silent.

## Languages and notes

`sed` and `rev` work in `C.UTF-8`; all other words work on bytes (`C`).
With `I` in `sed`, the Kelvin sign and the long s do not count as `k` and `s`.
`sort -k` accepts whole fields only (no `.C`, no `b`).

## What is not ours

- Missing files, folders, links, other repositories, `..`, duplicate files with `-i`, `-` twice or with `-i`, unknown options, and `--word`.
- Other `sed` commands (`y`, `{`, `}`, `#`, `N`, `h`, `G`, `n`, `D`, `b`, `t`, `w`), `q5`, `0,/x/`, `1~2`, `\,x,`, bare line feeds in replacements,
  a second `\` directly behind `a\`, `i\`, or `c\`, blanks followed by a line feed behind `\`, stray `)` or `{` under `-E`,
  chained BRE quantifiers, empty patterns, `\n` in patterns, `\d`/`\D`, and `\|` when the delimiter is `|`.
- Backslashes inside sets, except `\t` and the escaped delimiter (`[^\/]`). GNU sed keeps that backslash as a member of the set, so such a
  pattern is not ours on a line with a backslash, behind a `-` (`[+-\/]`), or with the delimiters `:` and `=`.
- `\B`, and `^ $ \b \< \>` with a quantifier or inside a group with one: `(^| )+x`.
- A new text with `\1` to `\9`, where GNU sed fills the groups in its own way:
  the group is repeated more than once (`(a)+`); any group has a branch that can match the empty text (`(|a)`, `(a|b*)`, `(a{0}|a)`);
  `^ $ \b \<` stands in a branch of an "or", in a group or outside (`(a)$|b`, `(^| )a`);
  or `\b` or `\<` has other signs both before and behind it, also a bracket of a group (`(.*)\b(.*)`, `(a\b)`). `^(a|b)$` and `\b(a|b)\b` are ours.
- A pattern with both a group and `\>` (`(a).{,2}\>`), whatever the new text is, also as an address: what GNU sed finds there can depend on
  the lines before. `\<a\>` is ours.
- Spaces with a line feed, invalid UTF-8, or non-ASCII bytes with `\w \W \b \< \> \s \S [:` in `sed`; empty-match step over non-ASCII.
- `cut -c` with non-ASCII bytes; `cut -d` with a line feed; `paste -s -d` ending in an unescaped `\`; `rev` without a trailing line feed;
  `tr` classes in the second set except `[:lower:]`/`[:upper:]` pairs without `-c`, and `tr -c` translating a class in set 1 to more than one distinct byte.
- NUL bytes as `sed` script delimiters, escapes, or skipped command separators.
- Work over 33,554,432 byte-steps or matcher visits in one `sed` pattern check or `s` command.

## Limits and memory

16 MiB input, 1,000,000 lines in `sort`, 1 MiB space line, 65,536-byte script/texts, 32 commands, 16 patterns, 8 sort keys, 32 cut spans,
512 files, 4,096 words. Caller holds `shtext_memory` (about 35 MB), `linematch_memory` (about 385 KB), and `shtext_run` (about 2 KB).

## Tests

- `tests/shtext_golden_test.c`: 235 command lines against GNU sed 4.9 and coreutils 9.7, whole and in tiny pieces, plus `sort -n` equal-key tie-break.
- `tests/shtext_change_test.c`: `sed -i` counts, error lines, `q`, multiple files, range reset per file, and late refusal.
- `tests/shtext_refusal_test.c`: unknown options, unsupported commands, ambiguous inputs, invalid small-word forms, disallowed paths,
  unsure groups, `\>` with a group, repeated edges, and escaped delimiters inside sets.
- `tests/shtext_turn_test.c`: turn budget, `SHTEXT_FULL` buffering, 20,000-line `sort`, and UTF-8 `rev`.
- `tests/shtext_limit_test.c`: 16 MiB input, 1,000,000-line `sort`, 1 MiB space, 1,000,000 finds in one line, and heavy-line refusal.
- `tests/shtext_fuzz.c`: generated `sed` programs against a plain model, plus random commands run whole against small budgets and rooms.
