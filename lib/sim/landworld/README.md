# lib/sim/landworld

An invented repository in which a rule for landing changes can be tried: packages, checks, changes that arrive, main, and
what a build costs. Everything follows from one seed. The storage is the caller's, times are whole seconds.

1. `landworld_invent` fills a plan from a config. A caller can also write or change a plan by hand.
2. `landworld_start` makes a world from a plan, which must stay where it is. One plan can start many worlds.
3. `landworld_advance` moves the time; `landworld_open` lists the changes that have arrived and are not in main. It gives
   their whole number, also when the caller's list is too short.

- **Graph.** Up to 64 packages; a package uses only packages with a lower number, so there is no cycle. A change edits 1 to
  3 packages and touches the checks of these and of all that use them, directly or not.
- **A stack** holds up to 16 changes that have arrived and are not in main, each once. No change is main alone.
- **Main.** `landworld_move_main` puts a stack into main under the caller's digest. `moves` is the history, the first row
  is the start; `change_count` says how much of the list `main` belongs to a row. A full history (1,024) is refused.
- **Key of a check** on a tree: the sum of the numbers of all changes in main or in the stack that touch it. So a landing
  changes no key.
- **A build** takes the fixed time plus the work of the checks without a green result for their key, shared over the
  slots, but never less than the longest of them. `landworld_keep` puts its green results into the cache: call it when the
  build has ended, so that no other build knows them earlier.
- **Cache.** For each check the 16 newest keys. `lost_keys` counts those pushed out; they only cost new work.
- **A run** is the same for one check. It neither reads nor fills the cache.
- `landworld_overlap_permille`: of the pairs of changes at most 16 places apart, those that touch a common check.

An answer is about 700 bytes and a world about 160 KiB: keep them in static storage. Conflicts in text are not part of it.
