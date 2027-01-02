# rootswap: exchanges the application of a running program

`rootswap_main(config, port, words)` serves like `root_main`, and asks its port once a turn for another application (`look`). The two roots stand beside each
other in two memories; listener, data directory and lock are handed over.

| Step | What happens | If it fails |
|---|---|---|
| looking | the port seats the next application, a part a turn | refused, the old one never stopped |
| seating, beginning | wiring, outlets, settings, all that can be judged without an exchange; then the fold beside is opened. These steps and the first piece of the fold may follow each other without a turn of the running one in between; from then on the two take turns | refused; transient errors (unreadable credentials, event-file read error) are retried after 10 s and 60 s, then wait for a start (`ROOTSWAP_AT_START`) |
| folding | the new one folds the event file beside the old one, at most `ROOTSWAP_FOLD_COST` a turn; the port was told before that it is tried | refused; transient disk errors are retried after 10 s and 60 s, then wait for a start; or left to the next start, see "Old records" |
| before the hold | what would take long while everybody waits is judged here: old records, a kept answer that is missing (`root_kept_whole`), and the sign-in keys, see below | left to the next start, or retried after 10 s and 60 s and then waits for a start (`waits`) |
| draining | it begins when the running one holds no input, waits for nobody outside and searches nothing in the event file (`evhost_searching`); no driver takes work; what was accepted is finished and what waited for the next group (`wait_kinds`) is written (`evhost_hurry`) within 1 s, else everybody is served again and the next tries come after 5, 10, 20, 40, and then 60 s, for 10 minutes. A program that is never quiet is not waited for longer than 10 s after the order (`ROOTSWAP_REQUESTS_MS`): then the door shuts all the same | refused |
| the exchange | the old host is sealed (`evhost_seal`): from here on it writes nothing; the last piece of the file, the port keeps the place where the file ends (`begins`), the old host closes, the new one opens on the fold, its drivers start | the way back; transient failure of the tail read or `begins` is retried after 10 s and 60 s, then waits for a start |
| opening | the tool table is accepted and the sign-in keys are held; the requests are served as soon as they are, what else the start still writes comes beside them; if they are not after 1 s, a line says that the keys are missing, or how many rows and which is the first; the port settles the exchange (`settled`) | the way back; transient failure of `settled` is retried after 10 s and 60 s, then waits for a start |
| answering | the requests are open; when the first answer went out, or nobody asked, the line says how long requests waited (`requests waited N ms`): from the shut door to that first answer | |

**The stack.** Both applications work on the same stack, one after the other, and never in the same turn. Whenever a turn ran beside work (`look_apart` while the port looks for the next application and seats it,
`work_beside` while beginning, folding or draining) or switched the running application (`rootswap_turn_round`, forward or on the way back), it sets `owes_wipe`.
Before the next turn and before `pown_mark()`, the loop in `rootswap_main` calls `rootswap_part_ways` from its shallowest frame, above `rootswap_turn` and `one_turn`.
After `give_way`, the exchange ends that turn in `ROOTSWAP_STARTING` (or `ROOTSWAP_RESTORING` on the way back) without serving anything, so `rootswap_main` wipes the stack
before `rootswap_start_new` or `rootswap_finish_back` runs `start_shut` and `root_start_drivers` on the next turn. `start_instead` keeps one wipe before `rootswap_seat`
because it runs inside `rootswap_start` before the loop begins; `rootswap_turn_round` still sets `owes_wipe` so the loop wipes again before the first turn.
No deep wipe remains inside `rootswap_turn` or `rootswap_switch`. The line `exchanged` says how deep the stack was
used (`stack N KiB`). When it was deeper than `POWN_STACK_MOST` one more line says so: then `POWN_WIPED_BYTES` has to be raised.

Then the requests go on: a connection whose request was not taken yet keeps its bytes and is served by the new application, new ones waited in the queue of the listener.
No outside call begins until the first of them is answered, or nobody waits (`no_call_goes_out_before_the_first_answer`): such a call stops the whole loop.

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
confirms nothing more until `settled` has taken the place away; if that fails too, the program ends. A transient failure of `begins`, `settled`, credentials, the fold beside, the tail read, or sign-in keys retries after 10 s and 60 s (removing `application.try` while paused), and on the third failure leaves the order in `waits` (`ROOTSWAP_AT_START`).

A stop (SIGTERM) in the middle is no verdict on the new application, and neither is a disk that takes no write: the order stays open and the try is not counted (`stopped`).
At a start `starts` is asked once, when this program holds the lock and before it touches the event file, so that the port can count the start.

When the answer to an order or the part put aside cannot be written, the program ends with 3, like after a failed append: another start is of use.

The loop calls `pown_mark()` before each turn, for the search that comes before a file is unloaded (`lib/io/posix_own`).

Behind `settled` nothing is cut any more. If the application before is started later and cannot read what the ordered one wrote, the port may give another one
(`instead`), and one line says so.

From the first request on there is no way back but another order. `wants_back` ends a try at any step before.

A start whose application cannot start, or cannot read the file, may be given another one by the port (`instead`), whatever the fault is, but not when the disk, the port, the lock or the
credentials are the reason, and not when somebody else wrote behind the place.

**Sign-in keys.** A program forgets its keys at a start and fetches them anew, and until then every request is refused. An exchange is such a start, so the
answer has to be there before: `rootswap_signin.c` asks the sign-in service for the issuer of the new application while the running one serves, and checks the
answer. Without a good one there is no exchange: a line says so once, it is asked again after 10 s and after 60 s, and then the order waits for a start (`waits`). The question
is one call of at most 1 s (the name look-up in it asks for IPv4 only and takes at most 1 s for each name server), and for that time the running program stands
still; a failing sign-in stops after three tries, while a succeeding or log-unproven answer stays fresh for 60 s and can be asked again if the exchange is still open (up to ten times in 10 minutes). In the hold no call goes outside. The new application sends its key request as at any start, and that one request is
answered from what was fetched, when it is the same and not too old (`https_transport.at_hand`). The same holds for the old one on the way back: it waits for
its keys for at most 1 s and then serves, with a line if it has none. An application without a sign-in service of its own waits for nothing.

One case goes on without keys: `ACCESS_MODE` is exactly `log` in the settings of the running application and in those of the new one, and neither has a port for
media, hooks or the key page. There nobody is refused for want of keys. Pages are: without keys every address of theirs answers 503, before, during and after
the exchange, and they open as soon as the keys come, as after a start. The service is still asked once, beside the running program; a good answer is used as
always. Without one the log and the answer (`said`) hold the words `keys not proven: ACCESS_MODE=log and the sign-in service gave no good answer`, and the new
application is told once what the question brought, so that nothing is asked in the hold; its next question, after the wait of `signin/fetch`, goes out.

**What the way back costs.** The old one folds the whole event file while everybody waits. That happens only when the new one failed after the hold began.

**What the hold reads of the event file.** The head, the place, the rows that came last, and one window at the last start record (`evlink_routes_dropped`), whatever the
length of the file (`rootswap_held_test`).

**Old records.** A system that is new, or a new route with `backfill`, gets the records that were written before it. The runtime looks for them through the whole event file, and until it is
through no step runs, so the tool table would not be complete and everybody would wait. When the file is above `ROOTSWAP_READ_BACK_COST` (about 2,500 records) such an application is not taken
while the program runs: the old one serves on, one line says so, and the port keeps the order for the next start (`ROOTSWAP_AT_START`).

## The other listeners

Pages, media, hooks and keys have a listener each (`root_ports`). The listener stays open during an exchange, so new connections wait in its queue. A connection
that said nothing yet, and one whose answer is written and that only waits for the other side to close, goes on with the new application (`drv_open`).

| What runs | What happens |
|---|---|
| a request half received (head or body) | the exchange waits until it is whole, before anybody else has to wait (`drv_ops.calm`), and while waiting new requests are served as always. Each server closes a slot past its own deadline in its own turn, also while the door is shut for the drain: half-sent heads at 10 s, partial bodies at 5 s for pages (`PAGESERVE_BODY_MS`) or 10 s stall for keys, hooks, and media (120 s total for media); nothing of it was accepted |
| a page or an answer in work | it is finished in the drain |
| an answer that the other side reads slowly | the exchange waits until it is read; each server closes a blocked answer past its own deadline in its own turn, also while the door is shut for the drain (10 s stall; 30 s cap for pages, keys, and hooks, 600 s for a media stream; unsigned pages and keys close on the first blocked write) |
| an upload of media, from its opening to the record of the file | the exchange waits until it has ended: the store keeps an open upload in memory only |
| a media file that is being sent | the exchange waits until it is sent |
| a permit to read a media file on in pieces | left behind on purpose: the module empties its own list at a start and could no longer withdraw a permit that the driver carried over, so access that was taken away would stay open for up to ten minutes; the next piece costs one more question |

A younger half-request or blocked answer gets the hold to finish; if it does not, the hold ends and the next one comes after the growing pause, while the 10-minute limit from the order still stops endless halves. Running media uploads keep their right to go on: an exchange that finds no moment between uploads for 10 minutes is refused, in words (Simple#2337). What is already owed (`upload.sent`, `upload.finished`) is written while the door is shut; nothing is erased or tidied until after `rootswap_let_in`.

Rate limits per person and open key forms begin anew after an exchange, as after every start. Driver buffers are wiped with `root_wipe` when the old application gives way, and `KEYS_DIR` is closed when the new application has no keys.

A listener that only one of the two applications has is closed or opened when requests are served again.
