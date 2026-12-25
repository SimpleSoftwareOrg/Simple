# lib/base/ports

Function tables for clock, files, network and random.
Locks and threads are here too. Code that needs one of them gets the port from its caller and never asks the system itself, so a test can hand in a simulation. There are only types here, no code.

| Header | What it gives | Take it when |
|---|---|---|
| `ports.h` | `ports_clock_t` (time for waiting), `ports_wall_t` (the date), `ports_stream_t` (one connection), `ports_kfs_t` (the files of one folder), `ports_random_t`, `ports_lock_t` (one program at a time), `ports_osal_t` (threads) | you write a driver, a part of the runtime or a tool |
| `foreign.h` | `ports_foreign`, which reads a file from a folder in which somebody else writes | the folder is not ours, so `ports_kfs_t` does not fit |

Who implements a port. A dash means that no folder below `lib/sim` is made for it alone.

| Port | For real | Simulated |
|---|---|---|
| `ports_clock_t`, `ports_wall_t` | `lib/io/posix_clock` | `lib/sim/simclock` |
| `ports_kfs_t` | `lib/io/posix_fs` | `lib/sim/simfs` |
| `ports_foreign` | `lib/io/posix_fs` | `lib/sim/simforeign` |
| `ports_random_t` | `lib/io/posix_rand` | `lib/sim/simrng` |
| `ports_stream_t` | `lib/io/posix_net`, `lib/io/tls_stream` | - |
| `ports_lock_t` | `lib/io/posix_flock` | - |
| `ports_osal_t` | `lib/io/osal` | - |

A pure module gets its time, files and random numbers only from outside, never by a call of its own. An event module may not even name a port: `module_may_use` in `tools/evscopes.toml` leaves this folder out. Its time stands in the event, and it asks for the rest with an event that a driver answers.
