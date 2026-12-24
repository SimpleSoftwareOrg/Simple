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
  With
  600 checks and `uses_most` 1 it was 151 for 64 packages and 253 for 32 (mean of 8 seeds, 300 changes).


## Planted faults

`config.faults` holds a share or a moment for each. A caller can also plant one by hand in the rows of the plan.

| Fault | How |
|---|---|
| a change makes a check red | `LANDWORLD_BREAKS` with `check` |
| two changes are red only together | `LANDWORLD_BREAKS_WITH`, `partner` is the other one; the nearest of the 16 before it with a common check, else nothing is planted |
| a check is red now and then | `unsteady` on the check, or `LANDWORLD_UNSTEADIES` on a change; red in `unsteady_reds` of `unsteady_runs` runs, never in all of them |
| main is broken from outside, in 1 or 2 checks | an `outside` change with `LANDWORLD_BREAKS_UNTIL`: red until its `partner` is there too, a `repair` or a second `outside` change. These rows stand behind the usual ones and count in `added` |
| a repair mends nothing | a `repair` without an effect; it comes at half the time to the real one |
| a bad machine | `LANDWORLD_SICK`: red for each check whose number `sick_one_in` divides; `LANDWORLD_FAILING`; `LANDWORLD_SILENT` |
| an author takes a change back | it is no longer open from `leaves_s` on |

- A plan is refused when a planted change, or its `partner`, does not touch the `check`: the key would hide the red.
- `outside` changes go into main by themselves while the time moves. `landworld_advance` says false when the history has no
  room for one.
- An answer has an `end`. Without `LANDWORLD_DONE` no check was seen; after `LANDWORLD_NO_END` the caller sets the time.
- `landworld_red` is the truth, for the judge only: is this check always red on this tree?
- `landworld_send_back` closes a change. A changed share of one fault changes neither the graph nor an arrival.
- `landworld_guilty_permille`: the changes that make a check red, alone or with another one.

## landscore

Numbers for a landing rule. Start with a score of zeros. Tell each landing and each return once, before the world is
changed: `landscore_landed`, `landscore_sent_back`; every build and run: `landscore_built`, `landscore_ran`; at the end
`landscore_end`, once. The judge asks the truth, not the list of planted faults.

- **Wrong blame** (`wrongly_sent_back`): no check is always red on main plus this change that is not so on main alone, with
  main as it is at that moment.
- **Wrong landing:** a check that was not always red on main is always red after it.
- **Waits** go from the arrival to the landing. A wrong return waits until the end. Changes that were rightly sent back,
  taken back or left over have no wait, so look at `left_over` too. The 90th of 100 is the smallest wait that at least 90%
  do not exceed.

An answer is about 700 bytes, a world about 160 KiB and a score about 4 KiB: keep them in static storage. Conflicts in text are
not part of it.
