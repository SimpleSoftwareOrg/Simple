# bookcopy: the locked key book on another machine

Two drivers without sockets. The sender offers the newest locked book to 1 to 4 machines and says for each one when it has it safely;
the receiver takes only a book with a higher number. They see locked bytes only and cannot open them.

| Side | Calls |
|---|---|
| sender | `bookcopy_sender_init`, `_offer` after each `keyring.book_locked` and after each start, `_turn` in each turn of the loop |
| receiver | `bookcopy_receiver_open`, then `_turn` |

- The caller gives the line: `send` one frame to a machine, `take` one waiting frame (0 bytes: none). It has proven who the other side is.
  A receiver believes every machine of its list; name only those that lock the book.
- Frames may be lost, doubled or come in any order. An offer is repeated each second until the machine has the book; what is missing is
  asked for again after 200 ms, 16 parts at a time.
- While a book comes, another book with the same or a lower number waits. When no new part has come for 5 seconds, the source counts as
  lost: the receiver stops asking, and the next offer above the number it holds starts anew, also one with the same number.
- The number that is held is never taken again with other bytes: the answer is a `have` of the held book, and this sender goes on waiting.
- `have` is said only when the book is synced under its name and was compared with its digest. Then `copied` gets a
  `keyring.book_copied`; when it says false, it is called again. After a restart of the sender the event comes a second time.
- Files of the receiver: NAME, NAME`.before` (the book before it), NAME`.number` (which numbers these are), NAME`.next` (only
  while a book is stored). When the machine dies at any step, NAME is the old book or the new one, whole; a `.next` that is left is
  removed by the next start.
- Without a good `.number` the book on the disk counts as number 0: the next offer replaces it, and it goes to `.before`.
- When NAME is larger than a book, or NAME or NAME`.number` cannot be read, `bookcopy_receiver_open` says false: nothing is taken and
  no file is changed until somebody has repaired it.
- A book has at most 1,179,648 bytes, as much as `agebox` gives out. A sender has about 1.2 MB, a receiver 2.4 MB: static memory.

Not here: sockets, proof of the other side, locking and opening, the rule when a key counts (`lib/mod/keyring`).

| Test | What |
|---|---|
| `bookcopy_wire_test` | fixed wire bytes, every flipped bit, number and size edges, separation from `listframe` |
| `bookcopy_send_test` | file checks on offer, config refusals, offer timer, 16-part asks, matching `have`, event retry, 64-frame turn limit |
| `bookcopy_net_test` | exact frame counts, lossy/doubled/reordered 4-receiver delivery, older/equal refusal, half/changed rejection, takeover, replaced sender, away receiver |
| `bookcopy_death_test` | `SIMFS_FAULT_DIE` at steps 1 to 18 with revive and recovery, `FSYNC_IO`, `RENAME_IO`, `NO_SPACE`, a book that reads back changed, no `.next` left |
| `bookcopy_open_test` | a start with: nothing, a book with its record, death between record and book, a changed or too long record, a strange book, a record without a book, a file larger than a book, a dead disk; a strange book is kept in `.before` |
| `bookcopy_lost_test` | a silent source gives way after 5 seconds, only new parts keep it, a machine that is not listed is not asked |
| `bookcopy_fuzz` | wire round-trip and randomized receiver operations with `simfs` death/revive model checks |
