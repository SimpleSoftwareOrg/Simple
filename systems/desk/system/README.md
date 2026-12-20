# desk system composition root

Declares `desk_system` (system number 8) with its two subsystems (`guest` in slot 1 with 4 instances, `work` in slot 2
with 6 instances including `club_calls` and `outcall.queue`), fail-closed initial states, 43 declared inputs, and 38
external outlets.
Step budget is 2,097,152 bytes and inbox budget is 131,072 bytes.

See [../README.md](../README.md) for the full route table, cross-subsystem bridge seam, and what stays external.
