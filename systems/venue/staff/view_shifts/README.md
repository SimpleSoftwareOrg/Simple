# staff.view_shifts

The view module of Venue's `staff` shift tools (`plan/wave5/port.md` 4.1, 4.5 and the T612d row of 11.2; `plan/wave5/host.md`
5.2 to 5.4 its shape; D35, D43): it turns the one closing record `staff.answered_shifts` into the bytes a client gets, as one
`call.reply` of rows (`lib/view/rows`), with every reply text of the old `shifttool` (`systems/club/staff/shifttool`). It is built
against what `ask_shifts` (T612c), `assign` (T612b) and `shifts` (T612a) put in `staff.answered_shifts`; the reading of that
record is below, because the catalog gives only names and ranges.

| Part | Content |
|---|---|
| module name | `staff.view_shifts`; descriptor `view_shifts_module` (`src/view_shifts_glue.c`) |
| handles | `staff.answered_shifts` (`STAFF_ANSWERED_SHIFTS`, with its tail: the argument error text) |
| emits | `call.reply` (`STAFF_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `staff.roster` (`shifts_roster`, through the selectors of `shifts`), `venue.calendar`, `venue.people` |
| state, selector | none; the module is pure |
| scratch | `view_shifts_scratch` (about 81 KB): 128 events of a listing at a time, the 704 shifts of a person, one event's view, the series and calendar pointers, the walk of a person list |

The tool is `call.ticket.tool` (`STAFF_TOOL_*`, the first ten rows of `staff_tool_table`). "Now" is the answer's admission time,
`head->time_us` in whole seconds (D11, 4.10); an unknown time (`INT64_MIN`) counts as the epoch. The module counts no deadline.

## What the answer carries

| Field | Meaning for this view |
|---|---|
| `outcome` | `READ` for the four listing tools, `CHANGED`, `UNCHANGED`, `REFUSED` for the writing tools (`UNCHANGED` is not an outcome of `add_shift` and `remove_shift`), `BAD_ARGUMENTS` for any tool |
| tail | with `BAD_ARGUMENTS` the error text of the ask, without a line end: the view writes it as a masked text (tag 8, rule `ROWS_MASK_QUESTION`: each byte below 0x20 and 0x7F is a `?`, `shifttool_put_shown`) and adds `\n`; the ask cuts an echoed value to 64 bytes at a character boundary |
| `event` | the event of the call (`list_shifts` with `target` event; every write tool) |
| `series` | the series of `set_default_shifts` and `list_default_shifts` (chosen) |
| `position`, `slot` | the shift of the call; for `add_shift` the slot the new shift got; for a refusal the pair the rejection names |
| `person` | the person the text names: assigned, put on an added shift (0 for none), unassigned (the person who held the shift), the person of a refusal (as `staff.shifts_rejected` carries it: the holder of `TAKEN`, the person of `TWICE` and `NO_PERSON`); for `list_shifts` the person asked for (0 for none) |
| `reason` | the reason of a refusal (`STAFF_SHIFT_REASON_*`) |
| `target` | `list_shifts`: none (the default week of the admission time, or with `person` the upcoming shifts), event, one night (`from_night` = `to_night`), range (`from_night` to `to_night`, at most 31 nights); `list_default_shifts`: none lists every series, any other target lists the series in `series` |
| `offset` | the offset of a listing |
| `note_outcome`, `note_reason` | the note line of `assign_shift` and `add_shift`: none and unchanged write nothing, set, cleared, refused with `note_reason`, any value past the last is the old text 338 |
| `holder` | `set_position` with `CHANGED`: not 0 when the position is new (`Added position` against `Changed position`) |
| `call.ticket.person` | `my_shifts` lists this person |

### What is not in the catalog's reading

`staff.answered_shifts` as `shifts` (T612a) builds it does not say whether `put_position` made a new position or changed one, and
the old text differs (`Added position` and `Changed position`). This view reads `holder` for it, so `shifts` or `ask_shifts` must
set it; until one does every `CHANGED` reads `Changed position`. Reported to the lead (final message of T612d).

## Texts

Every text of `shifttool` is written as it was: the head lines (`Assigned ...`, `Unassigned ...`, `Unchanged: ...`, `Added ...`,
`Removed ...`, `Set the default shifts of ...`, `Cleared ...`, `Added position ...`), the note line, the event block (header, one
line per shift with times, person or `OPEN`, pay, note, `added` or `kept`, or `no shifts`; `no times` for an orphan), the person
lines with `overlaps`, the `Overlap:` lines, the default blocks, the position lines, the planned-events count with `Kept outside the
set:`, the full-store warning, and the `More not shown: ... call again with offset N.` closing lines. A refusal is `Refused: ` and
the old text of its reason (`shifttool_put_reason`); an unknown reason is `the command was malformed.`. Names of people, events,
series, positions and notes are written as they are (`rows_text`), as `shifttool` wrote them; only the argument error text goes
through the masked cell (`user_texts_are_written_as_shifttool_wrote_them`).

In the rows of `shifts.mine`, not in the text, an event name that fills its field (and so may be cut) ends after its last whole word, with
`…`; with no blank, after its last whole letter. A name that ends exactly at the length of the field cannot be told from a cut one and is
shortened too. ` (cancelled)` stands behind it. The note about an overlap names the other event the same way.

Budget: 24,000 bytes less 256 (`SHIFTTOOL_TRAILER_RESERVE`): an item whose lines bring the text above 23,744 bytes is dropped
(`rows_restore`) and the closing line names how many are left and the offset to ask for.

What is broken: a `text_bytes` unlike the tail's length; a tool above 9; an outcome a tool cannot give; `BAD_ARGUMENTS` with no
tail; a `list_shifts` that names an event nobody knows, an event with a person, nights outside 0 to 84,005, one night with two
nights, a range of more than 31 nights or backwards; `my_shifts` for a caller 0; a `set_position` for a position the roster does
not hold; a missing selector or scratch. These come only from a stored record (ruling T3); the reply is still given so the call
ends: `the staff data is not available` for the four listing tools, `the change could not be recorded` for the others (accepted
differences 1 and 2 of `port.md` 6.4; `add_shift` and `remove_shift` answered `UNCHANGED` are the old "not recorded").
Text 338 (`Note not set: the change could not be recorded.`) is the note line for a `note_outcome` past the last value
(`a_note_that_could_not_be_recorded_is_told_so`); no live chain reaches it.

Values from state and from the answer are checked before use (T1, D41): nights are clamped to 0 to 84,005 for text and compared
in 64 bits, offsets are compared as unsigned, the stored counts of the roster, the calendar and the people are read through
the selectors, which bound them.

## Files

| File | Content |
|---|---|
| `view_shifts.h` | shapes, keys, limits, the scratch type, the descriptor |
| `src/view_shifts_on.c` | the handler, the plan (which fill, error or not), the arguments that must hold |
| `src/view_shifts_text.c`, `src/view_shifts_reason.c` | money, times, uuids, names, the refusal texts, the note line, the argument and broken replies |
| `src/view_shifts_block.c` | the event block, the person line, the default block, the position line, the budget loop |
| `src/view_shifts_list.c`, `src/view_shifts_person.c` | `list_shifts` and `my_shifts`: events, people, overlaps |
| `src/view_shifts_write.c`, `src/view_shifts_defaults.c`, `src/view_shifts_position.c` | the writing tools, the default sets with their followers, the positions |
| `src/view_shifts_glue.h`, `src/view_shifts_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function |
| `tests/view_shifts_bench*.c`, `.h` | the bench: the kit with `shifts` as the owner of `staff.roster`, stand-ins for `venue.calendar` and `venue.people`, staged states, a direct harness |
| `tests/view_shifts_*_test.c` | the ported cases of `shifttool_list`, `_person`, `_assign`, `_add`, `_position`, `_defaults`, `_freeze`, `_budget`, `_capacity` tests with their names and texts, the refusal table, `user_texts_are_written_as_shifttool_wrote_them`, stored answers no tool gives, the descriptor, many (a series with more than 64 events to come) |
| `tests/view_shifts_model*.c`, `.h`, `tests/view_shifts_fuzz.c` | the model in standard C and the fuzz target (below) |

## Old cases not ported here

The argument cases (`shifttool_args_test`, `_time_test`, the argument half of `_repeat_test`), the table cases (`shifttool_table_test`:
the catalog's rows, T610a), the replay cases (`shifttool_replay_test`: the converter, T617a) and the context and binding cases
belong to `ask_shifts`, the catalog and the converter. The state refusals of `shifttool_capacity_test` are ported as the texts of
their reasons (`shifts` and `assign` decide them).

## The fuzz target

`view_shifts_fuzz` builds a roster, a calendar and a people list from the input (positions, series with defaults, events with
odd names, brands and statuses, rows with extreme values folded as stored records first, notes, frozen events, stored counts past
the arrays, a full store), then an answer with any tool, outcome, reason, position, slot, person, target, night, offset, note
outcome, a tail and a text length that may disagree. Three inputs in four call the handler directly; one in four also goes through
the kit. Every reply is compared byte for byte with `tests/view_shifts_model*.c`, a model in standard C written from the old
behaviour with its own text builder. The model does not call the module under test; it reads the derived data of the other
module (`shifts_view`, `shifts_events_between`, `shifts_of_person`, `shifts_event_of`, the selectors of `venue.calendar` and
`venue.people`), which `shifts` proves with its own tests and fuzz.

## Named columns for a screen

`view_shifts_mine_collect` writes the rows of `shifts.mine` for a screen (`lib/view/rows`, "Rows as data"), from the person,
the state and the time it is given; the columns are `view_shifts_mine_table`: `event` (the event's id), `title`,
`day_words` ("Tonight, Fri 4 Dec"; `words_near_span` with the start and end of the event), `time_words`
("21:00 to 06:00"), `position`, `id` (event, position and slot with dots), `night` (the day of the event's start, a day beginning at
07:00), `start` and `end` (minutes after local midnight), `state` (`planned`, `cancelled`, `gone`), `overlap`, `to` (`night:<day>`),
`work_words` ("You work: barman, 21:00 to 06:00") and a list `notes` with the sentences on a cancelled or gone event and on an
overlap. An event that is gone has no `to`, and one that was removed before it started has no `night`, `start` or `end`. Every column is of the open class; pay and notes on a shift are
neither a column nor a byte of the rows. A cancelled event says so in its title as well.

With `from_night` and `to_night` both 0 the rows are the shifts from now on, in the order of `my_shifts`. Else they are those of the
events of these nights (an event has one fixed night, the day of its start in the calendar, a day beginning at 07:00), and the shifts of events that were
removed before they started, whose night nobody knows any more: they stand in every such answer. An event moved in the calendar after it began stands on its new night; the words of its shift keep the
hours that were worked. False when `from_night` is after `to_night`, when they are more than 62 nights, or outside 0 to 84005, and
for person 0. It writes at most `rows` of them and counts the rest (`rows_rest`).

A night that still runs after 07:00 is no longer "tonight", and a question for the new night has neither its event nor its shift.
Whoever shows tonight finds it with the reads that ask for no night: `calendar.upcoming`, and here `from_night` and `to_night` both 0.
`earlier` adds the shifts that are not over and whose event began before `from_night`, ahead of the others. `VIEW_SHIFTS_EARLIER_RUNNING` adds all of
them. `VIEW_SHIFTS_EARLIER_UNTOLD` adds those a list of tonight's events does not tell: of an event that was removed, or, from a night before the one
shown, of one that is not published or has ended before its shift. With either of them `day_words` of a shift that runs since a night before the one
shown is "Still running, until 09:00".
`names_lost` asks for the night of a shift whose event was removed before it started. The roster keeps the times of that event: `day_words` and
`night` then name its night, `time_words` stays "no times", because the hours came from the event's series. It stands behind the others by night, only
in the nights asked for, and never when that night is over. Without `names_lost` such a shift is "(no date)" and stands in every answer, as before.

What a read computes. Without `overlaps` (the read of the first page today) it walks the roster once for the person's shifts and once
for events that are gone, and writes each row from those; there is no search for overlaps, no `overlap` cell and no sentence on an
overlap. A look that shows `overlap` or `notes` gives a workspace in `overlaps`; the read then walks the roster one time more, once
for all rows together, and compares each row with what that walk found. It is a fill of its own: the text of `my_shifts`
is not touched.
