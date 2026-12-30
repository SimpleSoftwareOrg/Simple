# club_host: the club from a file

`club_host serve --app-dir FOLDER --dir D --port P ...` is the club's server without the club: drivers, runtime and all memory (`club_rooms.c`). The
application is one shared object, `//apps/club/clubd:club_so`. `lib/drv/rootload` finds, checks and loads it and says who may order one.

It knows the word `serve` and no other. Any other word ends with 2 and a usage line, and no server starts.

`clubd status`, `states`, `fill` and `names` stay with `clubd`: they only read a copy of the event file, and `clubd` is built from the same commit
with every version. So `clubd` is kept beside `club_host` and the shared object for good. The one that answers must have the commit of the
shared object that serves, or it does not know the newest kinds of events.
