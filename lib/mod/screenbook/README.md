# screenbook

Pure event-sourced module that keeps documents by kind and name: a try, what stands for everybody, the versions before it, a step back and
the history. It does not know what a document says; the caller checks the text (`lib/view/screendoc`) before the event is written.

## The three events (`catalog/`, permanent)

| Kind | When | What it carries |
|---|---|---|
| `screenbook.tried` | a checked text is stored to be looked at | kind, name, reason, text, `number`, `made_from`, `standard` |
| `screenbook.kept` | a text stands for everybody from now on | the same, and `seen` and `how` (a try, or an earlier one again) |
| `screenbook.dropped` | a try is thrown away, a kept text gives way to the built-in one, or an earlier version is forgotten | kind, name, `number`, `what` |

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
| one document | 32,768 bytes |
| documents that differ from the program | 128 |
| texts held together (standing, before and tries) | 544 |
| of these, tries | 32 |
| all texts together | 4,194,304 bytes |
| steps of a history | 8 |

The book is 4,588,568 bytes. 128 documents with three older versions each and all 32 tries have a place, with 7,700 bytes on average for a text.
Places of 32,768 bytes for each of them would take 17.8 MB, nearly all of it empty. So the texts lie one behind the other in one store; when one leaves,
those behind it move up and the freed end is zeroed.

Nothing leaves to make room for something else, with one exception:

- When the store is full a new text is refused (`SCREENBOOK_NO_ROOM`), and the tool names the oldest ones that do not stand. Keeping a try never needs new
  room, and neither does a step back.
- An earlier version leaves only by `screenbook.dropped` with `what` "earlier", so it stands in the log who did it.
- The exception: the 33rd try takes the place of the oldest one. A try is no version, an agent writes many in an hour, and the tool says which one left.
- A 129th document takes the place of one of which nothing stands and nothing is kept any more; if there is none, the answer is `SCREENBOOK_FULL`.

What has left the store is still in the log; only the memory forgets it.

An event holds 65,536 bytes. A text goes raw into `tried` and `kept`, so the largest event is 33,048 bytes. The request of the tool holds the document
as part of its arguments (65,472 bytes): as an object it has the length of its text, escapes included, so the largest always fits. (The JSON writer
puts a line break inside a text as six bytes, so the length that counts is the one after that.) As a text inside a text every
quote and backslash is doubled. The HTTP side takes 61,440 bytes, so the largest text then fits with up to about 28,000 of them; with more the
request is refused and nothing is stored.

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
