# textfind: case-folded substring search over Latin and Cyrillic UTF-8 text

A pure library: no writable data, no I/O, no allocation, no other module called. It finds every place where a needle
occurs in a pool of text, ignoring the case of Latin and Cyrillic letters. The know-how base (R-9) searches its text
pool with it; anything else that needs the same matching may use it. The contract is the feature plan of 2026-12-14,
task F530; this file records what was decided where the plan is silent.

## Functions

| Function | Result |
|---|---|
| `textfind_fold(text, out, cap, written)` | true, `out` holds the folded text and `*written` its length (always `text.len`); false and nothing written when `out` or `written` is NULL, `text.len > cap`, the text is longer than the pool limit, or the text is not valid UTF-8 |
| `textfind_all(pool, needle, offsets, cap)` | the number of hits, at most `cap`; `offsets[0 .. hits-1]` are the byte offsets of the hits in the original pool, rising |
| `textfind_contains(hay, needle)` | true when `textfind_all` finds at least one hit |

`textfind_all` gives 0 and writes nothing when `offsets` is NULL, `cap` is 0 or above the offsets limit, the needle is
empty or longer than the needle limit, the pool is longer than the pool limit, a non-empty text has a NULL pointer, or
either text is not valid UTF-8. So an empty needle is found nowhere (unlike `core_str_find`). Hits may overlap:
`aa` is found three times in `aaaa`. When there are more than `cap` hits, the first `cap` are returned.

The plan wrote the first two functions with six and five parameters. The house limit is four, so the texts are passed
as `core_str_t` views; names, order and meaning are otherwise the plan's. `out` must not overlap `text`.

## Folding

| Input | Folded |
|---|---|
| `A`–`Z` | `a`–`z` |
| U+0400–U+040F (Ѐ, Ё, Ђ … Џ) | U+0450–U+045F |
| U+0410–U+042F (А … Я) | U+0430–U+044F |
| everything else | unchanged |

This is byte-exact with `fold_at` in `systems/money/pos/items/src/items_text.c` for every valid UTF-8 input, which the
differential test proves. The plan named only Ё of the U+0400 row; the pos code folds the whole row (Ї, Ў, Є, Ђ and the
rest, so Ukrainian and Serbian letters match too), and byte-exactness with pos was the stronger requirement. Folding
never changes a character's length, so offsets in folded text are offsets in the original.

Valid UTF-8 is the strict form: no overlong forms, no surrogates, nothing above U+10FFFF, no truncated sequence. A NUL
byte is an ordinary character.

## Limits

| Limit | Value |
|---|---|
| `TEXTFIND_POOL_MAX` | 4,194,304 bytes |
| `TEXTFIND_NEEDLE_MAX` | 256 bytes |
| `TEXTFIND_OFFSETS_MAX` | 4,096 offsets per call |

## Search

Knuth–Morris–Pratt over the folded bytes, folding each byte where it is read (a byte's fold depends only on its
neighbours in valid UTF-8). The time is linear in the pool plus the needle, so a hostile pool cannot make a search
quadratic. The only state is a 256-byte prefix table on the stack, under the 512-byte frame limit. Since folded text is
valid UTF-8 with the same character boundaries and the needle is valid UTF-8, a hit always starts and ends on a
character boundary.

## Tests

| Target | What it proves |
|---|---|
| `textfind_fold_test` | Latin, Cyrillic, Ё and the U+0400 row, other characters untouched, strict UTF-8 refusals and boundary characters, missing pointers, room, the pool limit ±1 |
| `textfind_all_test` | case-blind hits at byte offsets, overlap, a needle at the end, refusals, the cap, and the three limits ±1 by value |
| `textfind_differential_test` | `textfind_contains` equals `items_fold_contains`, and equal folds equal `items_fold_equal`, for every ordered pair of the 2,954 strings of one to three characters over a 14-character alphabet (Latin, punctuation, Cyrillic capitals and small letters, Ё, Ї, É) |
| `textfind_fuzz` | raw bytes cut into a needle, a pool and a cap; fold and search checked against a slow code-point model with its own UTF-8 decoder, and against `items_fold_contains` for pools of at most 56 bytes |

Repeatable fuzz run: `setarch -R <textfind_fuzz__bin> -seed=1 -runs=200000 -reload=0` (passes; the CI run is the
`textfind_fuzz` target on `toolchains//:linux_fuzz`).

The differential test and the fuzz target depend on `//systems/money/pos/items` as a reference only; the library does
not. pos keeps its own copy of the folding for now.
