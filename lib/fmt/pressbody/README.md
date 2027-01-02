# pressbody

Pure parser for the JSON body of `POST /press`.
No allocation, no I/O, no dependencies beyond standard C17 headers.

## Forms

Exactly one JSON object with each name once, no other name, members in any order, no trailing data, and outside `fields` no escape sequences and no nesting:

- `{"tap":A,"thing":B,"seen":C,"number":N}`: `A` is 1 to 48 bytes of `a-z 0-9 _ .`; `B` and `C` are 0 to 64 bytes of `A-Z a-z 0-9 - _ : .`; `N` is 32 lowercase hex digits (`0-9 a-f`), not all zero, decoded to 16 bytes.
- `{"tap":A,"fields":F,"number":N}`: a filled form. `F` is one JSON object of at most 16,384 bytes, nested at most four deep (e.g. a list of row objects holding a choice list); its bytes are kept as they came. Only its end is found here: whether it is sound JSON, and which fields may stand in it, is decided by `lib/view/pressfields`.
- `{"yes":N}`, `{"no":N}`, `{"next":N}`: same rule for `N`.

Beside any of these forms one `"who":W` may stand, `W` exactly 16 lowercase hex digits, decoded to 8 bytes (`has_who` is then 1).
It is never a form on its own.
The parser only reads it: what it is compared with is the business of the caller, and it never says who somebody is.

Empty input, numbers, booleans, `null`, and outside `fields` arrays, nested objects and escape sequences in keys or values, doubled names, missing or extra names, uppercase hex and second documents are refused.

## Cost

`pressbody_parse` performs a single forward pass with a cursor that never moves backward and accepts at most five members.
Whitespace skipping advances strictly forward, each quoted scan stops at the next quote or backslash, and every member value is bounded (48, 64, 32, 16 or 800 bytes).
