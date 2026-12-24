# desk link

Writes the guest's start page, which has one link: the start address of the loaded plan. `Alt+Home` in the guest shows it.

- **The only source of the address is the loaded plan**, and only when both hashes of the question are the loaded ones. Nothing comes
  from a page, a command or an event.
- **Only our own test pages, for now.** The start address, every host of the plan, every host of the site's description and every line
  of the guest's list have to be below `.test.example`; otherwise the answer is "host not listed". `page_run` refuses such a run
  already at its start. This is the second guard, and it stays until a person's yes for a run is built.
- The host has to stand in the guest's own `hosts` file, as `tools/desk/page.sh` asks: the name itself, or a `*.name` above it. One
  line that is not a host name refuses the whole file.
- The bytes are those of `desk_write_page` in `tools/desk/lib.sh`; a test compares the two.
- The page is written into a new file, which then takes the name. A name in the way that is a link, another kind of file or
  somebody else's is not followed and not replaced; the answer is "cannot write". The caller has to open both folders with
  `posix_fs_own_sys` of `lib/io/posix_fs`, which does this.

| Answer | Meaning |
|---|---|
| 1 written | the guest gets this link at its next `Alt+Home` |
| 2 other plan | the loaded plan or description is not the one that was asked for |
| 3 host not listed | not one of our test pages, the guest may not reach this host, or its list cannot be read |
| 4 cannot write | the file was not written; the old one is as it was |

After a crash in the middle a `.start.html.tmp` may stay behind. It refuses every later write until the guest starts again with a new
folder; a run does not survive a crash either.
