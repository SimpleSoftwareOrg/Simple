# nodelink: the link between a head and its nodes

Two targets, both without I/O of their own.

## pipe (`nodepipe.h`), for both ends

Collects one frame of `lib/drv/nodeframe` out of the pieces a connection gives. A `nodepipe` of zeros is empty.

| Call | Does |
|---|---|
| `nodepipe_add` | takes bytes up to the end of the current frame and says in `used` how many. False: a length below 8 or above 4,096. Then the caller closes the connection; the pipe takes nothing more until it is set to zeros |
| `nodepipe_frame` | the frame when it is whole, otherwise NULL. Only its length is checked: `nodeframe_read` judges the rest |
| `nodepipe_next` | drops a whole frame; a part stays |

## link (`nodelink.h`), the head's end

A driver of `lib/drv/loop`. The caller gives a wire: `send` one whole frame to a node, `take` one waiting frame, `wait` up to some
milliseconds for something to read.

**It must be the last driver.** The loop never sleeps by itself; it gives its waiting time to the last driver, and this one hands it
to `wait`, once in each turn, also when it is 0. `idle_ms` is the time to the next beat, and 0 while an input is held back. The
loop caps one wait at 1 s. A simulated wire may return at once.

A turn, after the wait:

1. Take all waiting frames, at most 1,024, so that a flood does not hold the head.
2. Let `nodehealth` judge. Frames come first: they were sent during a pause of the head, and the pause must not be blamed on the nodes.
3. Each 2 s, a beat to every node in `watched`. It carries the head's starts and time, and the last ones heard from that node;
   `node` is the receiver, because the head has no number, and `boot` is 0.

| Frame | Goes |
|---|---|
| `report`, `refused` | to the host core as an input; it is also a sign of life |
| `beat` | to `nodehealth` only, never stored. A change of health is stored as `node_changed` |
| `want`, or one that `nodeframe_read` refuses | nowhere |

- **Full inbox, or low disk space.** The input is held back, no further frame is taken, and health is not judged in that turn.
  Beats go on. The inbox must have room for the largest report, 3,136 bytes and its head. While the disk is low the loop still
  gives up to 1 s to wait, so a real wire must not return at once for frames that nobody takes.
  A steady flood of reports that keeps the inbox full also keeps health from being judged.
- **Orders.** A `want` goes to the node it names, also when the host delivers it again after a restart: every order is harmless when
  repeated. This differs from the rule of `lib/drv/loop` that such a delivery is not performed. An order that cannot be sent is
  dropped; the next report repairs it. `evhost_open` already delivers such orders, so `send` must work before it is called.
- Any other delivery is a fault in the wiring: `take` says false and the host closes.

Not here: sockets, a handshake, proof of identity (a frame is believed about its node), a queue of frames, the node's own logic.

`tests/kit*.c` has the real host core on a simulated disk and nodes that answer beats on a simulated clock. `tests/nodepipe_fuzz.c`
cuts any bytes into any pieces and compares with a plain walk over the lengths.
