# served: the list of tools a client sees

`lib/view/served` turns Front's endpoint table (`endpoints_state`, `lib/mod/endpoints/catalog`) into the server view
`mcpwrap` answers from, and translates between a place in that list and a row of the table. It is the one home of the rule which
tools are shown.

The library is pure: no state, no events, no catalog, no I/O, no allocation. The list points into the table's texts, so it
lives as long as the table it was built from does not change.

## The rule (`served_build`)

The caller gives the table, the systems to show (bit `n` for system `n`, 1 to `CALL_SYSTEM_MAX`) and the number of actions it
knows. `SERVED_EVERY_SYSTEM` and `SERVED_EVERY_ACTION` leave nothing out.

1. A tool counts when its row is accepted and has a name, its row number and slot are in range, and its system is asked for.
2. An action counts when its index is below the number of known actions, its row is accepted and has a name, and its family and
   its tool are there. The first row with the name is meant.
3. A tool that two actions name is left out, with both actions. So is a tool that no action names.
4. A family without an action is left out.
5. Tools are sorted by system, slot and row, one toolset per address; families by `order`, then by slot; actions keep the order of
   their rows.
6. A count past the table's rows, or an accepted row with a text outside the table's texts, makes the answer `false` and the
   list empty.

## Places and rows

| Function | From | To |
|---|---|---|
| `served_tool_slot` | toolset and tool in the list | the tool's row, or `SERVED_NO_SLOT` |
| `served_slots_of` | family and action in the list | their rows, or `SERVED_NO_SLOT` |
| `served_places_of` | rows of a family and an action | their places in the list; `false` when the list does not hold them |
| `served_text` | a span | the text; `false` when it lies outside the table's texts |

A name is compared by where its bytes are, not by the bytes, so two rows with the same name stay two rows.

## Tests

`served_build_test` covers each point of the rule, `served_slots_test` the translation. `served_fuzz` builds tables from a few
names that often meet, compares the number of actions with a plain model of the rule and sends every place there and back;
then it damages the table, where a refused list must be empty.
