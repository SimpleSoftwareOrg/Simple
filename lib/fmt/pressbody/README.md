# pressbody

Pure parser for the JSON body of `POST /press`.
No allocation, no I/O, no dependencies beyond standard C17 headers.

## Forms

Exactly one JSON object with each name once, no other name, fields in any order, no escape sequences, no nesting and no trailing data:

- `{"tap":A,"thing":B,"seen":C,"number":N}`: `A` is 1 to 48 bytes of `a-z 0-9 _ .`; `B` and `C` are 0 to 64 bytes of `A-Z a-z 0-9 - _ : .`; `N` is 32 lowercase hex digits (`0-9 a-f`), not all zero, decoded to 16 bytes.
- `{"yes":N}`, `{"no":N}`, `{"next":N}`: same rule for `N`.

Empty input, numbers, booleans, `null`, arrays, nested objects, escape sequences in keys or values, doubled names, missing or extra names, uppercase hex and second documents are refused.

## Cost

`pressbody_parse` performs a single forward pass with a cursor that never moves backward and accepts at most four members.
Whitespace skipping advances strictly forward, each quoted scan stops at the next quote or backslash, and every member value is bounded (48, 64 or 32 bytes).
