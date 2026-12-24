# lib/ds/designfit

Do the events of a design fit together: before any code exists it finds events that nobody sends, events that nobody
receives, and parts that contradict each other. Pure functions, no files, no parser, no memory of its own.

`designfit_check` takes a whole tree, up to 64 parts, 1,024 lines and 1,024 gives, and a room of the caller (about 5 KB):

| Type | Content |
|---|---|
| `designfit_part` | the number the caller gives to its name, the place of its parent or none, last level or not, touches the outside or not |
| `designfit_line` | part, event, in or out or only recorded, partner, layout. A partner is a brother or the parent; for a part without a parent `DESIGNFIT_NONE` is the world outside the tree. Layout 0 means "not said" and is not compared |
| `designfit_give` | on this event this part may give that event |

The answer is `false` when the figures name nothing: too many, a place that does not exist, a name twice, the same line
twice. Otherwise the report has the right `count` and names the first 64 findings, ordered by rule, part and event. **The
order of lines and gives changes nothing.**

| Rule | Found when |
|---|---|
| `OWN_ANCESTOR` | a part stands above itself. Then this is no tree, and only this is said |
| `EMPTY` | a part has no line, or it is no last level and has no children |
| `LAST_WITH_CHILDREN` | a part of the last level has children |
| `UPPER_OUTSIDE` | a part above the last level touches the outside. With the rule before it: who touches the outside has no children |
| `NO_SENDER` | an event goes in, and the brother or the edge of the parent named in it does not have it |
| `NO_RECEIVER` | an event goes out, is not only recorded, and the brother or the edge of the parent does not take it |
| `NO_CHILD_TAKES`, `NO_CHILD_SENDS` | an event goes over the edge of a parent and no child carries it |
| `OTHER_LAYOUT` | the two ends of an event have different layouts, also when a part and its parent both only record it |
| `SECOND_SENDER` | two parts without children send the same event, or one sends what also comes from outside the tree. `other` is the first sender, or none for the outside |
| `RING` | an event starts itself again and no step of the way is in a part that touches the outside. The event is the smallest of the ring, the part the one that gives it again; rings with the same smallest event are one finding |

Rings are looked for only in the gives of parts without children, because the parts above repeat them. Whether a give names
an event that the part has, is not looked at.

`designfit_changed` lists the names of the parts whose events differ between two trees, smallest first: a part that is new
or gone, a line that is new, gone or different, and the partner of such a line. Parts are compared by name, not by place.
