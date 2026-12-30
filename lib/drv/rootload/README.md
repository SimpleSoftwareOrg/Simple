# rootload: a program starts from an application in a file

A program of this kind holds the drivers, the runtime and all memory. The application (systems, wiring, tables, screens) is one shared
object that shows one symbol, `simple_application` (`lib/drv/rootapp/rootapp_export.h`).

`rootload_main(host, count, words)` takes `--app-dir FOLDER` out of the words, loads the ordered application, seats it in `host->room` and
goes on with `root_main` and the other words. A page of the application that asks for a room of its own gets `host->page_room`. When it cannot, it says one sentence on standard error and ends:

| Exit | When | Is another start of use? |
|---|---|---|
| 1 | the folder, the rights, the digest, the form or the size of the file are wrong, or the application does not fit this program | no, somebody has to change something |
| 2 | no `--app-dir`, or words that nobody knows | no |
| 4 | the order or the ordered file is not there, the order is not whole, or there was no memory or no free file for the copy | yes, it may pass (`ROOT_EXIT_AGAIN`) |

So a service that restarts on failures is told not to on 1 and 2 alone. 3 is a server's end after a failed append (`ROOT_EXIT_HOST`).

Before all that it sets `PR_SET_DUMPABLE` to 0, for every program of this kind: no core file, and other processes of the same user cannot read
the memory or the open files under `/proc`. If the system refuses, one line says so and the program runs on.

## The order

FOLDER holds the applications, each named `<digest>.so` after its SHA-256 (64 small hex digits), and the file `order`, exactly these three lines:

```
order 1
number 17
digest <64 small hex digits>
```

The number is 1 or more, without zeros in front. To write one: put `<digest>.so` there, write `order.new`, rename it to `order`.

## Who may order

Whoever may write in FOLDER. So the folder, the order and the application must belong to another user than the one that the program runs as, and neither
group nor others may write them; the order and the application are no links. `own_folder_allowed` lifts the first rule, for programs that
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
`tools/wave5-check.sh` is red while that file is not the one it would write. A new `uint8_t` has to say in the table `CODES` of the tool which enum it holds. So nothing is
raised by hand; `ROOTAPP_CONTRACT` is there for the day when the meaning changes and no declaration does.

`local_allowed` is for test programs. A program that serves people never sets it: there an application that wants the local sign-in is refused, whatever it says
about itself. Structs of `evhost` and of the key store are in the shape as long as functions that read them are linked into the application.

The loaded copy is named `app-<12 digits of the digest>`, so `/proc/PID/maps` and the kernel's line of a crash show which application it was.
