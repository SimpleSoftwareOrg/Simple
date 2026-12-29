# screenbook

Pure event-sourced module that keeps documents by kind and name: a try, what stands for everybody, the versions before it, a step back and
the history. It does not know what a document says; the caller checks the text (`lib/view/screendoc`) before the event is written.

## The three events (`catalog/`, permanent)

| Kind | When | What it carries |
|---|---|---|
| `screenbook.tried` | a checked text is stored to be looked at | kind, name, reason, text, `number`, `made_from`, `standard` |
| `screenbook.kept` | a text stands for everybody from now on | the same, and `seen` and `how` (a try, or an earlier one again) |
| `screenbook.dropped` | a try is thrown away, or a kept text is taken away so that the one in the program stands again | kind, name, `number`, `what` |

Why they are so:

- **`number` names a text, not a change.** One counter for the whole store gives it with the try. Keeping does not give a new one, so the address
  of a try, the answer of the tool, the history and "go back to 12" all speak of the same thing. 0 is always the text in the program.
- **`seen` is the number that stood when the person decided.** The fold refuses a `kept` whose `seen` is not what stands, so two people who
  change the same document cannot lose each other's work, however the events come in. Refused ones are counted (`refused`).
- **`kept` carries the whole text again.** A try may have left the room long before; what stands never depends on it. It costs a text in the log
  for each keep and nothing in memory.
- **Going back is `kept` with `how` "again"**, or `dropped` with `what` "stored" when the way goes back to the one in the program. There is no event
  "undone": a step back is a change like others, stands in the history, and can be taken back in the same way.
- **`standard` is a mark (FNV-1a, 64 bits) of the text in the program at that moment.** With it a reader can say "the one in the program has changed
  since you kept yours". It decides nothing.
- **`whose` is 0, for everybody.** It is there for versions of single people, which are not built. An event with another value is folded under that
  value and never found by a reader that asks for 0.
- **`doer` says by hand or by an agent for that person.** Persons are numbers. No name, address or picture stands in an event.
- A new kind of document is a new value of `kind`. The catalog lets 1 to 255 through and the fold passes over a kind it does not know (only its number counts as
  given), so a program before the new kind still starts on the log. A bound of 2 would have made that deploy one-way.
- `spare_*` are zero and refused with another value; a new meaning is a new event.

## Room

| What | Most |
|---|---:|
| one document | 16,384 bytes |
| documents that differ from the program | 128 |
| texts held together (standing, before and tries) | 256 |
| of these, tries | 32 |
| steps of a history | 8 |

The book is 4,505,624 bytes, of which 4,194,304 are texts. 128 documents with three older versions each in fixed places would be 512 texts,
8,388,608 bytes, most of them empty: few documents change four times and are 16 KB long. So the texts are shared. The 33rd try takes the place of
the oldest one. When all places are taken, the oldest past version of the document that has the most of them goes. What stands never goes. A 129th document takes the place of one of which nothing is stored any more; if there is none, the
answer is `SCREENBOOK_FULL`.

What has left the room is still in the log; only the memory forgets it. A step back to such a number is refused with "not there".

## For readers (`catalog/screenbook_book.h`)

- `screenbook_now` gives what stands by kind and name, or false when the program's own stands.
- `screenbook_a_try` gives a try by its number, to an owner or to the person who made it.
- `screenbook_changes` changes with every event that changes what stands, and only then. An open page compares it.
- `screenbook_names` lists the names of a kind.
- `screenbook_may_try`, `_may_keep` and `_may_drop` say beforehand what the fold would answer. The fold asks the same functions.

The texts belong to the book: use them while the state is held, do not keep the pointers.

## Tests

`screenbook_story_test` (a whole life of a document), `screenbook_refusal_test`, `screenbook_room_test` (who has to go when it is full),
`screenbook_replay_test` (all kinds, the same bytes after a replay), `screenbook_fuzz` (any events in any order).
