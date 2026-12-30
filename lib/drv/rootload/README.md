# rootload: a program starts from an application in a file

A program of this kind holds the drivers, the runtime and all memory. The application (systems, wiring, tables, screens) is one shared
object that shows one symbol, `simple_application` (`lib/drv/rootapp/rootapp_export.h`).

`rootload_main(host, count, words)` takes `--app-dir FOLDER` out of the words, loads an application, seats it in one of the two `host->rooms` and
goes on with `rootswap_main` and the other words. A page of the application that asks for a room of its own gets one of the two `host->page_rooms`
(whole pages, zero at the start; NULL when the program has none). When it cannot, it says one sentence on standard error and ends:

| Exit | When | Is another start of use? |
|---|---|---|
| 1 | the folder, the rights, the digest, the form or the size of the file are wrong, or the application does not fit this program | no, somebody has to change something |
| 2 | no `--app-dir`, or words that nobody knows | no |
| 4 | the order or the ordered file is not there, the order is not whole, or there was no memory or no free file for the copy | yes, it may pass (`ROOT_EXIT_AGAIN`) |

So a service that restarts on failures is told not to on 1 and 2 alone. 3 is a server's end after a failed append (`ROOT_EXIT_HOST`).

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

The program keeps the file `application` in the data directory (`lib/drv/rootanswer`). `running` is the application that a start takes. A new one is written there after it
has served for 60 seconds; the very first one at once, since there is none to go back to.

- `begun` is the place where the application before stopped (`lib/drv/rootswap`, "The way back"). It is written before that one closes and taken away
  before the first request is accepted. A start that finds it puts everything behind the place aside into `events.raw.cut`, a piece after the other, and nothing in
  that file is ever overwritten.
- If the ordered application was killed after its first request, the application of `running` may not be able to read what it wrote. Then the ordered
  one goes on, and one line says so.
- The file is read through the port that writes it. No file means none was written yet. One that cannot be read, or is damaged, stops the start with one line: it could name a
  place that has to be put back.
- An order with a number that was answered is not looked at again. To try the same file again, order it under a higher number.
- `tries` is written before anybody waits. If the program ends before the 60 seconds are over, the next start takes `running` and tries the order once more. After the second
  end the order is refused, so a bad application cannot keep a program down. A stop (SIGTERM) takes its try back.
- Within the 60 seconds other orders wait. Only the way back, an order for what `running` names, is taken at once, also while the new application is not ready yet.
- If the file of `running` is gone or does not fit this program any more, the start takes the order.

Every system gets a version record with the digest of the file, so the event file says which application wrote what.

## When a file is unloaded

After an exchange, or a refusal, the room of the one that left goes back to the kernel (`host->pages`, `host->page_rooms`) and `lib/io/posix_own` looks through all memory of the program that can be written for an
address of the code or the data that the file brought. Only when there is none the file is closed. Otherwise it stays loaded, one line says where the address was, and an order is refused
until a later search finds nothing or the program starts again; every new order searches once more. The search begins about a second after the exchange and takes a piece of 4 MiB in
a turn, so requests are answered in between; the last turn reads the pages that changed meanwhile. The digest of the next file is computed 256 KiB in a turn.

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
parameter, or another value of an enum. Nobody keeps the list: `tools/evshape.py` follows every field, pointer, parameter and result from `root_config` on, and from the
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
