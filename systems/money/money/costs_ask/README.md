# money.costs_ask

The tools that change the costs: what will be different (the look before the yes), the refusals and
the facts to write. Pure functions; `money.ask_money` calls `costs_ask_plan_tool`, emits the facts first and then the answer.
A call without `confirm` writes nothing and names `seen`, the newest change of what it would change; the yes carries it back.

`set_salaried_person` says who is on a monthly pay. `set_till_day` marks a day with sales and no live event as only the till or
as a night. `kind` takes the name of an event of a series or, where two series
have that name, the first 8 digits of the series id.

A question counts the nights by asking the rules twice, with the stored facts and with the new fact beside them, so there
is no second rule about which fact wins. `take_back` writes a fact in the state withdrawn that names the fact it takes
back in `replaces`; where two stored facts fit, it names them and writes nothing. A `from` more than 400 days ahead is
refused, except to take a fact back.
