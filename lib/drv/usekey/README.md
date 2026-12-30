# usekey

The key of the day for `lib/edge/usemark`: random, made at the start and at midnight UTC, in memory only. The application seals tickets with it, the gate of the same machine opens them. Nothing here writes a key to a file, an event, a measurement or an output; it goes over one Unix socket of our own user, and every place that held it is wiped.

Call `usekey_turn` once a second. It never waits: without a gate it tries again after 1, 2, 4 ... 60 s and the application does not notice. `usekey_ticket` gives the word for the page: `off` for everybody until the gate has said that it took the key of today; then what the person's answer is, with a ticket for `on`. The number of the person goes into a mark and does not leave the application.

After midnight the key of the day before is kept for 10 minutes, for a gate that starts anew, and then wiped. A clock that is not set means no key.

The socket must be ours (owner) and closed to group and others, and the one who listens must be the same user. Otherwise it is not used and one line says why.

The two lines: `key 1 APPLICATION DAY KEY` to the gate, `took APPLICATION DAY` back. The connection stays open; its end means that the gate has forgotten everything. A later key for the same day replaces the earlier one.

Not here: the gate, the answers of people (`lib/mod/consentbook`), more than one gate.
