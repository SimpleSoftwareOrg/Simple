# lib/sim/landplain

The two simplest rules for landing changes, run over a `landworld` and judged by a `landscore`. A better rule has to beat
them. All storage is the caller's; a `landplain` is about 2 KiB, so keep it in static storage.

Start a world, then call `landplain_run` once. It sets the score to zero, goes from the world's time to `ends_s`, always to
the end, and closes the score. It says false, and does nothing, for a rule out of bounds or a history of main without room.

- **`batch_most` 1:** one change after another. **2 to 8:** the first changes by arrival are built as a whole. A red batch is
  split into two halves, the first the smaller one, each built as a whole on the main of that moment, down to the single
  change. A green piece lands in one step; a red single change is sent back.
- **A red check** counts after 3 reds: that of the build and two repeats. One green clears it. The red checks of one build
  are repeated side by side.
- **More than 16 reds:** when the 16 named ones are cleared, the piece is built again on the next machine.
- **`repeats_elsewhere`:** the repeats go to another machine than the build, as long as one of the others gives an answer.
- **Slots:** only one build runs at a time, and it gets `machine_slots` of every machine, and so do the repeats. The reds are
  those of the one machine it is counted on.
- **Machines:** builds stay on machine 0, repeats elsewhere on machine 1, until one gives no answer: `machine failed`, or no
  end after 60 minutes. Then the next one is taken, for repeats in the end the build's own, and there they stay. So one
  machine that answers is enough. A sick machine at place 2 or later is seen only when one before it gave no answer.
- **For nothing** is a build when main moved from outside meanwhile, or when one of its changes was taken back. The rest is
  picked again.
- Every start costs at least one second, so a run always comes to its end. What has no answer by then is left over.
- **`judge`** plants a bad rule: `LANDPLAIN_LANDS_ALL`, `LANDPLAIN_RETURNS_ALL`. They show that the score can fail.

Known limits, on purpose: a red main is not noticed, so innocent changes are sent back while it lasts, and repairs have no
priority. Two repairs that are needed together are both sent back when each is built alone. A build that always takes more
than 60 minutes never ends.
