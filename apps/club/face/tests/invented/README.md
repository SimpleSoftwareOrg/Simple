# apps/club/face/tests/invented

The one invented club that the tests of the pages share: types, people, words and one file for each family.
Every value in it is invented.

## Layout

- `invented.h`: the types, the clock and the functions.
- `invented_people.c`: six people and six more askers for the door tests, their rights (areas of the people catalog), and the names of their tokens in
  the key fixture (`tools/e2e/keys`).
  The removed person shows the same name as the bar person, so that a page which tells people apart by name is noticed.
- `invented_words.c`: short, long (Bulgarian), hostile and empty words; days counted from the day that `lib/view/words` shows
  for a moment (it changes at 07:00).
- `invented_hostile.c`: the twenty-one hostile texts, numbered 1 to 21.
- `invented_families.c`: the list of families, closed by NULL.
- `BUCK`, `FAMILY_SOURCES`: the family files.

`INVENTED_NOW_S` is Friday 15 January 2027, 22:30 venue time.

## A new family

1. Write `invented_<name>.c` with one `const invented_family invented_family_<name>`. The names are `calendar`, `shifts`,
   `menu`, `recipes`, `knowhow`, `supply`, `money`, `office`, `guests`, `cases`, `posting`.
2. Add `"invented_<name>.c"` to `FAMILY_SOURCES` in `BUCK`.
3. Add the family to `invented_families[]` in `invented_families.c`.

`invented_names_test` reads `FAMILY_SOURCES` from the build file. It is red for a name that is not allowed, and when the
list does not agree with `invented_families[]`. A file that no list names is not built, and the test cannot see it.
