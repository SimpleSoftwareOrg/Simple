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

- Jobs go in order of arrival. A job that fits nowhere lets the next one pass.
- Free room is the size of the last report less the demand of the open tries there, in all five figures, less what this call gave away.
  A node that shrank below its work has no room in that figure, so it can still get a job that asks nothing of it.
- A node is `open` when it is `healthy`, did not say `no_new_work`, has not refused for room since its last report and has fewer than
  32 places taken. An ended try needs no room, but keeps its place until the node drops it.
- A pure job whose only try is on an `away` node gets one second try elsewhere (`nodebook_takes_placed` allows no
  third). An exclusive job does not.
- An answer without room, for a closed node or for a node that does not exist is not used. The same job is asked again at the next
  `look`. No more jobs are placed than the book has free rows.
- `answers` has room for 32; the result says how many are filled. `request->nodes` has room for 24 and is filled here.

**A rule** is a function `nodeplace_answer rule(const nodeplace_question *question)`: it sees demand, waiting time and all nodes, and
names a node or says why not. The waiting time is 0 when a time is unknown or the clock went back. The rule's number is looked up in
`src/nodeplace_rules.c`; so far there is `NODEPLACE_FIRST_FIT` (1), the open node with the lowest number that has room. An unknown
rule, 0 included, or cluster 0 places nothing. A test can take a rule of its own: with a copy of the descriptor and its own handler.

A step of book and placement is at most 39,080 bytes (a report with 32 entries), so a step of 64 KiB is enough.

`tests/nodeplace_place_test.c` checks which jobs are placed and how often, `tests/nodeplace_node_test.c` which nodes get work,
`tests/nodeplace_rule_test.c` rules, question and arrivals, `tests/nodeplace_wiring_test.c` the strict plan and the bound of the step,
`tests/nodeplace_fuzz.c` random steps of book and placement together. `tests/nodeplace_bench.*` is their bench.
