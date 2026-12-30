# projects.hold

Answers the actions `hold` and `open` of the family `factory`. Their rows stand in the table of `run.tools`, so the question comes as
`run.call.asked`; `run.tools` leaves these two alone, and this module answers them, because it is the one that reads `projects.book` and writes
`project.held`. Both kinds may cross from one subsystem to another.

- `hold` writes `project.held` with a person as holder (`holder` 1, the hold that people and their agents share): no new run starts in the project, runs at work go on. The argument `reason` (at most 200 bytes) becomes the note of the event. It is not called `note`, because
  `again` has a `note` of another length, and one family has one shape for each argument name, else `tools/list` fails.
- `open` takes back that hold, whoever set it: an agent can lift the hold of a person, and the answer says "no longer held by a person". A hold of the release, of the loop or of a limit stays, and the answer names it.

`writer` is always 2, an agent: these are tool calls, and a call does not say whether a person or an agent stands behind it. `person` is
whose login it was. The value 1, the press of a person, is kept for a button on a page. A call of another caller (0, 4 and above) is left alone.

Nothing is written when an argument is wrong. `run.order` refuses the start in a held project; this module only says it.
