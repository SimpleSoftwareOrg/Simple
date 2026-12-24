# lib/fmt/landquestion

What has to be proven before a landing, as one short text with one digest. Pure: no I/O, no allocation, no writable static data.

**It is not an order for a build.** The order is `lib/fmt/buildask`; it carries the digest of this text as `asker` and gives it back. The key of
an order changes with its time limit, its kind or its part, the digest here does not. So a second try is seen as the same question (R3), and a
landed commit can name it for ever.

## The text

Ten lines in this order, each ends with a line break, nothing follows. One space stands between a word and a value.

| Line | Field | Content |
|---|---|---|
| `landing question 1` | | the form |
| `use WORD` | `use` | `latest` or `good`: the line that shall move; `one`: neither, one thing is looked at by itself |
| `tree NAME` | `tree` | the tree to be proven |
| `ahead NAME` | `tree_ahead` | the tree it shall follow |
| `targets N DIGEST` | `target_count`, `targets` | the targets that must be green |
| `checks N` | `required_checks_ahead` | how many checks are required |
| `gone N DIGEST` | `gone_count`, `gone` | the targets that the tree ahead has and this one has not |
| `rules DIGEST` | `rules_ahead` | the rules |
| `tools DIGEST DIGEST` | `image_ahead`, `program_ahead` | the image, then the build program |
| `judge DIGEST` | `judge` | the gate |

- **A tree** is its kind, a colon and its name. The only kind today is `git:` with 40 hex digits. Another kind is one more row in
  `landquestion_tree_kinds`; the form stays.
- **A digest** is 64 hex digits. Hex digits are small. A number has no sign and no zero in front.
- **The digest of a list of targets** is the caller's: the SHA-256 of the list as `buildask` writes it (names in the order of their bytes, each
  once, one space between them). Without a target the figure is 0 and the digest is zeros; one without the other is refused. No other digest may
  be zeros.
- The longest text has 622 bytes, so `LANDQUESTION_TEXT_BYTES` (1,024) is always enough.

The digest of the question is the SHA-256 of the text. Reading and writing set `digest`; it is no line of the text. Every value has one way to be
written, so equal questions have equal bytes.

## R1: where the caller gets the values

The fields that end in `_ahead` are read from the **tree ahead**, never from the change: the rules, the image, the build program and the number of
required checks. Else a change could make its own proof easier. This module sees only values and cannot check where they come from. `judge` names
the gate that gives the answer; the caller says which one.

The two figures about targets come from two lists: that of the tree and that of the tree ahead. Finding and comparing them is the caller's work
(an answer of the kind `required` in `buildask` gives a list). Whether a figure is large enough, such as 0 checks, is not judged here.

## Refusals

After a refused reading the whole record is zeros. After a refused writing the buffer has its old content, and `digest` is zeros. `tree` and
`tree_ahead` of a record that was read point into the text.

| `LANDQUESTION_` | When |
|---|---|
| `UNKNOWN_FORM` | the first line is not `landing question 1` with its line break |
| `LINE_MISSING` | a line is nowhere in the text |
| `LINE_TWICE` | a line with a word that was already there, also after the end |
| `WRONG_ORDER` | another line stands in this place, and the expected one comes later |
| `LINE_UNKNOWN` | a line in the middle begins with none of the words |
| `LINE_CUT` | the text stops within a line after the first; within the first it is `UNKNOWN_FORM` |
| `TEXT_AFTER_END` | something else follows the line `judge` |
| `NO_NUMBER`, `NO_USE`, `NO_TREE`, `NO_DIGEST` | a value is not what its line asks for |
| `COUNT_AND_DIGEST_DIFFER` | a figure of targets is 0 and its digest is not zeros, or the other way round |
| `NO_ROOM` | writing: the buffer is too small |
| `NO_HASH` | the hash library failed |

Reading names the first fault from the top. Zeros and figures that do not fit are looked at last, when all lines are right.

## Tests

| Test | Covers |
|---|---|
| `landquestion_form_test` | the fixed text, there and back, the longest text, a small buffer, what writing refuses |
| `landquestion_digest_test` | the fixed digest, each single field, a removed target |
| `landquestion_refusal_test` | each refusal of reading but `NO_HASH`, and the text cut at every length down to 0 |
| `landquestion_fuzz` | any bytes, changed bytes and mixed lines: what is accepted is written back byte for byte |
