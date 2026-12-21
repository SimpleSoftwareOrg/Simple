# desk system composition root

Declares `desk_system` (system number 8) with its two subsystems (`guest` in slot 1 with 4 instances, `work` in slot 2
with 7 instances including `club_calls` and `outcall.queue`), fail-closed initial states, 66 declared inputs, and 62
external outlets. The `guestmon` and `consolelock` library entries are appended to the catalog and bound here as
inputs and outlets, so both drivers push into the desk log through the ordinary inlet. The `outcall.request_headers`
and `outcall.answered_headers` library entries are appended to the catalog and bound here as the outlet and input
carrying the MCP protocol headers.
Step budget is 2,097,152 bytes and inbox budget is 131,072 bytes.

See [../README.md](../README.md) for the full route table, cross-subsystem bridge seam, and what stays external.
