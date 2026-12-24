# lib/fmt/designform

One short form for analyses, designs, small tasks, lists of parts, lists of files and results. A person can read it and a
program can check it. Pure: no files, no memory of its own, no state.

- `designform_read` reads a text into a `designform` of the caller (about 103 KB, static memory). The lines keep pointing
  into the text, so the text must stay. A refusal says a fixed reason, the line and the column, both from 1; the column
  counts bytes. After a refusal the form is empty.
- `designform_write` writes the lines in the usual order, which is the order of the tables below. A form that was in this
  order comes out with the same bytes. Each line is checked before it is written; whether the lines fit together only
  reading says, so a program that fills a form itself reads its text once before it hands it on.
- `designform_hash` is the SHA-256 of the text as given.
- `designform_next` goes through the lines of one word, `designform_example_event` through the events behind an example,
  `designform_field` through `name:type` or `name=value`, `designform_listed` through the events after `gives`.
- `designform_rule_without_example` goes through the rules that no example belongs to. They are no refusal.

## The text

UTF-8, LF only, at most 65,536 bytes, one fact a line, one space between words, no blank line, no signs that show as
nothing. The first line is `form 1`, the second is `kind`; the others may come in any order, only the events of an example
stand directly behind it. **A word that this kind does not know is refused, never skipped.**

| Lines of every form | |
|---|---|
| `form 1`, `kind KIND` | analysis, design, card, tree, set, result |
| `name NAME`, `goal TEXT` | one each |

| Analysis | |
|---|---|
| `changes THING yes\|no\|unknown` | all five, each once: event, screen, rights, money, data |
| `seen outside yes\|no\|unknown` | will somebody outside notice it |
| `one person yes\|no\|unknown REASON` | can it be on for one person alone; `no` and `unknown` need the reason |
| `release STEP` | 0 to 16, the words of `relplan`, kept as text and not judged: what happens after the word of the person who asked |
| `folder PATH` | 0 to 32, the folders that the work will change; an analysis without one reserves nothing |

| Design | |
|---|---|
| `one person yes\|no\|unknown REASON` | as above |
| `in EVENT from NAME`, `out EVENT to NAME\|record` | 64 each; `record` means that nobody receives it (`other` is empty) |
| `on EVENT gives EVENT, EVENT` | 64 |
| `event NAME draft FIELD:TYPE ...` | 128, with 1 to 32 fields; the type is not judged |
| `keeps TEXT`, `limit TEXT` | 16 each |
| `child NAME` or `module FOLDER` | 32 children or one folder, never both |
| `outside TEXT` | 8, the foreign interface |
| `risk low\|high REASON` | one |
| `screen NAME`, `switch NAME`, `skeleton`, `folder PATH` | 32 screens, 32 folders, one of the others |

| Analysis, design and card | |
|---|---|
| `rule R1 TEXT` | 64 |
| `example X1 for R1` | 32, each with 1 to 16 events: one `when`, at least one `then` or `never` |
| `given`, `when`, `then EVENT FIELD=VALUE ...` | 1 to 32 fields; a value has no space |
| `never EVENT FIELD=VALUE ...` | an event that must not come; the fields may be left out |

| The other kinds | |
|---|---|
| Card | `where`, `done` (a command), `not`, `needs`, each with a text, 16 each |
| Tree, made by a program | `from HASH`, `one person`, and 1 to 64 parts: `part NAME HASH parent NAME\|none risk low\|high outside yes\|no screen yes\|no skeleton yes\|no goal TEXT`. The parent stands before its children, and only the first part has none |
| Set, made by a program | `file PATH HASH BYTES`, at most 512, a path at most 40 bytes and never out of the folder |
| Result | `from HASH`, `app NAME\|none`, `commit ID`, `tree ID`, and for each agreed rule `rule R1 checked TEST` or `rule R1 not checked REASON`. The name of the test begins with the number of the rule: `r1_` |

A name is words of small letters, digits and `_` with dots between them, at most 64 bytes; `none` and `record` are no names.
A folder has at most 128 bytes and never leads out of the repository; no two lines `folder` name the same one. Nobody looks
whether it is there.
A hash has 64 signs, an ID 40 or 64, `0` to `9` and `a` to `f`. Numbers go from 1 to 9999.
What has a word for "not known" or "none" must be said, and so must the risk of a design: a missing line is a refusal.

## One example of each kind

```
form 1
kind analysis
name door.once
goal A ticket lets one person in, once.
changes event yes
changes screen yes
changes rights no
changes money no
changes data unknown
seen outside no
one person no the list of tickets is shared by all doors
release step share 10% wait 1d
release step all
rule R1 A ticket goes in once.
example X1 for R1
given door.let_in ticket=7
when door.scan ticket=7
then door.refused ticket=7 why=already_in
never door.let_in
```

```
form 1
kind design
name door.entry
goal A ticket lets one person in, once.
one person yes
in door.scan from door
out door.let_in to door.list
out door.refused to record
on door.scan gives door.let_in, door.refused
event door.let_in draft ticket:u64
event door.refused draft ticket:u64 why:u8
keeps 4096 tickets
limit 5 ms
module systems/door/entry
outside the language of the scanner
risk high two doors can scan the same ticket at once
screen door.list
switch door.once
skeleton
folder systems/door/entry
rule R1 A ticket goes in once.
rule R2 An unknown ticket is refused.
example X1 for R1
given door.let_in ticket=7
when door.scan ticket=7
then door.refused ticket=7 why=already_in
never door.let_in ticket=7
```

```
form 1
kind card
name door.sound
goal The door makes a sound when a ticket is refused.
rule R1 A refused ticket makes one sound.
example X1 for R1
when door.refused ticket=7
then door.sound long=1
where systems/door/entry
done buck2 test //systems/door/entry/...
not Other sounds.
needs The sound file.
```

```
form 1
kind tree
name door
goal People get in with a ticket.
from 3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c3f1c
one person no the list of tickets is shared by all doors
part door a07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07e parent none risk low outside no screen no skeleton no goal People get in with a ticket.
part door.entry 51d251d251d251d251d251d251d251d251d251d251d251d251d251d251d251d2 parent door risk high outside yes screen yes skeleton yes goal A ticket lets one person in, once.
```

```
form 1
kind set
name door.pages
goal The drawn pages of the door.
file list/phone-dark.png a07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07ea07e 48211
file list/phone-light.png c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8c9b8 47903
```

```
form 1
kind result
name door.entry
goal A ticket lets one person in, once.
from 51d251d251d251d251d251d251d251d251d251d251d251d251d251d251d251d2
app door
commit 4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d4b1d
tree 9e029e029e029e029e029e029e029e029e029e02
rule R1 checked r1_a_ticket_goes_in_once
rule R2 not checked the list of known tickets comes later
```

An analysis that names two folders:

```
form 1
kind analysis
name door.light
goal The door shows a green light when a ticket goes in.
changes event no
changes screen yes
changes rights no
changes money no
changes data no
seen outside no
one person yes
folder systems/door/entry
folder systems/door/list
rule R1 A ticket that goes in shows a green light.
example X1 for R1
when door.let_in ticket=7
then door.light green=1
```

`tests/designform_kind_test.c` reads these seven examples from this file.
