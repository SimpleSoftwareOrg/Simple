# lib/ds/guardfiles

Some files say what is allowed: exceptions, limits, required tests. `guardfiles_judge` says whether a change makes them
looser, stricter or neither. Pure: bytes go in, an answer per changed path and the worst of them come out. The caller owns
the memory (one `guardfiles_space`, about 2.7 MB) and reads the files. The space needs no setting up.

**In:** the path and the bytes of the list of protected files, and the changed paths, each with the bytes before and after.
A deleted file has no `after`, a new one no `before`. A renamed file is two changes. When the list itself is among the
changes, its bytes from *before* the change count, whatever the caller gave as the list. The list is always protected
(`lines_shut`), without a line for itself; lines that cover it judge it too.

| Answer, from best to worst | Asks for (`guardfiles_asks`) |
|---|---|
| not protected | nobody |
| equal, stricter | two readers |
| looser, not known | the owner |
| judge | `judgechange`: such a change must stand alone |

## The list

One line per file or folder: path, tab, how to compare, then options with a blank or a tab between them. A path covers the
file or all that lies below the folder. **When several lines cover a file, each judges it and the worst answer counts.**

| How | What it means | Looser |
|---|---|---|
| `lines_open` | every line lets something through | a line more, a higher number |
| `lines_shut` | every line asks for something | a line less, a new line with a word that `looser` names |
| `numbers_max`, `numbers_min` | `name = number` | over, under the old number. A name that is gone or new: not known |
| `toml_lists` | lists of texts, a direction for each key | `open`: an entry more, `shut`: an entry less |
| `judge` | belongs to the judge itself | always `judge`, also when deleted |
| `sealed` | nobody can compare it | `not known`, also when equal; looser when deleted |
| `watched` | a second reader looks at it | deleted is looser; what is no text up to 1 MiB with a line end as its last byte, before or after, is not known; every other change is `stricter`, whatever it says |

- **`numbers=1,2`** (`lines_open`): these columns are numbers, columns stand between tabs, the first is 1. Without it, a whole
  number at the end of the line is one, after a blank, a tab or `=`. Lines that differ only in numbers are the same line.
  When several are the same line, the highest is compared with the highest, and so on.
- **`words=6`** (`lines_open`, `lines_shut`): this column is for people and counts for nothing.
- **`looser=4:removed,trial`** (`lines_shut`): a new line with one of these words in this column takes something away, so it
  is looser; a new line without this column is not known. One column, 1 to 8 words with a comma between them, none twice,
  no `:` in a word, not the column of `words`. The whole column is compared, letter for letter: `Trial`, or `trial` with a
  blank after it, is another word.
- **Directions**: `limits.checked=shut` for a key in its table, `application.*=free` for a whole table (not for tables below
  it), `name=open` for a key before the first table. The key wins over its table. `free` counts for nothing.

```
tools/scopes.toml	toml_lists limits.checked=shut limits.exempt=open application.*=free
tools/found.tsv	lines_open numbers=1,2
tools/checks.tsv	lines_shut looser=4:removed,trial
```

`watched` compares nothing: it is for files where a change is everyday work and one reader is too few, such as single tests. A line `sealed`
that becomes `watched` is a line less in the list, and that asks the owner. A program built before this word cannot read a list that has it
and then asks the owner for every change: the first such line comes only when all programs that read the list know the word.

Order, empty lines and comment lines do not matter. A comment line begins with `#` in its first column; in a TOML file a
comment may stand anywhere. A file that is new is compared with an empty one. A deleted file is looser.

## Not known

Never `equal`, also when both versions are the same bytes:

- a file that is not text: no line end at the end, a control character (also `\r`), bad UTF-8, a letter that shows as nothing;
- over 1 MiB, 65,536 lines or entries (keys count too), 1,023 tables, or 256 bytes in the name of a key or table;
- a number over 2^64 - 1, a named column that is no number, a limit, a key or a plain table that stands twice;
- TOML beyond plain keys: quoted or dotted keys, texts with three quotes, blanks in a table's brackets, a table below one in
  double brackets;
- a changed path with an empty part, `.` or `..`.

Not known only when it changed: a key without a direction, a value that is not a list of texts (compared byte for byte), and
a new line without the column of `looser`.
Tables in double brackets are compared by their place, so there the order counts.

A list that is missing, has over 256 lines (comments not counted) or one line that cannot be read makes every answer
`not known`. So does a list that this change creates: there was none before, and the owner agrees to the first one.

What it cannot see: what a program does with the file. A key whose list is gone counts as an empty list. A mode or a link that
changed shows no difference in the bytes, and a `judge` line hides the answers of the other lines for the same file. With a
direction for a whole table (`t.*`), a change from `[t]` to `[[t]]` with the same entries is equal, although a program may
see another shape.

`tests/guardfiles_real_test.c` works on copies of two files of this repository: `tools/evscopes.toml`, and every 90th line of
`tools/debt/baseline.tsv`. `tests/guardfiles_fuzz.c` feeds two versions of a file: what is stricter one way is looser the
other way, equal is the same both ways, and lines in reverse order are equal. Not known is the same both ways too, but not
with `looser`: a new line without the column is not known, the same line taken away is looser. With `looser` the answer is
never better than without it.
