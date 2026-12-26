# fleet.app

The application of a head: the one system `systems/fleet/system` (index `FLEET_HEAD`), without routes. Nothing that exists
links it.

`fleet_host` is the configuration of the host core with the host's static memory: plan tables, group of 1 MiB, one window for
the system and one to spare, inbox, scratch. The file is `events.raw`. The program that opens the host copies it and adds what
is missing: files, lock and its key, wall clock, random bytes, outlet and guard.

The group size is written into the event file when it is made. It may grow later, but a smaller one cannot open an older file.

`tests/fleet_wiring_test.c` builds the application in strict mode, prints the bound of the largest step, and compares the tables,
the memory, the disk reserve and the scratch with what the host and the modules ask for.
