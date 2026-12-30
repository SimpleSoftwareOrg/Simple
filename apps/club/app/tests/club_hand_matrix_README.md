# club_hand_matrix

A message or a correction waits, the channel leaves the hands of the program (by hand, at the desk, disabled, switched off, a pause, the key gone,
or two of these) and comes back, at every moment that counts, with and without a restart. Each story runs in the whole club program. The judge
(`club_hand_matrix_judge.c`, with tests of its own) counts what reached the channel, reads the alerts, the lists and the page of the post, and does
what the alert says: if the message or the correction has not arrived after that, the alert was wrong.

After a pause of the service the judge waits 900 seconds more, because the pause ends by itself.

## Known faults

A list in a test file names each story that is still wrong, with the fault. A story that turns right turns its test red until its row is taken out,
so a list only becomes shorter. 5 rows stand:

| File | Rows |
| --- | --- |
| `due` | 2 |
| `edit` | 2 |
| `restart` | 0 |
| `pairs_due_off` | 1 |
| `pairs_edit_off` | 0 |
| `planned` | 0 |

- `due_429/pause_429/never` and `edit_429/pause_429/never`: the service refuses again after the pause it named itself.
- `due_429/key_gone/never` and `edit_429/key_gone/never`: after a restart without the key nobody knows that it is missing until a send fails.
- `due_off/switch_off+key_gone` in pairs, nested: the alert says that the message can still go out by itself once publishing is on. The channel is
  still stopped after the failure with the missing key when the hour ends in which a late message may go out, and the message is missed.
