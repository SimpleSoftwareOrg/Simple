# nodehealth: which nodes the head may trust

A small state machine for the nodes 0 to 23. Pure: no I/O, no allocation, no clock of its own; the head passes the milliseconds
of its monotonic clock.

| Call | Does |
|---|---|
| `nodehealth_init` | begins with every watched node `suspect` and silent since now. `watched` has a bit for each node; `starts` is the head's own number of starts. False for no node, a node above 23 or `starts` 0; then no node is watched |
| `nodehealth_heard` | takes a sign of life: any good frame of the node. For a beat `echo_starts` and `echo_ms` are its `heard_starts` and `heard_ms`; for another frame both are 0 |
| `nodehealth_turn` | writes only the changes, as `nodework_node_changed`, and returns their number. A change that finds no place comes with the next turn |

| Health | When |
|---|---|
| `away` | 60 s of silence or more |
| `suspect` | 5 s of silence or more, or no echo, or an echo older than 5 s: the node does not hear the head |
| `healthy` | heard, and the echo is fresh |

- An echo with another number of starts, or with a time later than now, does not count. An older echo never replaces a newer one.
- **Pause of the head.** Only a gap of more than 3 s between two turns is one. Every deadline then moves by the gap less 1 s, but
  no further than now. So a gap counts as 1 s of silence, and a silent node is `away` even when every turn is that slow, only later.
- **The caller hands in all waiting frames before the turn.** They were sent during the pause, with echoes from before it; the
  turn moves these too.

Not here: storing health, sending beats, choosing nodes.

`tests/nodehealth_test.c` holds each limit at its last and its first millisecond.
