# lib/fmt/checkreport

The one form in which every check answers: writer, reader and judge. A program that broke off, or that looked at something
else, has not checked anything, and that can be seen here. Pure: no files, no memory of its own, no state.

- `checkreport_write` appends a report to a buffer, in the order of the table below. It refuses what the reader refuses;
  then the buffer is as it was before.
- `checkreport_read` reads a text into a `checkreport` of the caller (about 40 KB, static memory). Words and texts keep
  pointing into the text, so the text must stay. A refusal says a fixed reason and the number of the line, from 1. After
  a refusal the report is empty, and judged it did not say.
- `checkreport_judge` says what the report means for the check and the input that were asked for.

## The text

UTF-8 but for the paths, one fact a line, one space between the parts, at most 262,144 bytes. The first line is `report 1`, the last is
`end`. The order of the lines between them has no meaning. A word that this version does not know is refused, never
skipped.

Control signs are refused outside of paths: U+0000 to U+001F, but for the line break that ends a line, and U+007F to U+009F. All other signs
pass, also those that show as nothing or turn the reading direction. Who shows a report has to look for them.

| Line | How often | Content |
|---|---|---|
| `report 1` | first | the form |
| `check NAME` | once | one word |
| `input HASH` | once | SHA-256 of what was checked, never all zeros |
| `tool VERSION` | once | a text |
| `expected N`, `covered N`, `finds N` | once each | 0 to 4294967295 |
| `protected nobody\|readers\|owner\|judge` | never or once | what `tools/guard` answered |
| `find PLACE RULE TEXT` | 64 | two words and a text |
| `example X1 passed\|failed\|not run` | 32 | each example once |
| `rule R1 checked TEST`, `rule R1 not checked REASON` | 64 | each rule once; a word, or a text |
| `file PATH HASH BYTES` | 512 | what the check made; `BYTES` is a whole u64 |
| `end HASH` | last | SHA-256 of all bytes before this line |

A hash has 64 signs, `0` to `9` and `a` to `f`. Numbers have no leading zero; those of examples and rules go from 1 to 9999.
A text holds more than spaces. No part has a limit of its own, only the whole text has one.

**Paths are not judged.** A path has at least one byte and no line break, nothing more. It may be long, stand twice, lead out of
the folder with `..`, hold control signs or bytes that are no UTF-8, and even spaces: its line is read from the right. So the
caller refuses a file and can name its line. It must do so before it opens or shows the path.

**`protected` is handed on, not judged.** Without the line `protected_by` is 0, "not said". That is not the same as `nobody`, and
the answer of the judge does not depend on it.

**A report must not contradict itself.** There are as many lines `find` as `finds` says, or 64 when it says more. An example
that failed is a find, so `finds` is not 0 then. Every example with a line is covered, so there are never more of them than
`covered` says. Otherwise the line of `finds` or `covered` is refused.

| Refused because of | Line that is named |
|---|---|
| no text, more than 262,144 bytes | 0 |
| a text that stops early | the unfinished line, or the one after the last |
| a missing line | `end` |
| text after `end` | the one after `end` |
| everything else | the line itself |

## The answer

| Answer | When, looked at in this order |
|---|---|
| did not say | not read; another check; another input |
| finds | `finds` is above 0, also when not everything was covered |
| did not say | nothing was expected; `covered` is not `expected` |
| passed | everything else |

`why` says which of the reasons it was. `not_run` and `not_checked` count the lines `example .. not run` and
`rule .. not checked`. Such a line counts as covered, so the two can stand beside "passed"; what follows from them the caller
decides. An example or a rule without a line is not covered. The judge cannot see that such a line is missing: the check says
it with `covered`.

## Example

```
report 1
check examples
input 3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c
tool designtests 4
expected 3
covered 3
finds 1
find door/entry.c:12 r2 an unknown ticket gets in
example X1 passed
example X2 failed
example X3 not run
rule R1 checked r1_a_ticket_goes_in_once
rule R2 not checked the list of known tickets comes later
file list/phone-dark.png a07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07e 48211
end HASH
```
