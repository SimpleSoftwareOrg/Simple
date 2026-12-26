# tools/eventcopy/statesum

Opens an event file read-only, folds all of it and says in one line what the program of today holds afterwards.

    statesum FOLDER

`FOLDER` holds `events.raw`. The line is `records=N torn=N skipped=N states=N digest=HEX`: records read, bytes of an unfinished
group at the end, records that only a newer build knows, states folded, and one SHA-256 over the next number and every state of every
system. Some states hold addresses of the program, so call it as `setarch -R statesum FOLDER`: then two copies of one file give the same line from
the same program; another build may give another digest for the same file.
Exit code 0: done; 1: the file does not open; 2: wrong call.

It knows the systems of the application `factory`. It takes no lock and changes no file (a missing `FOLDER` is made, empty, and refused), so it may look at a file that a running program writes. The states are folded, no step is
run again: this shows that a program can start from the file, not that its rules still say the same.

Tests: `statesum_test`.
