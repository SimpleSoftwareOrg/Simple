# lib/fmt/reldecl

A new version brings a short text that says which fields may differ from the old version, and by how much. So a machine can
tell a wanted change from a mistake. What the text does not name may not differ; an empty declaration allows nothing.

Pure: no files, no memory of its own, no state. The rows point into the text, so the text must stay.

```
reldecl 1
change fee.charged fee where country=250 from +0.40% to +0.55% of price
change fee.charged text any
new fee.waived
unread fee.waived
time 4x
person no the total is shared by all
place orders.list
says Search orders by place
figure payment.failed share worse up alarm 2%
end
```

- `reldecl_read` reads a text into a `reldecl` of the caller (about 12 KB, static memory). A refusal says a reason, the line
  from 1 and the word, which is empty when there is none to show. After a refusal there are no rows. Reading does not know
  the catalogs.
- `reldecl_check` compares the names of a declaration that was read with a list of the caller: one row for each kind and
  field, and a row with an empty field for a kind without fields. It stops at the first unknown name, with its line.
- `reldecl_write` writes the rows in their order. It reads back what it wrote, so nothing that reading refuses is written;
  then the buffer stays as it was.
- `reldecl_next` goes through the rows of one word. `reldecl_times`, `reldecl_anys` and `reldecl_person_no` answer the
  three questions of a release.

## The rows

At most 8,192 bytes and 64 rows, UTF-8, LF only, one space between words, no empty line, nothing behind `end`.

| Row | Rows | |
|---|---|---|
| `change KIND FIELD ... any` | 64 | this text may differ in any way; `reldecl_anys` counts these rows for the person who reads a release |
| `change KIND FIELD ... from LOW to HIGH` | 64 | this number may differ by so much |
| `change KIND FIELD ... from LOW% to HIGH% of FIELD` | 64 | the same as a share of another field |
| `new KIND` | 64 | the new version may emit this kind |
| `unread KIND` | 64 | the old version cannot read this kind, and that is accepted |
| `time Nx` | 1 | how much slower it may be, 1 to 16; 4 without the row |
| `person no REASON` | 1 | the change cannot be on for one person alone; 1 to 120 bytes. Without the row it can |
| `place NAME` | 4 | where a person sees what is new |
| `says TEXT` | 1 | one sentence about it, 1 to 80 bytes |
| `figure NAME count\|share\|ms worse up\|down alarm VALUE` | 8 | a live figure, which way is worse, and from which height it is an alarm; the name has at most 32 bytes |

`place`, `says` and `figure` change nothing in the comparison. In place of `...` stand 0 to 3 conditions, each with its own
word: `where country=250 where day=3`. A name is words of small letters, digits and `_` with dots between them, each begins
with a letter, at most 47 bytes. A field has no dot. A name stands only once in the rows `new`, and so in `unread`, `place`
and `figure`. Two rows `change` may name the same field; which one holds, the comparison decides.

**The range is the difference, new minus old, and both ends always have a sign.** A number is whole. A share is a whole
percent or has exactly two decimals, at most 10,000%, and is kept in parts of 10,000: `+0.40%` is 40. An alarm has no sign
and as a share at most 100%. `+1.00%` is written as `+1%`, `-0` as `+0`.

The fields of `where` and `of` are looked up in the same event first. Only when they are not there, the kinds that can begin
a step (`input`) are asked; one of them that has the field as a number is enough. `any` is for texts only.

Not here: the comparison, and who writes the declaration.
