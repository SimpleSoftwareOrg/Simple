# lib/sim/simforeign

The test twin of `lib/base/ports/foreign.h`: a folder in which somebody else writes.

- `simforeign_port` reads from a simulated folder (`lib/sim/simfs`). `planted` makes every read give that answer, for the cases a simulated folder
  cannot hold: a link, a named pipe, a second name of another file. The real ones are tested in `lib/io/posix_fs/tests/foreign_real_test.c`.
- `simforeign_picture_head` writes the first 33 bytes of a PNG file of the given size. It is a head only, not a whole picture. It gives 0 when there is no room.
