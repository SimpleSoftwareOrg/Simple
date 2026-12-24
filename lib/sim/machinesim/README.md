# lib/sim/machinesim

One simulated machine for tests with several hosts: a size, its own clocks, a disk that keeps only what was synced.
Built from `simclock`, `simfs` and `simrng`; code under test gets `simclock_port(&machine->clock)`,
`simclock_wall_port(&machine->clock)` and `simfs_port(&machine->disk)`. The storage of the disk is the caller's.

- `machinesim_init` starts the machine for the first time. `setup.random` is copied: give each machine a stream of its
  own, split from the seed of the run. The monotonic clock begins at a number drawn from it.
- `machinesim_advance` brings the machine to a time of the world, also while it is stalled or down.
- `machinesim_stall`: until that time of the world `machinesim_runs` is false. The caller does not call the programs
  of a machine that does not run; their time passes.
- `machinesim_crash` stops the machine now, `machinesim_crash_at` at the k-th file step from now (`simfs.h`, "Steps").
  From then on no write reaches the disk.
- `machinesim_start` works on a machine that is down: it revives the disk, sets the monotonic clock back to its
  beginning, draws a new `boot` number and ends a stall. The wall clock goes on.
- `machinesim_wall_jump` moves the wall clock alone, forwards or backwards.

`machinesim_profiles` are three invented shapes. `machinesim_vary` moves each figure of a shape by up to a quarter; none
becomes 0. `disk_bytes` is the machine's room for work, not the size of the simulated directory (`content_bytes`).
