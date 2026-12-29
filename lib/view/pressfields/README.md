# pressfields

What an action asks for, read from the one description it already has: the JSON Schema of its tool.
A hint adds only what the schema cannot say (an amount of money, a day, the read a choice comes from, a field the server fills).

`pressfields_describe` gives the fields: name, kind, limits, whether required, choices.
`pressfields_read` takes what a page sent and writes the arguments of the tool, in the order of the schema:

- a string is what a person typed and is read as such; a number in a field for money is whole cents; a list of one is a choice; `null`, `""` and an empty list are "not given";
- `PRESSFIELDS_FAULTS`: one sentence for each field that is missing or outside its limits;
- `PRESSFIELDS_STRANGE`: a field the action does not have, or one that only the server fills. Nothing is read then.

An action with a required field of a kind that no form has (a list, an object) is not described and cannot be opened for pages.
