# lib/sim/netsim

A simulated network for tests with several hosts in one process. It carries whole frames of up to 4,096 bytes between
up to 24 hosts, at most 512 at once, and never looks into them. The storage is the caller's; the module moves no clock.

Each direction has its own `netsim_link`:

| Setting | Effect |
|---|---|
| `least_ms`, `most_ms` | the delay of each frame is drawn between them, both included |
| `lost_ppm`, `doubled_ppm` | chance in parts per million that a frame is lost, or arrives twice |
| `ordered` | no frame is due before one sent earlier |
| `cut` | a frame sent now, or due now, is lost; stronger than `stalled` |
| `stalled` | frames wait, and arrive once the stall has ended |

`netsim_link_set` takes the time of the change. Frames due before it are judged by the old setting, frames due at that
time or later by the new one, so nothing has to be taken before a change.

`netsim_next_ms` says when the next frame is due (`NETSIM_NEVER`: none; a time in the past after a stall).
`netsim_take` gives the due frames one by one, the earliest first, those of the same time in the order they were sent.

Each direction has its own random stream, split from the caller's `simrng`. Every send draws four values, whatever the
settings are, so a changed link shifts no other link.

`counts`: `sent + doubled` is `delivered + lost + cut + no_room` plus the frames in flight. A frame without a free place
is lost and counts in `no_room`; the sender is not told.
