# A catalog with its lock: the events of a system, their bytes and ranges

Four events of an invented house with eight lamps, the tick and the wake of the clock library, and `lamp_lights`, a state that one
module writes and another reads. Such a type stands beside the catalog, because modules never include each other.

**Use this form** when a system needs a new event. A stored event is read for ever, so its bytes never change:

- A new event goes to the **end** of the list. Every field has a place, a size and, if it is a choice, a range.
- Fields fill the struct without a gap. A gap would get a `reserved` field.

**The usual mistake:** a new event in the middle, next to its relatives, or a changed field. Each kind is a number in old logs.
`the_lock_matches_the_catalog` turns red. Repair the catalog then, not the lock.

A real catalog lies in `systems/SYSTEM/PART/catalog` or `lib/mod/NAME/catalog`. There this command writes the lock, and house
checks compare it with main: `python3 -I -B tools/evlock.py write FOLDER > FOLDER/NAME.lock`. That tool does not look below `tools/`.
The lock here was written from a copy in `systems/example/lamp/catalog`; only the test holds it.
