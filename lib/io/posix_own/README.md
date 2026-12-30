# posix_own: a program looks at its own memory

`pown_search(span, report)` looks at every aligned word of the writable memory that the program file itself brought (data and bss) for an address
inside `span`. `POWN_FOUND` gives the first place, `POWN_NOTHING` means there is none, `POWN_FAILED` that nobody can tell: treat it like a find.

- It reads through `/proc/self/mem`, and only pages that were ever touched (`/proc/self/pagemap`), so empty rooms cost nothing.
- It does not look at the stack, at registers, at memory of the C library, or at what is not at a multiple of 8 bytes.
- It is one step: nothing else of a program with one thread runs meanwhile, so no address can move past it.
- In a build with AddressSanitizer the data of its runtime is searched too. With `fast_unwind_on_malloc=0` its stack walker remembers the file that was
  loaded last, so that file is found until another one has been loaded. A release build has no stack walker.
- `report->words` is the number of words looked at. The buffer for it is zero again afterwards.

`pown_address(place)` is a place as a number, `pown_holds(start, bytes, address)` says whether a number lies in a room.

`pown_give_back(pages, size)` hands whole pages back to the kernel. They are zero from then on and take no memory until they are written again.
