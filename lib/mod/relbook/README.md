# relbook

`relbook.book` is the pure module that keeps the releases of an application: what is being released, how far it is, who agreed and why it ended. The
events are those of `catalog`; an application places the module as a system of its own. It measures nothing, asks nobody and starts nothing: the
application reads `relbook_share` and serves what stands there.

| Part | Content |
|---|---|
| descriptor | `relbook_module`; the scratch holds one copy of the book, one plan and one declaration |
| `relbook.table` | the names of the figures and of the properties, constant, from the application |
| `relbook.book` | the releases: 24 open, 32 ended, 32 projects, 64 systems, 64 stopped versions |
| `relbook.clock` | the second for which the clock is asked |

## Rules

- **One release runs for each system**, and a system is a project and a name: the same name in two projects is two systems. Releases of one system run
  in the order of the orders; at most 8 wait and 24 are open in the whole book. An order that finds no place is refused, and nothing in the book gives
  way.
- **A release is a project and a number.** Each project counts for itself, and only the next number is taken (`relbook_last` plus one); any other
  higher number is refused (reason 12) and uses up nothing, so no order can bar the later ones. An order that is refused for another reason has used
  its number. A number that was ordered before is answered as known (`result` 7) and changes nothing. The book has a place for each of the 32 projects
  that the book of projects holds; a project keeps its place from its first order on.
- **The person first.** The step `person` begins by itself when the replay is green and the words of the shadow hold. The step after it always waits
  for a person. Silence never counts: no clock event moves it.
- **A yes** names its question, act or press, a person, the coming step of one release and the round. It counts once, and only for this step;
  `yes_wanted` is told once for each step that waits. The step to all users needs an act or a press, at any time; the number of a question is enough
  only when the plan itself says `yes` there. A press on the page of the release counts wherever a question counts, and for the step to all users too:
  until there are passkeys, the word given at the signed-in page is enough. When the person is not known here (`why` 3), no yes helps.
- **From a share to all.** When the share has stood its day, the figures are asked for once. Not worse: it goes to all by itself. Worse, too little
  use, fewer answers than the plan says, or no judgement: it stays and asks, and from then on only a person moves it.
- **No step begins before the checker is ready.** A feature switch has no checker and does not wait for one.
- **Stop and send back** work at every step, during a freeze, and after the end as long as the release is what is live. The version before counts
  again with the same event. When the live release is stopped while the next one runs above it, the running one ends first (reason 14, its version is
  not barred), then the live one; no waiting order begins in between. When the next one already stands at all users, nobody has the version below any
  more: a stop of it bars that version and leaves the good one alone.
- **No stop is without an effect or an answer.** A stop of a release that runs no more bars its version and is answered (`result` 8). Only when the
  book knows no version of this release, or when the stop comes from a person without a name, nothing happens, and the answer says so.
- **A stopped version does not come back by itself.** It needs an order with a yes from after the stop. A way back does not end at it either: when the
  version below was stopped too, the way goes on to the one below that. The book keeps one version below the served one; when it knows no other, the
  last way back leads to the version that the release was ordered from, also when that one is stopped, and the application must bring a new order. The
  numbers of questions, acts and presses are three counts, and only numbers of one kind are compared. Between kinds the order of the events in the
  book decides: at a stop the bar notes for each kind the highest number that the book has seen by then, in any order (a refused one too), in any yes
  (one that did not count too) and in the yes that a stop came with. Only a number above the noted one of its own kind lifts the bar. Example: a
  version ordered by press 5,000,000 is stopped, and the book has seen question 812 and act 900. Then question 813 brings it back; act 900 and press
  5,000,000 do not. A yes that was given before the stop and that the book sees for the first time after it counts as later: the book cannot know
  better, so the application sends no old yes. Waiting orders of the stopped version are refused. When the 65th version is stopped, the oldest is
  forgotten, and from then on a version that is not in the list needs a yes above the numbers of the forgotten bar: it gets stricter, never weaker. A
  plan that ran to its end in the shadow bars nothing.
- **Codes of a later version.** A stored `way` that is not known rests, like the whole program; a stored kind of a yes that is not known lifts no bar;
  stored reasons of a freeze from 8 on share one switch and hold back.
- **An order starts from what is served.** When its turn comes, `old_digest` must be the version that is live, that came back or that was found.
  Otherwise all others would get a stopped version, or lose the live one, without a word of anybody. Such an order ends as refused (reason 9). The
  version that came back keeps the place of its system. Only while nobody has said yet what runs, any version is taken, but never a barred one.
- **What is found live is the truth.** At every start the application says `found_live`. When the book knows this version already, as the live one or
  as one of the two of a running release, no byte changes, and a send back still works. When it is another one, the book takes it as live, without a
  release and without an approval: the next order starts from it, and an order from the version before ends as refused (reason 9). The release that
  was live is over then. A stopped version stays stopped for new orders when it is found. A new system gets a place; without a free place, or with a
  digest of zeros, nothing happens. A found version keeps its place.
- **The starter went back by itself** (`by_whom` 2) from the live release to the version before it: this ends the release like a stop by the guard,
  with its bar, and a release that runs above it ends first. The version that the starter really went back to is served then, also when it was stopped
  before: it stays barred for new orders, and a stop ends it. A running release that dies is ended by its own `stopped`. When the starter went back
  further than to the version before, the found version is served, but the list of ended releases goes on calling the release live, also after its
  `stopped`; its version is barred by that `stopped`.
- **Another version below a running release** is another pair, and a yes counts only for the pair it was given for. The release goes on where it
  stands, and its way back leads to the found version, but a new round begins: an open yes and the judgement are void, the time of the step begins
  again, and the next step waits for a new yes (`why` 6). A yes with the number of an earlier round does not count.
- **The whole program (`way` 3)** is not served yet: such an order ends as refused (reason 10), and nobody reads its plan. What `found_live` does to a
  running release of this way comes with its rules.
- A stop bars a version for new releases. A release of another system that already runs with the same digest goes on: its own guard looks after it.
- **A freeze** holds back new steps and orders. Three reasons are three switches, for each project and for all. A freeze of one project holds back
  only its own releases. When there is no place for one more project, its freeze holds back all, until the same reason is lifted for all
  (`relbook_may_freeze` says so before). An open judgement is void and asked again afterwards.
- One step ends, begins or asks at most 63 times; what is left follows one second later.
- A plan whose last step is `person`, `copy` or `share` stays there until somebody stops it.
- **A restart** folds the same bytes and goes on: questions to the checker are asked again, a `yes_wanted` that is missing is told, one that was told
  is not. A day is counted from the event that began the step. Without a known time no day passes.

The names of figures in a declaration are not checked, those in a plan are. Who may answer a question, comparing addresses, notices and the pages are
not here.

## Tests

`relbook_plan_test`, `relbook_yes_test`, `relbook_good_test`, `relbook_end_test`, `relbook_order_test`, `relbook_project_test`, `relbook_bar_test` and
`relbook_found_test` hold the rules above, `relbook_restart_test` breaks one story after each of its events, `relbook_read_test` the readings.
`relbook_fuzz` sends any events and orders with random plans, and checks after each: the runtime takes the step, so every value that the module writes
is in the range of its entry; nothing more users without a word or a judged day, nothing after a stop, no stopped version begins, one running release
for each system, no step of a frozen project, only the next number is taken, the found version is the served one; and that the log gives the same
bytes again.
