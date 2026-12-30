# rootswap: exchanges the application of a running program

`rootswap_main(config, port, words)` serves like `root_main`, and asks its port once a turn for another application (`look`). The two roots stand beside each
other in two memories; listener, data directory and lock are handed over.

| Step | What happens | If it fails |
|---|---|---|
| looking | the port seats the next application, a part a turn | refused, the old one never stopped |
| seating, beginning | wiring, outlets, settings, all that can be judged without an exchange; then the fold beside is opened. Each in a turn of its own, so that requests are answered in between | refused |
| folding | the new one folds the event file beside the old one, at most `ROOTSWAP_FOLD_COST` a turn; the port was told before that it is tried | refused; or left to the next start, see "Old records" |
| draining | it begins when the running one holds no input, waits for nobody outside and searches nothing in the event file (`evhost_searching`); no driver takes work; what was accepted is finished and what waited for the next group (`wait_kinds`) is written (`evhost_hurry`) within 1 s, else everybody is served again and the next try comes 5 s later, for 10 minutes | refused |
| the exchange | the old host is sealed (`evhost_seal`): from here on it writes nothing; the last piece of the file, the port keeps the place where the file ends (`begins`), the old host closes, the new one opens on the fold, its drivers start | the way back |
| opening | the tool table is accepted; the requests are served as soon as it is, what else the start still writes comes beside them; if it is not after 1 s, the line says how many rows are missing and which is the first; the port settles the exchange (`settled`) | the way back |

Then the requests go on: a connection whose request was not taken yet keeps its bytes and is served by the new application, new ones waited in the queue of the listener.

**The way back.** The new application writes start records before it is open, and an older one may not be able to read them. So the place where the old one stopped
is kept durably before the old one closes. On the way back everything behind the place is put aside into `<event file>.cut` (`evhost_put_back`), and the old one opens
the file as it left it. This is allowed because nobody was answered: until `settled` no driver takes a request and no outside call begins (`drv_turn.indoors`). A
program that was killed between `begins` and `settled` finds the place at its next start (`begun`) and does the same before it opens the file. When `settled` cannot be
written, nobody is served.

**The old one writes nothing behind the place.** That is a rule of the host and not only an order of calls: a sealed host refuses every input, every run and every
swap with `EVHOST_SEALED`, and it can be sealed only when nothing waits in it. If something was refused, the port takes the place back and the exchange is refused:
`the old application would write behind the place of the exchange`.

What can stand behind the place at the way back, and what becomes of it:

| Groups behind the place | Who wrote them | What happens |
|---|---|---|
| none | nobody | the old one serves |
| groups, but no start among them | the old one: it held the lock, and a start is the first thing that any other program writes | they stay, the old one serves |
| a start and the version record of the application that `begun` names, and what follows | the new one, and nobody was answered | put aside, the old one serves |
| groups of the old one and then such a start | both | the ones before the start stay, the rest is put aside, the old one serves |
| a start that names another application, or none | somebody else, who may have answered | nothing is cut, nothing is served, a line says so |

With the seal the second and the fourth row do not come about; they are there so that a mistake in the order can never end in a program that serves nobody at every
start. When something cannot be put aside, the place stays, nothing is served, and the next start tries again. When `begins` fails, the port may have written the place all the same (a rename that went through before its folder could not be synced), so the old one
confirms nothing more until `settled` has taken the place away; if that fails too, the program ends.

A stop (SIGTERM) in the middle is no verdict on the new application, and neither is a disk that takes no write: the order stays open and the try is not counted (`stopped`).
At a start `starts` is asked once, when this program holds the lock and before it touches the event file, so that the port can count the start.

When the answer to an order or the part put aside cannot be written, the program ends with 3, like after a failed append: another start is of use.

The loop calls `pown_mark()` before each turn, for the search that comes before a file is unloaded (`lib/io/posix_own`).

Behind `settled` nothing is cut any more. If the application before is started later and cannot read what the ordered one wrote, the port may give another one
(`instead`), and one line says so.

From the first request on there is no way back but another order. `wants_back` ends a try at any step before.

A start whose application cannot start, or cannot read the file, may be given another one by the port (`instead`), whatever the fault is, but not when the disk, the port, the lock or the
credentials are the reason, and not when somebody else wrote behind the place.

**Old records.** A system that is new, or a new route with `backfill`, gets the records that were written before it. The runtime looks for them through the whole event file, and until it is
through no step runs, so the tool table would not be complete and everybody would wait. When the file is above `ROOTSWAP_READ_BACK_COST` (about 2,500 records) such an application is not taken
while the program runs: the old one serves on, one line says so, and the port keeps the order for the next start (`ROOTSWAP_AT_START`).

## The other listeners

Pages, media, hooks and keys have a listener each (`root_ports`). The listener stays open during an exchange, so new connections wait in its queue. A connection
that said nothing yet, and one whose answer is written and that only waits for the other side to close, goes on with the new application (`drv_open`).

| What runs | What happens |
|---|---|
| a request half received (head or body) | the exchange waits until it is whole, before anybody else has to wait (`drv.calm`), but not longer than 10 s after the order: then it is closed (`drv.let_go`); nothing of it was accepted |
| a page or an answer in work | it is finished in the drain |
| an answer that the other side reads slowly | the exchange waits until it is read, not longer than 30 s after the order |
| an upload of media, from its opening to the record of the file | the exchange waits until it has ended: the store keeps an open upload in memory only. After 130 s, 10 s more than one part may take, an upload that is still open ends as `CUT` and has to be sent again |
| a media file that is being sent | the exchange waits until it is sent, not longer than 30 s after the order. Then the connection is closed, and the player asks for the rest with `Range` |
| an export that is being sent | it has no pieces, so the exchange waits up to 130 s after the order |
| a permit to read a media file on in pieces | left behind on purpose: the module empties its own list at a start and could no longer withdraw a permit that the driver carried over, so access that was taken away would stay open for up to ten minutes; the next piece costs one more question |

All limits are counted from the order and not from the request, so many slow ones after each other hold an exchange no longer than one. A connection is closed only when nothing else holds the exchange.

A listener that only one of the two applications has is closed or opened when requests are served again.
