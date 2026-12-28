# `pageblocks/moment`: compare a person's rights between two moments

A pure helper package for `lib/view/pageblocks`. It decides whether a page must be planned anew when rights or time advance:

- `pageblocks_same_person` checks that `person`, `flags`, and `count` match, and that each right up to `MAY_RIGHTS_MAX` (16) has the same
  `area`, `level`, and `until_s` and did not cross its end time between `before_s` and `now_s`.
- Every condition is moved verbatim from `lib/view/pageblocks/src/pageblocks_moment.c` with no rewrite.
- Bounds on hostile input: the loop inspects at most `MAY_RIGHTS_MAX` (16) rights with no nested loops.

## Tests

| Test | What it holds |
|---|---|
| `pageblocks_moment_test` | right ending between moments, exactly at the second, clock of 0, different person/flags/count/area/level/end, right without an end, count 16 and 17 |
