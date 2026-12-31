# rootload: a program starts from an application in a file

A program of this kind holds the drivers, the runtime and all memory. The application (systems, wiring, tables, screens) is one shared
object that shows one symbol, `simple_application` (`lib/drv/rootapp/rootapp_export.h`).

`rootload_main(host, count, words)` takes `--app-dir FOLDER` out of the words, loads an application, seats it in one of the two `host->rooms` and
goes on with `rootswap_main` and the other words. A page of the application that asks for a room of its own gets one of the two `host->page_rooms`
(whole pages, zero at the start; NULL when the program has none). When it cannot, it says one sentence on standard error and ends:

| Exit | When | Is another start of use? |
|---|---|---|
| 1 | the folder, the rights, the digest, the form or the size of the file are wrong, the application does not fit this program, or `events.raw.poisoned` is there (no application is blamed for that) | no, somebody has to change something |
| 2 | no `--app-dir`, or words that nobody knows | no |
| 3 | a server's end by the disk: an append failed, the event file cannot be opened, or what has to be put aside cannot be written (`ROOT_EXIT_HOST`) | yes |
| 4 | the order or the ordered file is not there, the order is not whole, or there was no memory or no free file for the copy; the port is taken, another server holds the data directory, the credentials cannot be read; or the application failed, its end was counted and another one may serve (while running, a missing ordered file or transient copy, memory, or answer-write failure is retried after 10 s and 60 s, then left in `state waits`) | yes (`ROOT_EXIT_AGAIN`) |

So a service that restarts on failures is told not to on 1 and 2 alone. When the reason is outside the application (all of 3 that the disk caused, and 4 but for its last case), a life
lasts at most `host->rest_ms`, counted from its start, before it ends; a stop ends the rest at once. The reason stands in the log before the rest begins.
Every second of the rest the program looks whether the trouble is over: the disk has room and takes a write, the credentials can be read, the port and the lock are free. Then it
ends with 4 at once and the service manager starts it afresh. A trouble that comes and goes must not use up the starts of a unit (9 in 800 s), so only two lives in 800 s may end
early; their times are kept in `application.early`, and the write of that file is the write that proves the disk. The club's program takes `ROOTLOAD_REST_MS`, 200 s: with 100 s
two early ends and the full rests after them would reach the ninth start.

While it runs it reads the order once a second and exchanges the application (`lib/drv/rootswap`).

Before all that it opens what the search needs (`pown_open`, `lib/io/posix_own`) and only then sets `PR_SET_DUMPABLE` to 0, for every program of
this kind: no core file, and other processes of the same user cannot read the memory or the open files under `/proc`. In the other order the program
could not look at itself any more, and no application would ever be unloaded. If the system refuses one of the two, one line says so and the program
runs on.

## The order

FOLDER holds the applications, each named `<digest>.so` after its SHA-256 (64 small hex digits), and the file `order`, exactly these three lines:

```
order 1
number 17
digest <64 small hex digits>
```

The number is 1 or more, without zeros in front. To write one: put `<digest>.so` there, write `order.new`, rename it to `order`.

Leave the files of the applications before in FOLDER: a start and a way back need them.

## The answer

The program keeps the file `application` in the data directory (`lib/drv/rootanswer`). `running` is the application that is kept, the way back. A new one is written there
after it has served for 60 seconds; the very first one at once, since there is none to go back to. Until then it stands in `served`,
and whoever stands there serves at the next start, also when another order was refused meanwhile: only a settled way back or the 60 seconds take the line away.
`lib/drv/rootplan` decides all of this from the two small files, without a clock or a process of its own, and its test walks through every sequence of events.

| The program ended | The next start takes | The try counts |
|---|---|---|
| before the exchange was settled | `running`, puts back what the new one wrote, and tries the order again | yes, after the second one the order is refused |
| after it, within 60 seconds, by a stop (SIGTERM), because the disk took no write, or for another reason outside (the port, the lock, the credentials) | `served`, at once: `running` may not read what it wrote | no |
| after it, within 60 seconds, by anything else | `served`, at once | yes, after the second one the order is refused and `running` serves |
| after the 60 seconds | `running`, which is the new one by then | there is nothing to count |
| while the state is `waits` (see below) | the ordered one, as a try | yes |

A start with `served` begins its 60 seconds anew. A newer order that waits in the folder is looked at after them, as in a program that never stopped.

When `running` serves again after two ends, it leaves out the records that only the new one knows. They stay in the event file. How many there are stands in `skipped`
(0 when there are none), in one line on standard output, and pages can ask for it (`root_page_ports.skipped`). Another order that knows them brings them back.

- `waits`: the order is left to the next start of the program, for whatever reason, while the running one serves on: old records to look through (`lib/drv/rootswap`, "Old records"), a kept answer that is missing, an application file before that is still in use, the list of mapped memory ranges close to its limit, or a transient disk, outside, sign-in, or file-loading error that failed three times (retried after 10 s and 60 s, sharing one budget across loader and exchange). Whoever ordered it stops and starts the program when it suits, or sends a newer order.
- `place` is where the last exchange that settled took place (`lib/drv/rootanswer`).
- `begun` is the place where the application before stopped (`lib/drv/rootswap`, "The way back"). It is written before that one closes and taken away
  before the first request is accepted. A start that finds it puts everything behind the place aside into `events.raw.cut`, a piece after the other, and nothing in
  that file is ever overwritten.
- When the application of `running` cannot start, or cannot read what the ordered one wrote, the same start takes another one, and one line says so: an order that has a try left,
  else the one in `served`, else the order again. An order that is begun like this is a try like any other: two bad ends, or one start that it fails, refuse it.
  When the one in `served` has ended twice, a refused order gets one more go, and then it is the turn of `served` again: nobody is asked for ever while another could serve.
- The file is read through the port that writes it. No file means none was written yet. One that cannot be read, or is damaged, stops the start with one line: it could name a
  place that has to be put back (see below).
- An order with a number that was answered is not looked at again. To try the same file again, order it under a higher number.
- `tries` counts the bad ends with the order, `ends` those with the one in `served`: they differ when a newer order was looked at meanwhile, and an end while an order is tried is an
  end of the order. The end that this life may have stands in a file of its own, `application.try` (`<number> <tries> <ends>`), written before the new application does anything and
  taken away by a good end. Taking a file away needs no room, so this works on a full disk too. A kill between that write and the first request costs this one try. When the
  small file cannot be written although there is room, the count goes into `application`.
- A bad application costs two starts, then the one before serves. If it fails while it starts, the program ends with 4, so that the service starts it again. A service has to allow
  at least three starts in a short time: the first one, and two more for an order. With at most 9 starts in 800 seconds that is enough for four bad orders one after the other.
- Within the 60 seconds other orders wait. Only the way back, an order for what `running` names, is taken at once, also while the new application is not ready yet.
- If the file of `served` or of `running` is gone or does not fit this program any more, the start takes the next one: `served`, `running`, the order. When there is only no memory
  or no free file for the copy, it ends with 4 and nothing is forgotten.
- A kept application that starts and ends badly each time has nobody behind it, and the program does not choose for you: order another one, every start looks for it in its first turn.

Every system gets a version record with the digest of the file, so the event file says which application wrote what.

### When the file `application` is damaged

The program does not start, ends with 1 and says `the file application in the data directory is damaged`. The program replaces the file as a whole, so only a disk or a hand can have
done that. Do not simply remove it: without it the start takes the ordered application and forgets the place `begun`.

1. Keep a copy of `application`, `events.raw` and `events.raw.cut`, whatever else happens.
2. Read the line `begun` in the damaged file. If it is there and says `none`, or `state` is `kept` or `refused`, no exchange was under way: go on with 4.
3. If it names a place, or cannot be read any more, look at the last lines that the program wrote: `exchanged; requests waited` or `back to the application before` as the last word about
   an exchange means that it was finished; go on with 4. If the exchange was not finished, write the file anew with the place, as in `lib/drv/rootanswer/README.md`; if the place is lost,
   order the new application: it can read everything that is in the event file.
4. Write an order for the application that ran last, under a number above the last one, remove `application` and `application.try`, and start the program. It takes the order and keeps it at once.

Nothing in the event file is lost in any of these cases, the event file is only read.

## When a file is unloaded

After an exchange, or a refusal, the room of the one that left goes back to the kernel (`host->pages`, `host->page_rooms`) and `lib/io/posix_own` looks through all memory of the program that can be written for an
address of the code or the data that the file brought. Only when there is none the file is closed. Otherwise it stays loaded, and standard error shows:

```
<program>: the application file before stays loaded, an address of it is left in: <part>, at <byte> of room <N>; it points to byte <offset> of the file
<program>: the next application waits for a start: an application file before is still in use; start the program again
```

The running application keeps serving and the order stays in `state waits`; every new order searches once more, so a transient hold clears on its own if the search then finds nothing.
If the address stays, stopping and starting the program again unloads the old file and lets the next order run.
The search begins about a second after the exchange and takes a piece of 4 MiB in
a turn, so requests are answered in between; the last turn reads the pages that changed meanwhile. The digest of the next file is computed 256 KiB in a turn.

Application files are placed at least 4 GiB away from every other mapping (and, when space allows, outside printable byte 4, `0x20` to `0x7e`), with `PROT_NONE`, `MAP_NORESERVE`
guards kept on both sides (`lib/io/posix_dl`). That way, text written over the lowest three or four bytes of a pointer to the new application, libc, the program, the heap, or the
stack cannot form a number inside the old file and falsely keep it loaded. If the kernel refuses the reservation (for instance under `RLIMIT_AS`), the file is still loaded and
one line is written to standard error.

## Who may order

Whoever may write in FOLDER. So the folder, the order and the application must belong to another user than the one that the program runs as, and neither
group nor others may write them; the order and the application are no links. The order and the application belong to the owner of FOLDER or to root. For a
program that runs as root only what belongs to root counts, because any other owner could make root run a file of his. `own_folder_allowed` lifts the first rule, for programs that
only tests start. It is set in the program, never by the application.

FOLDER is given with its whole path. Every folder on the way, `/` too, belongs to root or to the owner of FOLDER, and neither group nor others may write
it; a sticky one like `/tmp` counts as writable. No name in the path begins with a dot, and no part of it is a link: whoever may change a link could lead
the program to a whole folder of their own. For a program with `own_folder_allowed` the way is not looked at.

The digest finds mix-ups. It does not stop somebody who may write in FOLDER.

## What is refused, in this order

| Looked at | By |
|---|---|
| rights, the form of the order, a missing file | `rootload_ordered` |
| the digest, a file that needs a library, the symbol | `lib/io/posix_dl`, on a sealed copy in memory |
| `contract`, `shape` and `text`, before anything behind them is read | `lib/io/posix_dl` |
| drivers, memory or ports that the application brings; `local_access`, unless the program itself allows it (`local_allowed`) | `lib/drv/rootapp` |
| an event that the program knows in another layout | `lib/rt/evgraft` |
| states, tables, plan, buffers, scratch memory or head rows above the room, with both numbers | `lib/rt/evhost/seat` |

`shape` is folded from the sizes of all structs that both sides read. `text` is four numbers over their declarations: they change with two swapped fields, another
parameter, or another value of an enum. Nobody keeps the list: `tools/evshape.sh` follows every field, pointer, parameter and result from `root_config` on, and from the
states that the program finds by the name of a selector (sign-in keys, their pace, the table of endpoints). It writes `lib/drv/rootapp/rootapp_shape.h`, and
`tools/wave5-check.sh` is red while that file is not the one it would write. A new `uint8_t` has to say in the table `CODES` of the tool which enum it holds. So nothing
about the layout is raised by hand.

`ROOTAPP_CONTRACT` in `lib/drv/rootapp/rootapp_export.h` is raised by hand, by one, in the change that gives a port, a file format or a room another meaning while its
layout stays: a time that was in seconds and is in milliseconds, a file whose lines mean something else, a room that is no longer zero at the start. A program and an
application with different numbers refuse each other, whichever is the newer one, and the line names both. The raised number then needs a new program, not only a new
application. When in doubt, keep the old meaning and add a new field: that changes the layout, and nobody has to think of the number.

`local_allowed` is for test programs. A program that serves people never sets it: there an application that wants the local sign-in is refused, whatever it says
about itself. Structs of `evhost` and of the key store are in the shape as long as functions that read them are linked into the application.

The loaded copy is named `app-<12 digits of the digest>`, so `/proc/PID/maps` and the kernel's line of a crash show which application it was.
