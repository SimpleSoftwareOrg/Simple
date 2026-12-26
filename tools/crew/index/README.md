# tools/crew/index

Prints which modules exist and what each does, for the brief of an agent, in at most 8 KiB.

```
python3 -I -B tools/crew/index/crew_index.py ROOT FOLDER...
python3 -I -B tools/crew/index/crew_index.py --missing ROOT
```

`ROOT` is a checkout, each `FOLDER` a folder of the task, named from the root. It need not exist yet. `--missing` lists the modules
whose README has no first sentence that can be used.

| Exit | Meaning |
|---|---|
| 0 | printed |
| 1 | wrong call; nothing on standard output |
| 2 | `ROOT` has none of `lib`, `systems`, `apps`, `tools`; nothing on standard output |

## The map

A folder with a `BUCK` or a `README.md` is a module. One line for each: its path, and the first sentence of its README, cut at a
word to 56 bytes. A module without a sentence stands there with its path alone. The order:

1. at most 3,072 bytes: the modules of the task, then what they use, then what uses them
2. the rest of `lib`, with the tiers of the task first
3. at most 1,536 bytes: the other systems, one line each

The systems get their room before `lib`, because `lib` alone would fill the text. No module stands there twice. When not all fits,
the last line says how many are left out and where to look. The same checkout and folders give the same bytes.

- What counts as used is what the build file names, tests included.
- `apps` and the other `tools` appear only as neighbours of the task. The last line counts them only when they are such neighbours
  and did not fit.
- A sentence ends at a `.`, `!` or `?` with a space and no small letter behind it. One of less than four words does not count, and
  neither does a README that begins with a table, a list or code.
- Links, hidden folders, `src` and `tests` are not entered.

For another repository change the table on top of the program.

## Tests

The Python tests of `tools/lake` and this one run by hand and in the shared checkout, not in the checks of a pull request:
`python3 -I -B tools/crew/index/tests/test_crew_index.py`
