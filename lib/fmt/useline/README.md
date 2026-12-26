# lib/fmt/useline

The lines in which a device tells how its screens are used, read and written. Pure: no I/O, no allocation. A line has no place for a name, a typed text, a sum of money or anything else that stood on a screen (R11).

## Line form

ASCII, at most 512 bytes, without the line feed. One letter, then the version `1`, then the session, then the fields of the letter, one tab before each. Exactly that many fields. Only bytes 0x21 to 0x7E and tabs.

| Letter | Kind | Fields after letter, version, session |
|---|---|---|
| `b` | a visit begins | browser word, its main version 0 to 9999, platform word, width and height in tens 0 to 2000, brand word or `-` |
| `e` | a visit ends | length in seconds, 0 to 86400 |
| `s`, `u` | an element was seen; was used | order 1 to 1000000, screen, element or `-` |
| `g` | a ghost tap | order 1 to 1000000, kind 1 to 6, screen, element or `-` |
| `l` | a form was left half way | order 1 to 1000000, fields touched 0 to 255, screen, last element or `-` |
| `t` | a tap | press number 1 to 4294967295, four times in microseconds 0 to 600000000 or `-` (reacted, sent, answered, drawn), result 1 to 4, screen, element or `-` |

- Session: 16 lowercase hexadecimal digits; in `b e s u g l` the random number of the visit, in `t` that of the taps. They are two numbers and never the same one (R3).
- Screen and element: the FNV-1a 32-bit number of the identifier, 8 lowercase hexadecimal digits. Element `-`: the screen itself, or nothing was hit.
- A decimal number has no sign and no leading zero. `-` stands only where the table allows it: not known, or did not happen.
- Browser: `other chrome edge firefox safari samsung none`.
- Platform: `other android ios linux macos windows`.
- Brand: `other apple google huawei motorola nokia oneplus oppo samsung sony vivo xiaomi`. A device sends `other` for a brand that is not here. A word that is on no list refuses the line.
- Browser, platform, ghost tap kind, and tap result numbers match `lib/mod/measure/catalog`.
- A line has no time of day, no person, role or application: the gate knows the time of receipt, and the rest from the ticket.

## Rules

- **Names.** A device keeps and sends only the FNV-1a number of an identifier. `useline_list_read` reads the list of names of one build (`docs/measurements.md`), `useline_look` turns numbers into names. What is not on the list is `other` and is counted, so a name that a program built from data is neither sent nor stored. A listed element that is really called `other` cannot be told from it by its name, only by the count.
- **Two names with one number** in one scope (two screens, or two elements of one screen) make the list invalid, at the start of the program that reads it. The same element name in two screens is allowed.
- **Room.** A list holds at most 512 screens and 8,192 elements; more returns `USELINE_LIST_E_ROOM`.
- **A line is taken whole or not at all.** One field too many, a blank, a capital letter, a control byte or an unknown word refuse it and zero the output struct. `useline_write` appends all or nothing: on false the buffer is as it was.
- **Versions.** Each line carries the version of the form. A new word, a new kind or another border is a new version, unless every reader has it first.
- **`examples/`** is the common test of both sides: `good.txt` must be read and written byte for byte, each line of `refused.txt` (behind the word that says why) must be refused, `names.txt` is a list.
- A `useline_list` has 491,528 bytes; keep it as static data. Consent, the ticket, the sender and the time are not here.
