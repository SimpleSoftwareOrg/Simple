# lib/view/layoutwords

An agent arranges the screen of the person who asks: "put cost on the left", and one press undoes it. Pure; all memory belongs to the caller. The
agent understands the sentence; this module takes the lines, `lib/view/layouthistory` keeps the steps.

| Part | Content |
|---|---|
| `layoutwords_show` | the present screen as a text: revision, layout, open and closed panels, every line that can be sent with an example |
| `layoutwords_change` | 1 to 8 lines of `lib/view/layout` and the revision they are meant for; all are done or none |
| `layoutwords_answer` | the result for the agent: what stands where now, or why nothing was changed, with the present screen |
| `layoutwords_note` | the result for the page: `Changed by an agent: Cost at the left, Log closed` |
| `layoutwords_mark` | the words on a moved panel: `moved by an agent, for Ada` |

`show` and `change` are meant as the two tools of an agent.

## Who may change what

- `owner` is the person the screen belongs to, 0 for the standard of everybody; `person` is the one who asks. **Both come from the session of the
  caller, never from the agent.**
- Only the own screen can be changed. The answer for another one says nothing about it. The standard can be shown to everybody.
- For both the answer says: write the lines as a proposal. Making and keeping a proposal is the matter of the caller.
- A line that adds a panel without a row in the table is refused.

## Rules

- **All or none.** A refusal leaves the history as it was, byte for byte, and names the first wrong line.
- **One step.** All lines together are one step of `undo`. The exception is a change of `open` lines only: an open tab is never a step of
  `lib/view/layouthistory`, `step` is then false and each line counts the revision up by one. An `open` among other lines belongs to the step.
- Lines that end where they began are no step (`LAYOUTWORDS_SAME`).
- `undo` and `standard` are presses of the person. As lines they are refused.
- An old revision is refused with the present layout and lists, so the agent can try again at once.

**`moved`** names the panels of the new layout in its order, then the closed ones. A panel is in it when it is new or closed, when its width in tiles
changed (tabs that became tiles too), or when a line that changed something was about it: `move add close tile tiles tabs phone`. Not in it are
neighbours whose place shifts, and panels touched only by `open`, `side` and `share`. A known edge: a panel that goes away and comes back to its place
within one change is in the list when another thing changed too.

## For the page

- Show the note. Put Undo beside it only when `step` is true.
- Put the mark on each panel of `moved` with `LAYOUTWORDS_STANDS`, until the next press of the person.
- Write the answer before the history or the room changes again; it reads both.

A text of `LAYOUTWORDS_SHOW_ROOM` and one of `LAYOUTWORDS_ANSWER_ROOM` bytes hold every screen of 24 rows with titles of up to 48 bytes, also when 16
open panels have no row and come on top of them (4,439 bytes in the test). A function is false when its text did not fit; `note` also when nothing was
changed, `mark` also without a name. The room (2,856 bytes) and the result (672) are too large for the stack.

## Ten sentences

On `left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))`. The lines are tested; whether a model finds them is not.

| A person says | Lines |
|---|---|
| Put cost on the left. | `add cost side left` |
| I do not need the log any more. | `close log` |
| Make the left side smaller. | `side left 200` |
| Hide the runs for now, but keep them. | `side left fold` |
| Show machines and alarms one above the other. | `move machines bottom alarms` |
| Give the alarms more room than the machines. | `share 1 700` |
| Put the log below everything. | `move log side bottom` |
| Small tiles, all visible, the log twice as wide. | `tiles alarms`, `tile log 2` |
| On my phone I want the alarms first. | `phone alarms 0` |
| Swap the log for the queue. | `close log`, `add queue into alarms 1` |

## Tests

| Test | Covers |
|---|---|
| `layoutwords_change_test` | one step, all or none, the revision, whose screen, the number of lines, `open`, the ten sentences |
| `layoutwords_moved_test` | which panels are named, their areas, and which are not |
| `layoutwords_text_test` | every text word for word, each reason, the fullest screen, open panels without a row on top of it, too little room |
| `layoutwords_fuzz` | any lines: a refusal changes nothing, a change is what `lib/view/layout` makes of the lines, `moved` computed a second way |
