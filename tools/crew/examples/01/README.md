# A pure library with a fuzz target: a small sum or rule without memory

`packcount` says how many packs a number of things needs. It returns false when a pack holds nothing, and then writes nothing.

**Use this form** for a calculation, a rule or a reader that needs no event and no clock. Numbers come in, an answer goes out.
Nothing is stored and nothing is allocated. A caller must be able to see "no answer", so the function returns a `bool`.

**The usual mistake:** `(things + each - 1) / each`. It is right for small numbers and wraps around for large ones.
`the_largest_number_does_not_wrap` turns red then. Divide first, then add.

The test holds the borders with values worked out by hand. `packcount_fuzz` takes any two numbers and checks the answer in another
way: one pack less is too few, and the last pack is not empty. A fuzz target that repeats the same formula finds nothing.

Copy from here: header, `src/`, `tests/`, `BUCK`.
