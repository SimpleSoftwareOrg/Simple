# posix_own: a program looks at its own memory

A search looks for an address of a file that was loaded in all memory of the process that can be written, so that the file is unloaded only when nobody
can still go there. `pown_search.file` is the file, `parts` are the pieces of it that anybody but the loader could mean.

`pown_begin(search)` starts it, `pown_turn(search)` does one piece of at most `POWN_TURN_PAGES` pages. `POWN_GOING` means go on, `POWN_FOUND` gives the
place in `where`, `POWN_NOTHING` means there is none, `POWN_FAILED` that nobody can tell: treat it like a find.

- `pown_open()` comes first, once, at the start of the program: it opens `/proc/self/mem`, `pagemap` and `clear_refs` and keeps them. It must come
  before the program sets `PR_SET_DUMPABLE` to 0: after that these files belong to root and nothing opens them, but the open ones go on working. The
  open files belong to one process; a child must call it again. Without it (`pown_opened()` says so) every search is `POWN_FAILED`.
- The program goes on between the pieces. The kernel marks each page that is written after `pown_begin` (`/proc/self/clear_refs`), and the last turn
  reads all of those again in one step, so no address can move behind the search. A kernel without these marks gets one turn that reads all.
- It reads through `/proc/self/mem`, and only pages that were ever touched (`/proc/self/pagemap`), so empty rooms cost nothing.
- Searched are data, bss, heap, thread data, the libraries, mapped memory and the stack. Left out are the search itself and the pages of the file.
- `pown_mark()` is called by the loop of the program, in the function that never returns while files come and go, before each turn. It keeps the registers
  and the place on the stack: the stack is searched from there up. Below it stand only the functions that lead to the search; their unused places can
  still hold what an earlier call left there, and nobody reads those. Without a mark that still stands the search fails.
- `pown_wipe()` overwrites the `POWN_WIPED_BYTES` of the stack that lie below its caller. The compiler may copy bytes that nobody set (the gaps in a struct, the
  rest of a text) from the stack into memory that stays. So what an application left on the stack could go into a room of the next one and keep the file loaded.
  A program that lets two applications work in turn calls it before each change from one to the other. It answers how many bytes below the caller had been used since the last wipe. More than
  `POWN_STACK_MOST` means that something may have been used below the wiped part as well. In a build with AddressSanitizer a few words right below the caller can stay.
- A program with more than one thread is refused.
- Not seen: an address that is not at a multiple of 8 bytes, one that the C library keeps scrambled (`atexit`), and one that only the kernel holds
  (a signal handler). An application file must therefore set neither.
- In a build with AddressSanitizer only memory with a name in `/proc/self/maps` is searched (`search->narrow`): its runtime keeps old addresses.
  Plain memory counts as named only right behind the program's own file; that of a library is left out there,
  and so are the variables of functions that the runtime keeps in memory of its own. The exact start of a part does not count there either: the runtime unwinds
  the calls when a file is loaded, and the unwinder notes in the program's memory where the code of that file begins.
- `words` is the number of words looked at, `last_words` those of the last turn.

`pown_address(place)` is a place as a number, `pown_holds(start, bytes, address)` says whether a number lies in a room.

`pown_give_back(pages, size)` hands whole pages back to the kernel. They are zero from then on and take no memory until they are written again.
