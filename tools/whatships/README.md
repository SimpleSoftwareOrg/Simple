# tools/whatships

Which programs does a change alter, and which systems inside them? It compares two commits and decides nothing.

```
python3 -I -B tools/whatships/whatships.py [--memory] [--work FOLDER] BASE HEAD
```

`whatships.py` lays both commits after each other into one folder, builds the programs of `tools/appbuild/apps.txt` and their
libraries in release, and writes a list of digests for each commit. The program `whatships-compare` reads both lists and prints.
The second build is short, because what Buck2 made for the first one stays. Without `--program`, `whatships-compare` is built in the
same work folder from `HEAD`. Pass `--program` when `HEAD` does not contain `tools/whatships`. The repository is only read.

## The output

| Row | Meaning |
|---|---|
| `app=demo program=changed systems=tally` | for people. `program` is `same`, `changed`, `new` or `gone`; `systems` is `-` when there is none |
| `nothing will be restarted` | after an app whose program is the same, byte for byte |
| `ship 1 APP PROGRAM SYSTEMS BEFORE AFTER FOLDERS` | for machines: both digests (`-`: no such program), the number of changed folders |
| `folder APP FOLDER marks=WORDS handlers=changed` | the facts for `lib/ds/relclass`, one row for each folder with another file or another archive |
| `memory APP before=N after=N limit=N too_much=N` | with `--memory`, in bytes; `limit=-` when the app has none in the table |

- **A system counts as changed** when a library of its folder, or one that it uses, has another archive. A change in the code of
  `lib/rt` names all systems that use it. A library that makes no archive (only headers) counts by its files.
- **A folder counts as changed** when a file in it is another one, also when the archive stays the same: a constant in a header can
  change only the libraries that use it. Tests, `*.md` files and folders below with their own `BUCK` do not count.
- **Folders are listed for a program that is the same, too**: a comment is such a case. Its marks then count in `relclass`.
- **Handlers.** The bytes of an archive do not show which handler changed. So each changed module folder counts as one with changed
  handlers, and the facts say that they are not known. Whoever has a rehearsal fills that in, and also the kinds, the check and the switch.
- **Memory** is the sum of all writable parts of the program as they are in memory, zeros included. A program has more than one.

## The tables: `src/whatships_tables.c`

`whatships_mark_table` gives a folder its marks. A path with `/` at its end covers all folders below; the longest path counts.
A folder without a row is `not-known`, and that is class D in `relclass`: a new folder needs its row.
`whatships_limit_table` has the memory limit of each app in bytes; 0 is not known, and then nothing is too much.

## Exit codes

0: printed. 1: wrong call of `whatships-compare`. 2: wrong call of `whatships.py`, or a list that is refused (its line is named).
3: a commit, a build or a query failed. 5: an app needs too much memory; all apps are printed.
6: the output cannot be written, or is too large.

## Limits

8 apps, 16,384 rows of parts, 16 systems and 64 writable parts in an app, 512 changed folders, 2 MiB of output. More is refused;
more folders are a list that is not whole, and class D. Another compiler or other flags list
every folder whose archive comes out different. A change of only the linker or of a library of the gate changes programs without a
changed folder, and that is class D too.

## Tests

`whatships_read_test`, `whatships_change_test`, `whatships_facts_test`, `whatships_fuzz`; `tests/test_whatships.py` by hand, with an
invented repository and a stand-in for Buck2.
