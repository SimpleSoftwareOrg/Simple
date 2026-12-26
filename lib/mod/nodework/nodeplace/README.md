# nodeplace

The event module that gives waiting jobs to nodes. It reads the head's book (`lib/mod/nodework/catalog`, target `:book`) and
writes only `placed`; `lib/mod/nodework/nodebook` keeps the try and orders the run. It measures nothing and does no I/O.

| Part | Content |
|---|---|
| module name | `nodework.nodeplace`; descriptor `nodeplace_module` |
| handles, sends | `look`; up to 32 `placed`. Never `look`: the plan refuses a cycle |
| selectors | `nodework.placement`: number of the rule and of the cluster, from the instance's `initial` object. `nodework.arrivals`: when each unfinished job came, because the book does not keep it |
| reads | `nodework.book` and its own two selectors |
| scratch | the table of nodes and the answers of one step |

`nodeplace_choose(request, answers)` does the work:

- Jobs go in the order of the rule. A job that fits nowhere lets the next one pass.
- Free room is the size of the last report less the demand of the open tries there, in all five figures, less what this call gave away.
  A node that shrank below its work has no room in that figure, so it can still get a job that asks nothing of it.
- A node is `open` when it is `healthy`, has a size (memory and processor over 0), did not say `no_new_work`, has not refused for
  room since its last report and has fewer than 32 places taken. An ended try needs no room, but keeps its place until the node drops it.
- A pure job whose only try is on an `away` node gets one second try elsewhere (`nodebook_takes_placed` allows no
  third). An exclusive job does not.
- An answer without room, for a closed node or for a node that does not exist is not used. The same job is asked again at the next
  `look`. No more jobs are placed than the book has free rows.
- `answers` has room for 32; the result says how many are filled. `request->nodes` has room for 24 and is filled here.
  With an order of its own (`before`) a request also needs `jobs`, with room for 256.

**A rule** is a function `nodeplace_answer rule(const nodeplace_question *question)`: it sees demand, waiting time and all nodes, and
names a node or says why not. The waiting time is 0 when a time is unknown or the clock went back. The rule's number is looked up in
`src/nodeplace_rules.c`. A row there also names the order of the jobs and the check of free room; without them jobs go in order of
arrival and need room in all five figures. An unknown rule, 0 included, or cluster 0 places nothing. A test can take a rule of its
own: with a copy of the descriptor and its own handler.

| Rule | Which job is next | Which node | Room |
|---|---|---|---|
| `NODEPLACE_FIRST_FIT` (1) | the one that came first | the lowest number that has room | all five figures in full |
| `NODEPLACE_LEAST_LOADED` (2) | least expected processor time, less by waiting | where the job is expected to end first | memory and disk space in full; of the other three at most the node's whole size |

`least_loaded` only turns records into those of `lib/ds/placerule`, which holds the rule:

- Sizes and free room are rounded down to KiB, demands up. A figure over 4 TiB counts as 4 TiB; a job that asks 4 TiB or more of
  memory or disk space fits nowhere.
- A job without an expected processor time (all ones) is marked `guessed` and counts as 120 s of work. So such jobs keep their order
  of arrival among themselves, and a known job under 120 s goes before a fresh one of them. Every other time counts as known: the
  book does not say when a time is only a first value for a whole class.
- `speed_milli` of a node is 0, unknown, and counts as 1000: no record carries the speed of a machine yet.
- Bursts of sessions and disk space held by ended jobs count as 0: no record carries them yet either.

A step of book and placement is at most 39,080 bytes (a report with 32 entries), so a step of 64 KiB is enough.

`tests/nodeplace_place_test.c` checks which jobs are placed and how often, `tests/nodeplace_node_test.c` which nodes get work, both
under both rules, `tests/nodeplace_rule_test.c` rules, question and arrivals, `tests/nodeplace_least_test.c` the second rule,
`tests/nodeplace_wiring_test.c` the strict plan and the bound of the step, `tests/nodeplace_fuzz.c` random steps of book and placement
together under both rules. `tests/nodeplace_bench.*` is their bench.
