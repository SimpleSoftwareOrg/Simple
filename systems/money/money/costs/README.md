# money.costs

The state of the costs: it folds the facts 32 to 40 of the Money catalog and emits nothing. A fact whose number is not above
the last, that names an unknown line, that does not fit its own lengths or ranges, or that finds its table full changes nothing
and is counted in `n_refused`. The rules that read this state are in `systems/money/money/costs_rules`.

Step A leaves the books of entries and bills empty: no fact fills them yet.

A line keeps the day it was added (`added_day`): the local day of the event's own time. Renaming, ending or giving a rate does
not move it. The stored events do not carry the day and did not change; the state is folded from the log at every start, so
lines added before this field existed get their true day too.
