# money.costs_enter

The tool `set_cost`: an owner says what one cost line cost on one night or month. Pure functions; `money.ask_money` calls
`costs_enter_plan_tool`, emits the fact `money.costs_entry_set` first and then the answer.

Without `confirm` nothing is written: the answer says what stands there now and from where, what will stand, the change
of the night's costs, and names `seen` (the newest change of the line plus the newest entry of the line) and `amount`.
The yes sends both back. The plan of a look keeps the same in `look` and `entry`,
for a page that asks before it sends the yes. On a line per person and event the look also names `event`, the 8 digits of the event it showed
(and `moved_event`, that of the entry a move takes away): the calendar may move events between the look and the yes
without a change of the line, so a yes that does not name them is refused, and says which event is there now. A taking
back and a move (`moved_from`) name the living entry of the place; one place has at most one. Whether an entry may stand
is `costs_entry_refused` in `costs_rules`, the same function the fold uses. `reason` stays in the log for ever.

For the piece with the bills: a bill at the place wins over an entry, so `after` in `put_after` must then come from the
rules, not from the entry. That piece brings the test for it. No tool writes bills yet.
