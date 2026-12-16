# tools/parity/seeds: a seed event file

`full_venue.raw` (`parity_seed_full_venue`) is the old seed log of phase 3, converted to the event file of the new
application with the Venue mapping. The converter and the old log are gone, so the file is frozen. `tools/dump/new`
compares its dump of this file with a golden, and `tools/bench/perf` starts from it. To change a seed, write its event
file with `parity_new sim` and commit it.
