# apps/club/face/tests/invented

The one invented club that the tests of the pages share: types, people, words and one file for each family.
Every value in it is invented.

## Layout

- `invented.h`: the types, the clock and the functions.
- `invented_people.c`: six people and six more askers for the door tests, their rights, and the names of their tokens in
  the key fixture (`tools/e2e/keys`).
- `invented_words.c`: short, long (Bulgarian), hostile and empty words; days counted from the night of a moment.
- `invented_hostile.c`: the twenty hostile texts, numbered 1 to 20.
- `invented_families.c`: the list of families, closed by NULL.
- `families.bzl`: the names of the family files.

`INVENTED_NOW_S` is Friday 15 January 2027, 22:30 venue time.

## A new family

1. Write `invented_<name>.c` with one `const invented_family invented_family_<name>`. The names are `calendar`, `shifts`,
   `menu`, `recipes`, `knowhow`, `supply`, `money`, `office`, `guests`, `cases`, `posting`.
2. Add `"<name>"` to `FAMILIES` in `families.bzl`.
3. Add the family to `invented_families[]` in `invented_families.c`.

A file that `families.bzl` does not name, and a name without a file, stop the build of this folder. A name that is not
allowed, or a list that does not agree with `invented_families[]`, turns `invented_names_test` red.
