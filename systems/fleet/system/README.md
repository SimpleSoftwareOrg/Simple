# fleet.system

The system of a head that gives work to its nodes: one subsystem, `work` (`systems/fleet/work/catalog`), with two instances of
library modules. Nothing of them is copied, so a head and a simulation run the same code.

| Instance | Module | Start value |
|---|---|---|
| 0 | `lib/mod/nodework/nodebook` | none |
| 1 | `lib/mod/nodework/nodeplace` | rule `first_fit`, cluster `FLEET_CLUSTER` (1) |

- **Inputs:** `report`, `refused`, `job_wanted`, `node_changed`. A `beat` is never stored, so it is no input.
- **Outlet:** `want`, the order for the node it names. The driver of the link to the nodes takes it.
- A step has 64 KiB; the largest needs 39,080 bytes. The inbox holds 128 KiB and at most 64 inputs, so a full report of all
  24 nodes fits.
- The states are static: one head in a process.

The wiring is tested in `apps/fleet/app`.
