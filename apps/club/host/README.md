# club_host: the club from a file

`club_host serve --app-dir FOLDER --dir D --port P ...` is the club's server without the club: drivers, runtime and all memory (`club_rooms.c`). The
application is one shared object, `//apps/club/clubd:club_so`. `lib/drv/rootload` finds, checks and loads it and says who may order one.

It knows the word `serve` and no other. Any other word ends with 2 and a usage line, and no server starts.

`clubd status`, `states`, `fill` and `names` stay with `clubd`: they only read a copy of the event file, and `clubd` is built from the same commit
with every version. So `clubd` is kept beside `club_host` and the shared object for good. The one that answers must have the commit of the
shared object that serves, or it does not know the newest kinds of events.

When no club can be loaded, it ends with 1 (stays so until somebody changes something) or with 4 (may pass, a new start is of use);
`lib/drv/rootload/README.md` says which is which.

## What a loaded club has that the linked one has not

Both programs were started under the same service settings on the same made-up events and compared as processes: status, limits, environment,
open files, mappings, listeners, exit code and the rights in the state folder. These differences are wanted, all others would be a fault:

| Only in the loaded form | Why |
|---|---|
| one memory file, sealed against every change, and four mappings of it | the program copies the shared object there, checks this copy and loads this copy. None is writable and executable at once |
| `libdl` | it loads the shared object |
| at the start: `memfd_create`, `fcntl` seals, `sendfile`, `geteuid`, `open` with `O_PATH` and `O_DIRECTORY` | finding, checking and copying the file |
| about 10 MB more memory at the highest point | the room for a second application's tables, and the file itself |

## The size of the file

`posix_dl` takes a file of at most 16 MiB (`PDL_FILE_MAX`). A larger `club.so` is refused with "it is empty or too large": a start ends, and a
running club goes on without the new one. In release the file is about 8 MB. In san it is larger than 16 MiB, so no san club can be loaded.
The job `release-twin` says the size and warns from 14 MiB on (`tools/pair`).
