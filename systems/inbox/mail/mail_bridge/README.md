# mail.bridge

Moves events between the `mail` and `sources` subsystems of the inbox system. Each handler copies one event of
one side to the event of the other side: message ready and recipient blob into mail receives, mail send wanted and
cancel into sources sends, and sources send ended into mail ended. It also maps the long recipient blob, long send
wanted and Page message send wanted events between the two catalogs.

## Limits and failures

The selector `mail.bridge_windows` keeps up to `MAIL_BRIDGE_PENDING_CAP` (32) pending messages in a ring. A new
message ready takes the next ring slot, replacing the oldest when full. A message window closes a pending message
only when its window end is positive and matches the channel and external id hash. `mail.message_received` clears
the matching ready entry. An unmatched window is dropped, and an unmatched received event changes nothing.

## Layout

`mail_bridge_state` holds the 32 fixed `mail_bridge_pending` entries (72 bytes each) and the ring cursor `next`.
Each pending entry holds the derived 16-byte message id, the 48-byte `mail_receive_window`, and used and ready flags.

## Tests

`tests/mail_bridge_test.c` pins the handler pairs, the module reads, every direct mapping byte for byte, the
reserved bytes copied as the code does, the fixed lengths and the absence of tails.
`tests/mail_bridge_window_test.c` pins the window mapping, the 32-entry ring, and the selector refusals.
`tests/mail_bridge_input_test.c` pins short, long and out-of-range input refused with nothing emitted.
`tests/mail_bridge_fuzz.c` feeds arbitrary bytes to every handler kind and checks the mapped output.
