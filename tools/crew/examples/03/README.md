# A fold and its selector: a state that is computed from events

`lamp.book` keeps the last known state of each lamp. It handles nothing and sends nothing. The fold `lampbook_lights_on_turned`
changes the state for each `lamp.turned`; other modules read it by the name of the selector, `lamp.lights`.

**Use this form** when a handler needs to know what happened before. State comes only from the log, so reading the log again gives the
same bytes. A fold decides nothing, sends nothing, and reads no clock.

**The usual mistake:** the fold trusts the number in the event, because the catalog has a range for it. Ranges hold for new events only.
A stored one may hold any value, and lamp 9 would write behind the array.
`a_stored_lamp_outside_the_house_changes_nothing` turns red without the check.

`src/lampbook_fold.c` is what you think about. `src/lampbook_glue.c` has always the same form: a thunk that copies the bytes, the table
of folds, the selector, the module.
