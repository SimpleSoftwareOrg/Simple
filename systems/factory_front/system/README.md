# factory_front.system

The system declaration of `factory_front`, system 2 of the `factory` application. It declares the `mcp` subsystem
with the nine standard Front instances (`http.route`, `mcpserve.serve`, `mcpserve.reply`, `caller.directory`,
`endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`), binding envelope slot
`MCPSERVE_ENVELOPE_SLOT_FIRST` to `FACTORY_MCP_CALL_REQUEST_1` (system 1, `factory`).

Its declare table registers server `factory` `0.1.0`, family `factory`, actions `status` (tool `factory_status`)
and `add` (tool `factory_add`) of the task subsystem, `issues`, `start`, `stop`, `runs`, `run`, `log`, `publish`,
`discard`, `retry`, `patch`, `said`, `disk`, `again`, `hold` and `open` (tool `factory_<action>`) of the run subsystem, and endpoint `/mcp` (POST).
