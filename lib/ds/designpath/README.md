# lib/ds/designpath

Do the agreed examples get through a design, before anything is built. Every module is empty here: it only knows "on this
event I may give these events". Pure functions, no files, no parser, no memory of its own.

**"Possible" does not mean that the module will do it.** It means that the events can get there. Nothing is computed: no
value of a field, no rule, no state. The events before (`given`) are only looked up; they start nothing.

The design is a `designfit_tree` (parts, lines, gives) and the fields of its events. A module is a part without children;
the gives of the parts above are not used, because they only repeat them. `designfit_check` should have found nothing
before: this package is safe with any tree, but it does not look for the faults of the tree itself.

`designpath_follow` follows one example: up to 16 events, exactly one `when`, at least one `then` or `never`. The event now
goes from the outside of the tree, and from every module that sends it, over the lines to its receivers, through the levels
as `designfit` reads them. What a module may give on it goes on in the same way.

| Verdict | Means |
|---|---|
| `UNKNOWN` | the example names an event that the design does not have, or a field that the event does not have. They are named in the order of the example, and nothing was followed. An event without any row of fields has not said its fields; they are not compared |
| `UNFINISHED` | more than 1,024 steps. Nothing else is said |
| `STUCK` | an expected event is given by nobody, or no module takes the event now |
| `POSSIBLE` | every expected event may be given; with only `never`, the event now is taken |

A step is one event of one module on its way to one receiver, or to none. The answer also has:

- `expected`: for each `then`, in the order of the example, the shortest way as modules with the event each one took; the
  last one gives the expected event. A way of length 0: nobody gives it. `missing` counts these. The event now does not
  count as given. Of two ways of the same length, the one with the smaller event, then the smaller name, is told.
- `last`: the module that was reached last, the farthest one. `DESIGNFIT_NONE`: no module was reached.
- `lost`: every hand-over that found no receiver: the module, the event, and as `partner` the part that does not have it.
  Module `NONE` is the world outside the tree, partner `NONE` means that no line says where the event goes. An event can be
  lost although the example is possible.
- `forbidden`: a `never` event that may come, with each module that may give it. This is a warning: the module must decide
  it. The same event may stand in `then` with other values.
- `ring`: an event that comes back to the module that took it, and no module of the way touches the outside. The one with
  the smallest event, then the smallest name. It stands beside the verdict, because a ring may lie beside the way.

`designpath_find_gaps` follows up to 2,048 examples and lists every module that none of them reaches and every rule without
an example. A module that takes no event is passed when it sends the event now. `left_out` counts the examples that were
unknown or unfinished: they pass no module, so with them the list of modules can be too long.

Modules are named by the number the caller gives to their name, never by their place, so **the order of parts, lines and
gives changes nothing**. Lists name 64 and count all. Both functions answer `false` when the figures name nothing: too many,
a place that does not exist, a name or a rule twice, an example for a rule that is not there. The room of the caller has
about 60 KB, an answer about 15 KB.
