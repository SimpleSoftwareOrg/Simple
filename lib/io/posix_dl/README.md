# posix_dl: opens exactly the ordered file

`pdl_open(file, order)` opens one shared object (`c_shared` of the gate) and gives the address of its one
symbol. This package is the only one that may call `dlopen` (`docs/architecture.md` 3.4; `.buckconfig`, `[rigor]
dl_packages`). No other package sees it until its `BUCK` names that package: `src/steps.h` and `src/sys.h` alone would open a file without
a digest. It knows nothing of systems; the caller names the symbol and the numbers it expects.

`pdl_folder(path)` opens a folder for it, and is -1 for a link, for what is no folder, and for a path that ends with `/`, `/.` or `/..` (the system would follow a link before it); `/` alone is taken. `pdl_step(folder, name)` opens a folder inside a folder, no link and no name that starts with a point. `pdl_source(folder, name)` opens the file `name` of the open folder `folder` for reading, for `order.source`. It is -1 for a link, for a
name with a `/` in it, and for a file that is not there. A folder or a pipe is refused by step 2.

The steps, in this order:

1. A program without the dynamic loader ends here with `PDL_STATIC`. Nothing was opened; it runs on with what is linked in.
   A program that is started as `ld.so PROGRAM` is taken for one, too.
2. The file behind the descriptor `order.source` is copied into memory under the name `order.label` (`part` without one; it is what
   `/proc/PID/maps` and the kernel's line of a crash show), and the copy is sealed: nobody can write, shrink
   or grow it any more, not even this program.
3. The SHA-256 of **the copy** is compared with `order.digest` (`PDL_DIGEST`). So a file that is exchanged after the check
   does not matter: only the copy is ever opened. A file that is shorter than ordered, or gets shorter while it is copied, is refused.
4. The copy must be a file that stands alone (`PDL_SHAPE`, `src/alone.c`): a 64-bit shared object that needs no other library
   and does not ask to stay loaded for good. A needed library would run its own code at loading, before any other check, and
   no digest covers it. Read is what the loader will read: exactly one dynamic section, in
   exactly one loaded segment, and no two segments share a page, since the loader maps whole pages.
5. The copy is opened by its descriptor (`/proc/self/fd/N`), with `RTLD_NOW | RTLD_LOCAL`. If the loader already knows a file of
   that name, it would hand back that one, so this is refused (`PDL_LOAD`).
6. The symbol must exist in this file itself, be data and be large enough for the numbers (`PDL_SYMBOL`), and must begin with exactly `order.numbers` (`PDL_NUMBERS`), before anything behind
   it is read; `file.found` is then the first number that it has. For a system these are the 16 numbers of `evgraft_export` (`lib/rt/evgraft`).

`pdl_begin` makes the steps 1 and 2 and `pdl_turn` the others: the digest is computed over 256 KiB in each turn (`PDL_GOING`), so a program can serve requests while a
large file is checked. The copy is sealed before the first turn, so what was read in an earlier turn is what is loaded. Between the first call and the last the order may be made anew, with the
same digest; its source may be closed. `pdl_open` is all of them at once.

After any refusal nothing stays open, and `file.exported` is NULL. The one exception is `PDL_CLOSE` from `pdl_open`: the file was
refused, but the loader would not close it, so `pdl_close` has to be tried again. `file.reason` has the words of the loader for `PDL_LOAD`
and `PDL_CLOSE`.

`pdl_may_pass` says whether the same call can go well a moment later: after `PDL_COPY`, and after `PDL_LOAD` when the loader says that there is
no memory. Every other refusal stays until somebody changes the file or the order.

**The copy stays open as long as the file is.** The loader knows an open file by its name. If the descriptor were closed,
the next copy would get the same number and so the same name, and the loader would hand back the *old* file
(`two_files_open_at_once_are_two`, `a_name_that_the_loader_still_knows_is_refused`).

`pdl_close(file)`: only after the caller has shown that nothing points into the file any more (`evgraft_drop`). A close
that fails keeps everything and can be tried again.

**The place of a closed file is never given out again.** After the close its pages are mapped without any right (address space only, no memory). The loader of the C
library keeps the start of a closed file in a table of its own until the next file is opened (glibc 2.35 and later, `_dl_find_object`). If the next file came to lie at the same
place, that old start would look like an address into it, and a search for such addresses (`lib/io/posix_own`) would keep it loaded for good. An address that somebody kept
into a closed file now leads to a fault and never into another file. When the kernel refuses the mapping, the program goes on without it.

**Every loaded file stands at least 4 GiB apart from every other mapping.** Before `dlopen`, `src/place.c` reserves a `PROT_NONE`, `MAP_NORESERVE`, private anonymous region
with 4 GiB guards on both sides of the file's span (stepping downward out of printable byte 4, `0x20` to `0x7e`, when space allows) and opens the exact hole between them.
When `dlopen` places the file inside that hole, the guards on both sides prove the 4 GiB distance without reading `/proc/self/maps`; if it lands outside the hole,
`MAP_FIXED_NOREPLACE` tries to reserve 4 GiB guards on both sides of the chosen span. If a mapping is too close, the file is closed, the rejected hole is filled with `PROT_NONE`
by probing outward with `MAP_FIXED_NOREPLACE` (up to 4 GiB per side), and loading is retried up to 16 times;
if placement still fails or the kernel refuses the reservation (such as under `RLIMIT_AS`), the file is still loaded and one line is written to standard error so a deploy never
fails. Both guards stay mapped while the file is loaded so later mappings cannot enter the gap, and merge with `pdl_sys_never_again` into one address-space range after close.
Because `PROT_NONE` mappings are not writable and hold no physical pages, `lib/io/posix_own` skips them without reading pagemap marks and resident memory does not grow.

| Result | Meaning |
|---|---|
| `PDL_ARG` | a missing argument, no numbers, or a file that is not open |
| `PDL_COPY` | not a plain file, or the copy, its seal or its mapping failed |
| `PDL_SIZE` | empty, or above 16 MiB |

Not in it: where files come from, who may order one, exchanging a system while it runs, more than one symbol. A wrong name
or a wrong place of a system is refused by the program that reads the start file, not here.

## What protects the program

The digest does. The release writes it, for a file that our own checked build has made. What is loaded is the copy whose bytes
gave that digest, and nothing else.

`src/alone.c` is a second belt against mistakes of that build. It is no protection against somebody who can choose the bytes
**and** the digest: that person could choose the program as well. The gate refuses a file with constructors or with a needed
library when it is made; this package looks only for the library, not for constructors. A symbol that the linker marks as the
only one of its name in the process (`STB_GNU_UNIQUE`, from C++ or assembly, not from our C) keeps a file loaded after a good
`pdl_close`; nothing here looks for it.
