# outside.icash text helper

`icash_text` holds the pure text readers of the iCash connector's answers: money texts with up to six fraction digits
rounded half away from zero to cents, or to hundred-thousandths for a quantity or a unit price, plain unsigned 32-bit
numbers, comma-separated parts, and cutting or copying a text on a character boundary. It holds no state, no fold and no
module rule: a helper of the `icash` subsystem (ruling BU1), used by `icash_doc` and the iCash parsers. The message
classes and the refusal reason are in `icash_doc`, each parser has its own clamp.

It came out of `icash_parse_menu` in P749, when the module's wakes would have taken it over the 2,000-line package limit
(as `d1_text` in P747 and `viva_text`); the code and its named tests moved with the `icash_text_` prefix, the digit
reader by lookup instead of char arithmetic and the number readers without narrowing casts.

| File | Content |
|---|---|
| `icash_text.h` | the readers |
| `src/icash_text.c` | cents, units, digits, parts, cutting and cut copies |
| `tests/icash_text_test.c` | the named cases (rounding, refused money texts, digits, cuts, parts, copies) |
