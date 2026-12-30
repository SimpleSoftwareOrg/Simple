# nodekeep: a node's core

Takes the orders of the head, starts each try at most once and keeps its result until the head says `forget`. It holds up to 32
tries. No process, socket or clock of its own: the caller gives files (`ports_kfs_t`), boxes (`nodekeep_boxes`) and a line to the
head (`nodekeep_line`). All storage is in `nodekeep`, 18 KB.

| Call | Does |
|---|---|
| `nodekeep_open` | reads the files, asks the box port, counts its start in the file `starts` |
| `nodekeep_take` | one frame of the head: an order or a beat. Anything else is ignored |
| `nodekeep_turn` | looks at the boxes, sends beat and report. Call it after frames and at least every second |

All three say false when a file cannot be read or written, or is damaged. The node has then stopped: it says and starts nothing
more, and must be opened again. The names and records of the files are those of `lib/fmt/attemptfile`; `starts` is a `started` record whose
`seq` is the number of starts.

## Orders

- `run` stores the spec, then starts the box. For a try the node holds it does nothing, unless the box never ran: then it starts it,
  and a `stop` that came before is settled by that: it was meant for the box that is gone. After a restart it is the same.
  Another spec digest is refused with `other_work`. A `run` without a wall limit is ignored.
- **A "no" is written down before it is said:** key into `closed`, ask the box port again, then answer, then delete the spec. When a
  box is there by then, there is no answer and the try is held.
- `stop` goes to the box as long as there is one. The answer comes when it is gone and nothing shows that the program began;
  otherwise the try is reported as ended.
- `forget` is only for an ended or unknown key: key into `closed`, `forget` of the box port, then `spec`, `started` and, last, `end`.
- Orders for another node, cluster or epoch are ignored, and files and boxes of another cluster or epoch are left alone.
- **Room** is the size less the demand of all tries that have not ended. An ended try keeps its place.

## What a try is

First the box port is asked, then the files are read.

| Files | Box | Reported as |
|---|---|---|
| `end` | any | ended |
| `spec` | none, also after an alive one | accepted; the next `run` starts it. With the key in `closed` the spec is deleted instead, at the next turn, which first reads the files again |
| `spec` | starting, or alive | accepted |
| `spec`, `started` | alive | running |
| `started` | none | ended by `reboot` (other boot number), `stopped` (told to stop) or `lost`; the node writes this `end` itself |
| none | alive | running, with an empty digest; not stopped by the node itself. Gone without a file: `lost` |

**A key in `closed` never deletes `started` or `end` by itself.** A box may have appeared after `closed` was written, and its result would be
lost. After a `forget` that was cut short the end is reported once more, and the head orders `forget` again.

## The box port

- `state` says gone only when the box has written its last file and no start of it is on its way, except one that began before
  `closed` was written. `started` is synced before the program begins, `end` before the box is gone.
- `start` may come for a key whose box is gone but was never forgotten. The port then clears what is left of the old box and starts
  the new one. It never does so while a box of that key is starting or alive.
- After `start` said true, `state` says starting or alive until the box is gone. `stop` and `forget` may be repeated.
- `forget` says false while it cannot forget; the files then stay.
- `list` says how many keys it wrote, at most as many as it was given room for. The node reads no key beyond its room of 64, whatever
  number comes back.

A report with all tries goes out at each change, each minute and when the head's number of starts changed; one that could not be
sent comes with the next turn. A beat goes out every 2 s with the newest time and starts heard from the head.

Not here: real processes, sockets, a handshake, inputs and outputs, a time limit for starting.

## Tests

| Test | Covers |
|---|---|
| `nodekeep_order_test` | run, stop, forget, room, each "no", late orders |
| `nodekeep_table_test` | the table row by row, restarts, damaged files, a failed write |
| `nodekeep_sign_test` | when reports and beats go out, and what they say |
| `nodekeep_kill_test` | a kill at every file step of run, stop and forget, and a second one soon after: as a crash of the machine, and as a killed node whose boxes live on |
| `nodekeep_fuzz` | any orders, kills, restarts and box ends: no key begins twice or after a "no", no end is missing |
