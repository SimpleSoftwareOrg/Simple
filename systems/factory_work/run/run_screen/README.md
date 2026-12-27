# run.screen

The run screen's module of the `run` subsystem of the `factory` system (#294, #302, #309). It is pure: no I/O, no allocation. It
decides nothing: a press becomes `run.asked` in `screen.run`, and `run.order` answers it. What a run is doing is in
`run.ledger`; this module keeps only what the ledger has not: selector `run.screen` (64,944 bytes) with the screen's run, the last
48 lines of the stderr of the run it follows, the rows of its patch (whole lines, at most 2,048 bytes), the last refused press, the time of the last
tick, the open part of a patch or of the agent's words, and the
notes of the four newest follow-ups, and the protected files of the four newest patches.

| Handles | Emits | When |
|---|---|---|
| `run.answered` | `clock.wake` | a start or a retry was taken, or the age of the issue list changes sooner than the pending wake |
| `run.issues.listed` | `clock.wake` after 60 s | the list says how old it is |
| `proc.output_stored` | `clock.wake {1, 0}` | a stderr chunk of the followed run was stored |
| `clock.tick` | `run.output.wanted` (at most 48 lines from the next unseen one, or the last 48), `clock.wake` 1 s after the tick | `run.output` knows more stderr lines than the screen holds |
| `clock.tick` | `clock.wake` 10 s after the tick | nothing new, and the agent of a live run has not ended: the seconds move |
| `clock.tick` | `clock.wake` when the list is 1, 5, 15 or 60 minutes old | the list is younger than an hour: at most four wakes for one reading, none after |
| `run.show.asked` | `run.output.wanted` (the last 48 lines of the run followed from now on), `clock.wake` after 1 s | the press changes which run is followed; only the wake when an open page of another run's log gives way to a part that is still to be read |
| `run.show.asked` (`what` 4) | `clock.wake` after 1 s | the next tick begins the minutes of the disk page |
| `clock.tick` | `clock.wake` 60 s after the tick | the disk page is open: its ages move; closed, it asks for nothing |
| `rt.started` | `clock.wake` | one of the wakes above |
| `run.show.asked` (`what` 2) | `run.show.read` with the hash and size of the run's ledger row, `source` 1 | the run has a stored patch |
| `run.show.asked` (`what` 3) | `run.said.read` with the hashes of the stored words and the report, `source` 1 | the run has one of them |
| `run.said.read` (`source` 1) | `run.show.part` (`what` 3) | always; without text when nothing can be read |
| `run.show.asked` (`what` 5) | `run.show.part` (`what` 5) with the kept note | the run follows another; without text when the note is not shown |
| `run.follows` | nothing | the fold keeps the note |
| `run.brief.failed` | nothing | the scan refused a note or could not check it: the fold drops it and empties its open page |
| `run.show.read` (`source` 1) | `run.show.part` | always; without text when the store has no blob of that hash and size |

Folds: `run.answered` (a taken start or retry begins the run and clears the log; a taken stop marks it as stopping; an answer to
the screen, `source` 1, is kept when it is a refusal and cleared when it is not; answers to tools are not shown),
`run.patch.ready` (the rows), `run.output.window` (only the followed run, stderr), `run.show.part` (opens that part in place of the log), `run.show.asked`
(`what` 1 goes back to the log, with a run number it opens the page of that run's log; a new run closes a patch and that page; `what` 4 opens the disk page, which a new run leaves open), and the clock records. Reads: `run.screen`,
`run.output` and `run.ledger`.

**Of the streams only stream 2, stderr, is ever shown.** The agent's stdout can hold the model key; only its last message and its
commands are shown, taken out and checked for the key by a program of the host (`../run_said`). As a second guard the appender puts stars over
whatever `hide_step` calls hidden, judged on the whole line before it is cut into pieces: the screen and `factory_log` hide the same words.

**The followed run** (`run_screen_followed`) is the newest one, or the run whose log page is open. Only its lines are held: when it
changes, the held lines go and the last 48 of the other run are asked for. An answer reads at most two stored pieces, and an agent
that prints now and then leaves one line or a few in each. So one look asks up to six times (`RUN_SCREEN_ASKS`), each time from
where the answer before it ends (`run_output_next`): the 48 lines come oldest first, up to twelve pieces at once and twelve
more every second. As long as lines are missing at the end and fewer than 48 are held, the page
and the card say "Reading the log: 12 of 48 lines"; a run that only prints faster than it is read is not called that.

Apart from that change, asking only on ticks makes the screen look at most once a second. A window that starts after the held lines (more than 48 new
lines, or lines the output index evicted) restarts the held lines there. An empty window that is not `whole` is skipped. A line
that a later chunk continues is shown up to the end of its first chunk only.

No action's context may hold a value that changes by itself while a run works or a page is reloaded (a time, a count, the
facts), or the window refuses the press ("Not sent: the page has just changed", jui#1447). A context names the thing, never
its state: the row's `id`, the typed `/issue`, `/minutes`, `/steps`, and on the patch page `/patch/run`, `/patch/back`,
`/patch/next`, `/patch/what`. `run_names_test` holds every action of the parts to this list. Publish names the run only: that
the shown patch is still the checked one is the server's check, not the window's.

The card's buttons stand right under the run's phase, time and issue, none of which changes its number of lines while the run
works; what does (tokens, how much of the log is read, the reason it ended, the words about it) comes below them. On the log
page the buttons come first too, then the facts and the note, which appears, changes and goes, then the log; Close stands
before Stop, so that it does not take the place of Stop when the run ends.

## The look (`run_screen_look.h`)

`run_screen_render` draws surface `run` (basic catalog) from a `run_screen_sight`: the states of `run.screen`, `run.ledger`,
`run.issues` and `run.disk`, each of which may be NULL. The run on screen is the newest of the ledger, which is also the one the card's buttons mean. Start, the issue list and Retry are off only while every place is taken (`run_ledger_limit`).
`RUN_SCREEN_COMPS`, `_PROPS`, `_DATA` and `_TEXT` are the room a surface needs.

The components and their fixed properties are the table of `../run_parts`.

`sight.front` names a component that a page around this one draws itself; it stands in `root` instead of `run_page` while no patch, log, report or disk
page is open (`run_screen_in_front`). NULL draws the page as it is.

`run_screen_say_first(into, stored)` writes the first sentence of a stored agent's report, and the second one too when the first is shorter
than 40 bytes ("Done.", "Not done."), with a full stop between them when the first has none: no heading and no table, of a link only its words, at most about 240 bytes. Keys and paths are looked for in the
whole message, before a sentence is cut out of it. Known limit: a heading is skipped, so what only a heading says ("## Not met") is not in the sentence. Nothing for a report without a message.

The page is a card, for a margin at the window's edge; the current run is a card of its own inside it. From the top: the other
run's row, the run's card, then the heading with the form, the open issues and the earlier runs; what comes and goes stands below, so
neither the row nor the card's buttons move when the form comes back. All components are always
sent; what the page, the run's card and its body hold (`src/run_screen_page.c`) follows the run, so a text with nothing to say takes
no room: no card before the first run, no form and no issue list while no further run may start, no file list without files. The free height goes to the
issue list and the run's card, one part to two, and one to four while no further run may start (as many
runs work as the setting allows): then the form and the issue list are gone, one line says why, and the log has the room. The colour of the state and which button is the main one follow the run as well.

| Part | Data |
|---|---|
| Issue number, Minutes, Steps, Start, Reload issues | `/issue`, `/minutes`, `/steps` (the client's; an empty limit is the default), `/active`, `/asking` |
| Beside the heading: the free space of the watched place nearest to its limit, with a sign (a dot, a warning, below the limit) and, in trouble, the words `Getting low:` or `Low space:`, and Disks. Without a figure (no watch, nothing read yet) only the button is there | `/free` |
| Issue list, a Start button per row; its accessible name has the number ("Start 584") | `/listing` (how many, or why not), `/issues` (`{"id", "t"}`) |
| The run: its state as a coloured heading, its time, issue with its title (at most 80 bytes; 40 in "Earlier runs") and tokens | `/phase`, `/time`, `/facts` |
| Why a button is off, the last refused press | `/why`, `/answer` |
| A second run at work (the run that works and is not the card's): one row above the card, there from the start of the card's run until the next start, also when its run has ended meanwhile: it then says how the run ended and its Stop is grey, so the card and its buttons stay where they are; in a Column so that no scroll bar lies over its button, with its state, time and one Stop, "Stop run N", grey when it cannot be pressed; a run whose container cannot be removed says that instead of its state and time, in the card's words; Log opens the page of its log. A Start refused because of that run says "run N's container is stuck". Publishing and discarding stay in "Earlier runs": a run at work is in the row only, one that has ended is in the list, also while its row still stands; no action is in both. As long as the row stands the card's button says "Stop run N" too | `/other`: `{"id", "t", "stop": [{"id", "on"}]}`, `/stop` |
| Stop, Publish, Patch, Agent says, Retry, Discard: only those that can be pressed now (and a grey Stop, see Buttons), and no row without one | `/can/stop`, `/can/publish`, `/can/discard`, `/can/retry`, `/stopping` |
| Earlier runs: 5 of the runs other than the newest and other than a second one still at work (a run that is being published or discarded always has one of the 5), first those with a good patch that no publish refused for good (`run_ledger_worth_a_look`), then the rest, the newest first in both, and a last line that says how many more can be published; each a line and its buttons, whose accessible names have the run ("Publish 990") | `/earlier`: `{"t", "publish", "drop", "discard", "retry"}`, each of the last four an array with the run or empty |
| Patch, on the card | `/can/patch` |
| Agent says, on the card | `/can/said` |
| The patch page and the agent's page, see below | `/patch`: `{"run", "title", "facts", "note", "back", "next", "words", "what", "name", "chain", "held", "publish", "earlier", "later", "said", "patch", "stop"}`, or `{}` |
| Another try with a note, see below | `/again`: `{}`, a map of typed texts that only the window writes; `/nav`: `{"route", "stack"}`, which side of the page is open. Both are sent once |
| The disk page, see below | `/disk`: the object of `../disk_page`, or `{}` while the page is closed |
| Log | a `LogView` of the JUI log catalog, at most 40 lines shown |
| Result | `/result` (with whether there is a report and, with a report and a stored patch, how many Done-when items the agent calls met), `/pull` (with its address: JUI opens no links; ", conflicts with main" while it is open), `/files` (8 rows, then how many more) |

Actions: `start {"issue", "minutes", "steps"}` (a Start in the list takes the two limits of the form too), `stop`, `publish`, `discard` and `retry` with `{"run"}`, `issues`; `again {"run", "patch", "note"}` (another try from this patch, `patch` the 64 hex digits of its hash); `patch {"run", "part", "what"}` (`what` 2 or none the patch, 3 the agent's words), `disks` and `log` (with `{"run"}` it opens that run's log, without it closes the open page), which change only what is shown. `/run` is the id of the run the card
shows, as text; a button sends it back, so a press never hits a run that started after the drawing. All texts are in `../run_say` and
`../run_words`, with a sentence for every reason and verdict.
A run that ended without a usable patch is never "Ready": its heading says how it ended (`run_ledger_ending`), and `/why` what
Retry and Discard do. A run with a good patch whose agent did not end with success (`run_ledger_unfinished`) is never "Ready" either:
its heading is "Not finished: the agent ran out of time". It has no check mark, and Publish works but is not the blue button.
Where nobody decided that the agent ends (`run_ledger_cut_off`: lost, killed, ended by a signal or with an exit code from 129 to
192, or with docker's 125), the work may be half done: Publish is not offered and a press of it is refused; Patch, Retry and Discard stay.
A run whose agent never started counts the same (`run_ledger_never_started`: the start was refused, the exit code is 69 or 75, or it is
125 and the agent's output was read and holds no command and no message): its heading is "Not finished: the agent did not start". Its patch
is as hard to lose as any good one: Discard opens the patch page, and the server asks for that page (`run_ledger_worth_a_look`). An issue's title comes from outside: it is data, never a
template. Bytes of a file name outside printable ASCII are shown as `?`.

**The log page.** "Log" in the row of the other run at work opens "Log of run N" in the place of the patch page: the run's state and
time, its facts as on its card, the log with its end followed, Stop and Close. Words are hidden as on the card. While the newest run
works the page says that its log is not followed, and `factory_log` says it too. When the page's run ends the page stays, says how it
ended and has only Close: publishing is done on the patch page. A new start closes it.

**The patch page.** A person who publishes sees what goes out. `Patch` puts a page in place of the heading (its room is needed), the form, the lists and
the run's card: the run and its state, the first 8 digits of the patch's hash (the card says the same ones), the size, which part this is, and the
rows of `../patch_page` in the same `LogView`, here without a line limit, from the top, and with added and removed lines in colour (`diff`; a window that
does not know it shows one colour). The bytes are those of the stored blob that a publish sends, never of a work directory. Above the rows:

- the title the pull request will get, by the same function and from the same issue list as a publish;
- how many places of the patch look like a key or a path of this machine, and in which lines: nothing on this page is hidden by stars,
  because it becomes public;
- or that the stored patch is missing or does not match the hash: then there is no text, and Publish is off.

A run whose agent ended with exit code 69 and an empty patch says what to do: the agent's way out does not answer. `factory-agent` ends with 69 only
for that. The sentence names `mvp.sh start`, the script of our installation that starts the server, the window and the way out; what already runs is
left alone, so another run goes on. Exit code 75 with an empty patch says that the hour's requests are used up and when to try again;
`factory-agent` passes on a 75 or 69 of the agent itself as 1.

A run whose publish was refused for good keeps its patch page. The line below the facts then starts with "Publish is off for good:"
and the reason, and the facts no longer ask for all parts to be opened. The same line says it when the agent was cut off ("Publish is off: ..."). After a publish that failed and can be tried again, the same line
says what the card says, "Publishing failed:" and the reason, and "Publish is still possible.", for an earlier run too. It goes with the next try.

Publish on this page names the page's run. It is on only when every part has been opened, first to last (`read` counts them; until then
the page says "Part 1 of 3, 1 shown"; nobody knows whether an open part was read, the count belongs to the module, so all windows share it, and
`run.order` checks it on a press; the tool `factory_publish` does not use this page), and the page's hash and size are those of that run's ledger row, and that run can be published. It is the only
button that publishes: "Publish…" on the card and in the list of earlier runs opens this page. A part has at most 240 rows of 66 bytes and 8,000 bytes: `jui-linux` keeps 256 lines
and 8,192 bytes of one log. Its log view draws rows for at most 6,144 bytes of the frame's 8 KiB (`log_text_most` in JUI's
`packages/log/src/parts.h`; a row it has to cut counts twice), and fewer rows if there is no more room; every row stays reachable. So
2,048 bytes are left for all other words of the page and the log's own "Jump to end" (a part has fewer lines and bytes than a log keeps, so no
line is dropped or counted as dropped), with every field at its limit and a title of 200 bytes: `run_room_test`, which counts
1,603 in all, more than is ever drawn: the lines and the field are two sides of one page. The side with the field alone counts 1,515, with
the 1,024 bytes that JUI's field holds at most. It counts every word once, as the window does (measured in `jui-linux` before "Discard for good" was there: 794 bytes), and a button's label three times. In a window
from 684 pixels wide on, every row of this page and of the agent's page is drawn to its end (measured in `jui-linux` at scale 1, both themes: 68 columns
at 700 pixels; a row of 66 bytes has at most 66 columns). A narrower window ends a long row with "…", and what is missing is not on the page. The count of opened parts belongs to the page, not to a window: a window opened later starts
with what was already opened. It ends with the program: where a part ends depends on the build, so after a start (`rt.started`) no part counts as
opened, Publish is off, and the page says "0 shown: open the patch again."

**Another try with a note.** "Try again with a note" stands before Close while the patch can be gone on from: the text of the patch is there,
`run_ledger_may_follow`, fewer than three tries in a row, and no run at work on it. It puts a second side of the same page in place of the lines
and of the row below the patch: the field, one sentence about where the note goes, "Start again with this note" and "Back"; the rows of the patch stay
in view below. Publish and Discard are never beside a note that is half written. The switch happens in the window (`NavHost` of JUI's `nav` catalog,
twice, both on `/nav/route`), so no press of another window opens or closes the field.

A typed text belongs to one run. The field's path is `/again/<run>-<n>`, `n` the newest follow-up that a press in a window started, or 0, and the
button sends the text of that path with the run and the hash it was drawn with. So the field of another run is another field, and after a press
that was taken the field is empty, in every window: a note that was sent does not wait for a second press. In every other case the text stays: a
follow-up the tool started, a discard, another run in the page. While no try can start the field stays open, the button is off and `/patch/held` says why.
The server never writes to `/again`: a new part, a log line, an answer and a new state leave
the text alone. The label says how much the field takes, 500 letters; the event and the tool take more. An empty note, or one of spaces, keeps the
button off with "Write a note first"; one of invisible characters alone is refused by `run.order`: "a value was not allowed".

One line under the facts says where the run stands, the first of these that holds: a run is at work on this patch (then Publish is off, and `run.order`
refuses it too), a run that went on from it at any remove is published, publishing or still at work (Publish is off then too), a run went on from it, three tries were made, it went on from another run itself.

The answer to such a press has the verb retry. `again` in the selector tells the two apart: the ask of the window sets it, the next answer to
a retry settles it, an answer to another press leaves it, and a start of the program forgets an ask without an answer. Only this answer stands beside the
field too, as "Trying again from run N was refused: ..." (`again_run`, because a busy answer names the run in the way); an answer to another press
stands with the lines. A plain Retry keeps its run in `again_run` too, so a refusal can tell issue 12 of one project from issue 12 of another. On a patch page a refusal stands only when it is about that run: a refused note, Publish or Discard of run A is not shown on the
page of run B. A refused Start, which is about no run, stands on any page. The field needs a window with `NavHost` and with
typed texts counted once: JUI 46d8aa0b or newer.

**The agent's page.** "Agent says", on the card and on the patch page, opens the rows of `../said_page` in the same place: the checks the
agent claims and whether a pull request says so or will, its last message, and the commands it ran. The page calls all of it the agent's words,
not checked by the factory, and has no Publish; "Patch" goes back. The parts of the patch already opened stay counted. The patch page
says in one line what the agent left (`run_tools_say_said`) and, while a publish is possible or runs, that its claimed checks go public.

**The note.** A run that follows another (from the screen or from `factory_run_again`) has a `Note` button on its card and on its patch
page, and `Note` opens "Note sent for run N": the words the follow-up was started with, keys hidden. The fold keeps them from
`run.follows`, so a replay of an older log has them too: the four newest runs, at most 1,024 bytes each, a longer one ends in "...".
An older one says "The note is no longer kept.". A note that the scan for keys refused, or could not check, is not shown and the page says
which of the two, also when the page stood open as the scan refused it (the fold then drops the text); a run that failed
for another reason before its agent started shows it. "Retry" starts a run from scratch: no parent, no note, no button. The card of a failed follow-up says so ("Retry starts from
scratch, without the note."), and while the run it came from can still be continued also where to send the note again. Not after
the three clone failures that say "start the issue again": a note from the same patch would fail the same way. No tool answer, commit message or pull
request holds the note.

**The disk page.** "Disks" puts a page in place of the heading, the form, the lists and the run's card: what the watch does, a line for every
watched place, the largest folders, and those that a fixed rule calls garbage, with the rule. It only shows: nothing can be deleted there. The
words and their limits are in `../disk_page`. With the watch off the page has its one sentence and no old figure. A part with nothing to
say is not there: no list before the first size, no garbage rows without garbage. "Close" goes back. A run that starts
meanwhile leaves the page open, and the opened parts of a patch stay counted. Opening and closing count for the second of "A page that just
moved". An older build drops `what` 4 and shows the page it showed before.
While the page is open it asks for a tick a minute, also with no window connected and after a restart: 1,440 ticks a day in the log until
somebody closes it.

**Buttons.** The card's buttons stand directly below its heading, before the refused press, the result, the pull request and the reason
why a button is off: they are in view on a low window, and they keep their place when a run ends and those
texts come. A button that cannot work is not there. If Publish is missing for a reason a person can act on, `/why` says it, or on the patch
page the facts ("Publish needs all") or the note. Retry and Discard act at once, so neither comes to the place of another button: Discard is
the last one of the card, and when Retry or Discard would be the first one (a run that ended without a patch and without words), a grey Stop
stands before it. On a page of several parts "Previous part" and "Next part" stay, also at the ends. Publish stands below the patch, at the
left edge of the row of "Discard for good", so the decision comes after what it is about. In a low window that can be the place of
a button of the card, and a patch of one part counts as opened as soon as its page is there. So the place does not protect; a rule does:
`run.order` refuses a press on Publish or "Discard for good" within one second after the page showed the patch, or another part of it. A
double click takes half a second at most. The keyboard: the focus of a button that turns grey goes to the next button, from "Next part" on
the last part to "Agent says" or Close; the focus of a button that goes away is gone, and Enter does nothing. So the grey Stop is a button
of its own (`run_stopped`), or the focus would go from Stop to Retry.

**Discard.** A run whose patch can still be published is never discarded with one press: "Discard…", on the card and in the list, only opens
its patch page, and "Discard for good" stands there below the patch, at the right edge. `run.order` checks it on a press; the tool
`factory_discard` names its run and needs no page. Every other run is discarded at once, and its row stays where it is, without the button.
A discard keeps the stored patch: "Patch" still shows it.

**A page that just moved.** The page moves while somebody points at it: a run starts or ends, a patch page closes, a list turns. So
`run.order` refuses a press in the window on Retry, on "Start again with this note", on Discard and on a Start button of the issue list within one second
(`RUN_SCREEN_LOOK_US`) after one of these, with "... was refused: the page had just changed. Press again.":

- a patch page, the agent's page or the disk page was opened or closed;
- the card shows another run, the second run's row came or went, the rows of "Earlier runs" changed their order or number, or the buttons of
  a run changed (all of these come from the ledger: `run_ledger_places` sums what decides the places, and `moved_us` is the time of the event
  that changed it);
- for a Start button of the list only: the numbers of the issue list changed their order or number (`moved_us` of `run.issues`).

The seconds of a running run, its log and its tokens change nothing, so a run at work holds no button. The refusal's own sentence is not one
of these: a second press more than a second after the first gets through. On a page without a run it stands below the lists, so it moves no
Start button. Stop is never held, a tool names its run and is never held, Start in the form is not held (its number is typed), and Publish
and "Discard for good" keep their rule above. A title or a sentence that wraps into a second line moves what stands below it and starts no
second: the server does not know where the window breaks a line.

**Values first.** The page sends its values before its parts (`a2ui_view_send_data_first`). A window may draw between two messages; with the
parts first every button with a check was there but off for a moment, and a press in it was lost. Between
two messages of a change the old buttons already carry the new values, so a press in that moment can hit the run that has just come to the page:
stop it. It cannot start its issue again or discard it (the second above), and cannot publish or discard a patch that
could be published: `run.order` asks for that run's open patch page, and for the second after it.

**The card's buttons belong to its run.** They come from a list of one item that carries the run (`/card`), so when the card changes to
another run the old buttons are gone, with the focus and a held mouse button: a press or a key reaches only the run the button named. While the
same run stays on the card, the focus stays through its changes of state.

**Row ids.** Every item of a list has an `id`: the issue's number, the run's id, in "Earlier runs" and in its lists of one button, or the place of
a file in the list. A last line that only counts the rest has the id "more". No two items of a list have the same one. A window
that knows ids keeps focus and press with the item, and both are gone with it; one that does not goes by the place.

**Earlier runs.** A row has only the buttons that make sense for its run (`run_ledger_can`; no Retry while no further run may start). JUI has no
property that hides a component, so each button comes from a template over an array of one run or none. A run that failed, or
whose patch was refused, says why in the words of `run.tools`. The list is beside the issue list, so the log loses no height. Files and log are those of the run in the card only.

**Room on the page.** JUI keeps the text of one frame in 8 KiB. `run_room_test` counts what the fullest pages need beside the log and holds it
under 6,144. It counts what is drawn: of a list's data only the texts of its rows, an id or an issue number where a button's name says it, and
"Earlier runs" once. The label of a button counts three times; the windows measured here keep it once. Measured in `jui-linux` (JUI e2fc4c49) with the longest numbers and texts, before the heading had its
free space and its button (29 in the count):

| Page | Counted | 1024x720 | 1600x900 | 2560x3200, everything in view |
|---|---|---|---|---|
| a run whose publish failed, 20 issues | 4,469 | 1,629 | 2,199 | 3,690 |
| earlier runs, 12 issues | 4,820 | 2,044 | 2,994 | 3,864 |
| a second run whose result is collected | 4,917 | 2,076 | 2,955 | 3,996 |
| a second run at work | 4,903 | 2,055 | 2,934 | 3,975 |
| a second run whose container is stuck, and a refused Start | 4,894 | 2,095 | 2,980 | 4,021 |
| the disk page, at most | 5,923 | | | |
| the patch page, of 2,048, before the field came | 1,187 | 912 | 912 | 931 |

The count is never below the window: the smallest distance is 750 bytes on the overview and 256 on the patch page.
An accessible name counts in the window, also of a row that is out of view. A text that is drawn and announced counts once, the same
text at two places twice, and a text that is cut only as far as it is shown.

Text that finds no room is left out, level by level from the top of the tree, so labels inside list rows and buttons go first. Therefore:

- at most 20 issues are listed, beside earlier runs 12, each with its whole title as the list keeps it, at most 120 bytes (the list cuts a longer one, never inside a
  letter, without saying so, therefore a title of 117 bytes or more ends in "..."); any other issue is started by its number, and `/listing` says so;
- the issue list is empty while no further run may start (`run_screen_full`), and `/listing` says so;
- 8 files are listed, with the last 48 bytes of a path;
- a list of children on this screen holds nine (`RUN_SCREEN_CHILDREN_MAX`): the card's row of buttons and the disk page are the longest, with eight.
  Every child counts, also one that is not wanted now. One too many makes the whole page fail to render, in every state, so each test
  of that page sees it and no line goes missing without a word;
- the log sits three columns deep, so it is the last to get room: in a very large window full of text, log lines go missing, never
  a button's label.

## The appender

The log is not in the data model, and neither are the rows of a patch. `run_screen_append` hands the held lines, or the open part of a
patch, to `../viewlog`, which writes the `juiAppendLog` messages from a per-client cursor. A part of a patch counts as another run's log:
opening it, turning to another part and closing it each clear the view first. Its rows go out as they are, because `../patch_page` has
already cut them, and nothing of a patch is hidden. A cursor the caller forgets (a fresh surface, a reset
client) gets the held lines again.
