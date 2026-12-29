# apps/factory/loop

The loop takes one ticket after the other through the factory without a person beside it: start a run, follow it, have the patch read, publish it, bring
the pull request into the merge queue. It talks to the factory only through the tools a person has too (`apps/factory/launch/factory-call`).

This page is the contract, and `factory-loop` is the program that does it.

## What it does with each ending

| How a run ends | Next | Counts as a failure |
|---|---|---|
| a finished patch | it waits for a reader | no |
| the limit of the agent's account is reached | all starts rest for an hour, then the same ticket again; after 40 times for one ticket it is set aside | only the last time |
| the sign-in of the agent is refused | again after 15 minutes, three times; then the whole loop stops | no |
| the network, the model's service or a program around the run failed | again after 5, 10, 20, 40 and 80 minutes; then the ticket is set aside | only the last time |
| the run ended with 66 before its agent started: an empty patch, no tokens, no command (a part of the machine is missing) | all starts rest for 10 minutes, then the same ticket again; after three such runs, of whichever tickets and with no run between them that reached its agent, the whole loop stops and a person is told; the sixth of one ticket sets it aside, only `retry` begins that count again | no |
| the factory was restarted under it | again at once, three times; then the ticket is set aside | only the last time |
| the agent went silent (exit code 77) | again at once; the second time in a row the ticket is set aside | only the last time |
| the agent failed, ran out of time, changed nothing, or its patch was refused | once more from the start, whichever of the four it was; then the ticket is set aside | yes |
| the agent reached its limit of steps with a patch | once more from that patch, with the reason and the issue's points under `Done when`, each to be answered first; what a no had asked of that run goes on into the new one; it does not count as a reader's no. After the second one of a ticket, whatever lay between, it is set aside | only the last time |
| a key is in the patch | the ticket is set aside | yes |
| the issue cannot be used | the ticket is set aside | no |
| a person stopped it, threw it away, closed the pull request or changed its branch | the ticket is set aside and never taken again by itself | no |
| the checks before the reading are red | the same run goes on with their red lines, no reader is asked; it counts like a reader's no | only the last time |
| the checks do not come to an end, or are not green on the base alone | the ticket is set aside, a person is told (`PERSON` in `asks.log`) | no |
| the reader said no | the same run goes on with the reader's words, at most three readings | only the last time |
| the pull request conflicts with main | it is closed, a new run on today's main, twice | no |
| the required check is red | the failed jobs once more; then the same run goes on with the last lines of the failed job, and the old pull request is closed when it has begun; it counts as a no. When no job says what failed, its log or the checks of the base cannot be read, the base is not green, or no try is left, the ticket is set aside and the pull request stays open | yes |
| an ending with no line here | the ticket is set aside | yes |

## What always holds

- **A reader's yes counts for one digest.** Before the press the patch is looked at again; another one is never published.
- **Who answered stands in the journal** (`by`). Where two readers are asked, two different names have to say yes. The name is what the caller says; the loop
  cannot prove it.
- **A reader is asked only after green checks.** When the run's base has `.github/factory/check.sh`, the loop starts it in a box of its own
  (`loop-check-RUN`): without network, login or key, 6 processors and 10 GB. Green needs the end code 0 and the last line `CHECKS GREEN: n`; the lines go
  into the request to the reader. Red needs the end code 1 and `CHECKS RED: names`. Before red goes back to the coder, the base alone has to be green in
  the same kind of box (`loop-base-RUN`), with the files that the patch changes altered only so far that the same checks are picked; `CHECKS GREEN: 0`
  of the base proves nothing. Is the base not green, the box or main is at fault, and a person looks. Everything else, also more than
  `check_minutes` (20), is neither green nor red: a person looks at it. The coder and the person get 2,000 bytes of what the box said:
  the last line, and for each red check a share with its name, its `FAIL` lines and as much of its end as fits; what one leaves over goes to the next.
  Lines of a red answer that begin with `note: ` below their check are left out; a project says what failed in other lines.
- **One check works at a time**, in the order of the tickets. None begins while `STOP` or a halt stands, below `memory_floor_gb`, or with less than
  10 GB above `disk_floor_gb`. One that works is ended when a round finds the disk below that floor: no answer, the ticket is set aside, a person is told.
  The disk is looked at once a round, so a patch can still take what it writes in that time.
  `alive.json` says how many finished runs wait for their checks. A ticket keeps its place meanwhile: it counts as a patch that waits for its
  reading (`unread_at_once`, `open_at_once`), and holds no place among the runs at work. Checks that have not ended after twice `check_minutes` and 10 minutes
  more, the wait for a place not counted, also a box that vanishes again and again, are named in `alive.json` and then said as `HANG`.
  Boxes whose run is not at work any more are thrown away, also after `stop --runs`: first the box is ended, then its tree goes, and the box last, so that
  a tree that cannot go is tried again in every round. It stops no other, stays in `alive.json`, and is said once in `asks.log` (`CLEAN`).
  What a person published is not checked.
- **A check that never started has not begun.** `docker run` has 300 seconds (less when the step was slow before it, so that the step stays below
  8 minutes), the other questions to Docker 60. On a slow disk the box can still stand there as `created`: the next round with room throws it away and
  starts it anew, and one that Docker starts late goes on. The label `start` of the box counts. After the third start in a row that came to nothing, of
  the patch or of the base, the ticket is set aside, and a person is told that the box never started.
- **Nothing that a run could write judges it.** Neither the clone of the run nor its cache is in the box. `box/check-box` makes a new tree there: the base
  from `mirror`, the gate that this base names from `gate_mirror`, and on it the stored patch, found by its SHA-256. `check.sh` is the base's, also when the
  patch changes it. A patch that changes `gate`, writes below it, or adds `.buckconfig.local` or `.buckconfig.d` at the top gets no answer: Buck2 would read
  those by itself. The cache is new and empty, and the prefetched programs can only be read. When the base, the gate or a tool is
  missing or the patch does not fit, the box ends without an answer, and its last line says which.
  `box/tests/real_git.sh` tries it with a real git (`tools/realgit`).
- **Green checks are no yes.** What the patch itself holds is judged and not trusted: a changed script that `check.sh` calls runs as the patch has it, and
  the patch's own programs run as the same user as the checks. So `tools/guard` names those files, and a person looks at them. `CHECKS GREEN: 0` of a
  patch is green too: no check was made for what it changes, and the reader sees that line.
  The settings `check_image` (the factory's image), `check_tools` (its folder of prefetched tools) and `gate_mirror` switch the checks on; one or two of
  the three are refused, and all three without `docker`. Switched off, Docker is not asked about them: a box that still stands goes when they are on again,
  or by hand. Without them, or with a base that has no such script, the reader is asked at once. A program from before these checks reads the same HOME
  and asks the reader at once too; the boxes of checks that were at work then stay behind: `docker ps -a --filter name=^loop-` lists them,
  `docker rm -f NAME` takes one away.
- **`read_beside_check` (off by itself) asks for the reading while the check runs.** `READ` comes as soon as the patch is there, and `request.json` says
  `"check": "still running"`; when the check ends, the file says how and holds its lines, without a second `READ`. A yes that comes first is kept (`kept`
  in the journal) and does nothing until exactly this patch is green; what a person published waits for the check too. A no ends the check, and the next
  try gets the reader's reasons, with the red lines when they are there. When the check is not green, `BACK` in `asks.log` takes the question
  back, `request.json` says `"taken_back": true`, and `verdict` refuses an answer. A change that a person must judge is asked for after the check, as
  before. The journal gets `beside`, `kept` and `taken_back`; a program from before them passes over these lines, waits for the check and writes `READ`
  once more: an answer that lies there counts then. It writes no `BACK`, so on the way back tell the readers which runs are red.
- **A no stands.** Each answer has a file of its own, by word, digest and reader; nothing is written over. A no for the digest that was asked for wins,
  whoever says yes before or after it. The answers are read once more directly before the press, so a no that comes after the yes still stops it.
  From then on `verdict` ends with 4 and says that it is too late; the no then only stops a press that has to be repeated.
- **No ticket stops the others.** One that cannot be read is passed over, and one that does not go on for 20 minutes is said once in `asks.log` (`HANG`)
  and in the state (`hangs: #N`) as long as it lasts. The time begins again only after a look that found no trouble; a quiet time is no trouble.
  The 20 minutes are kept in memory: a loop that begins again counts them from the start.
- **A red pull request is looked at again before each step.** Directly before the new try and directly before the old one is closed it has to be open, not
  in the merge queue, red as before, and its head the commit the loop has read. Anything else is a person's: the ticket is set aside, `HAND` says why,
  and nothing is closed. The loop does not publish the new run then, and stops it when it works, but never one it found: that may be a person's. When the
  new run is set aside first, `HAND` names the old pull request, because the loop did not close it. The base is asked at the commit the
  patch was made on, so a fault that came to main later counts against the patch. Nothing of the new run is published before the old pull
  request is closed; under a stop its patch is laid out for a reader meanwhile. When GitHub refuses the close for good, a person is told. A program from
  before this knows nothing of it: a red pull request goes to a person, and one that was to be closed stays open.
- **A no of a reader or a person is no red check.** Red stands in the journal as `red`, any other no as `no`. The loop closes a pull request after `red`,
  and one that conflicts with main, never because of a no: one that a person published and a reader refused stays open.
- **A press on Publish by a person opens the pull request and nothing more.** The ticket goes on waiting for its reader, `status` says so, and only a yes
  for this run and patch brings the pull request into the merge queue. After a no it stays out, and the loop
  looks at it before the next try: merged or closed, there is none. A person who wants no reader merges it on GitHub or says
  `verdict RUN DIGEST yes --person NAME`, which the journal keeps as theirs. Merged or closed on GitHub, the ticket is done or set aside; one that was set
  aside before stays aside.
- **A change of a protected file is never published by the loop.** `tools/guard` says which files these are, by the list from before the change.
- **It starts nothing** while a stop is set, below the limits for disk and memory, over its number of runs in 24 hours, when four finished patches wait, or
  when an issue has the mark of somebody else.
- **There are two holds**, and `alive.json` says `hold` with the words for both. `stop` is for everything: nothing is started, published, asked again or
  queued. `stop --starts` is for a release of the factory, or to keep a place free: whatever would write into the factory waits (a start, another try, a
  publish, a discard), while open pull requests go on, because their checks and the merge queue are asked of GitHub alone; one that conflicts with main
  is closed, and its new run waits for `go`. Under both, answers of readers are taken. No checks before the reading begin, so a
  finished patch that has some waits for them; one without is laid out for its reader. A program that does not know the second hold takes it for the first.
- **A ticket on hold stands still in the state it has.** From the next ticket the loop looks at after `hold ISSUE`, also in the middle of a round, it starts,
  checks, publishes, closes, asks again and queues nothing for this one, and hears no answer of a reader. What is under way ends by itself: a coder at work
  finishes and its patch is kept, a box of the checks runs to its end, and a pull request in the merge queue stays there. Only `stop --runs` ends its run.
  - It counts neither among the patches that wait nor among the open pieces, so others get its place. A coder of it that still works counts among the runs
    at work until it ends, because it needs the machine; and its patch holds back tickets that change the same files.
    None of its runs is thrown away, however old.
  - The loop only looks: at a run it had asked for, and at the pull request, also one that a person published or the red one before a new try. When that is
    merged, the ticket is done and the hold is over. Was it the red one, `HAND` names the issue, which the loop leaves as it is, and the run of the new try,
    which it does not stop. A closed or changed one is judged when the ticket is free.
  - `free` lets it go on where it stood, by the rules of that state: what was read is what is published, and when the branch of its pull request changed, the
    ticket is set aside ("somebody changed the branch"). `free` is the one word for no word, so it changes nothing for a ticket that is set aside.
  - Only `free` ends a hold: `first`, `later`, `go` and `retry` leave it, and `status` lists it with its state.
  - The journal keeps it as `word` with `hold`. A program from before it reads that line as `later`: a ticket that waits for a start stays back, but one
    that has begun goes on there. So say `stop` before the way back while a ticket is held.
- **Nothing repeats without an end.** Whatever its runs end with, the model's limit not counted, a ticket is set aside when an eleventh would follow; only
  `retry` begins the count again, and a conflict with main counts too. What GitHub refuses, the issue, the checks of the base, the log of a job, the
  start of failed jobs or the close of a pull request, is asked at least five times and for 15 minutes; when GitHub answers other questions meanwhile
  and its hourly limit is not used up, the ticket is set aside. A pull request that cannot be read is asked for on and on, and said as `HANG`.
  The issue is read before each other try, and a closed one gets none. Each of these ends has its line in `asks.log`, also a try that the factory refuses.
- **It stops by itself** when four of the last six pieces failed. Only a person lets it go on.
- **No answer is never an answer.** `factory-call` answers with exit 0 or 1, the guard with its four codes, all others with 0. Anything else, also a
  program that was killed, changes nothing and is asked again.
- **A start the factory refuses is taken back** (`refused`): the ticket is as it was before, loses its label and waits six pauses. A run a person starts for it
  is theirs. When the factory says that no more runs start at once, no ticket is asked for until a run of any project has ended or six pauses are over;
  then the first of the list is asked for again.
- **A restart starts nothing twice:** what it wants is written down before it asks, and after a start it looks at the factory's own list of runs first.

## What it clears away

A run leaves its build output behind, and that is large. When a run has ended, and its ticket is not on its way to publishing, the loop removes the folder
`buck-out` of that run and nothing else, and writes one line `tidied` with the bytes into the journal. It does so only when all of this holds:

- The loop started the run itself. A run it only found in the factory (`found` in its line `started`) belongs to somebody else.
- `buck-out` is a plain folder. A link or another file system on the way below the folder of the runs is refused and never followed.
- No running container shows the folder, and no process that can be looked into has a file in it open. No answer from the container program counts as in use.
  One exception: a container that shows the whole disk or all of `factory_dir`, as one that measures the machine does, does not count.

The removal goes on beside the rounds: the loop starts its own program once more as a child (`factory-loop RUNS clears-for-the-loop RUN`), with the lowest
priority for the processor and the idle class for the disk, and only looks in each round whether it has ended. Then it writes `tidied`. The words are the
loop's own and not for a person: that program does not ask the containers. What always holds:

- One clearing at a time; the others wait for their turn. All of the above is asked before each start, also when a clearing begins again.
- A clearing ends at once when its run is needed again: before its patch is published, before the factory is asked to throw the run away, and when the
  run is at work. What is left goes later.
- The clearing ends with the loop, however that ends. The next start clears the rest; `tidied` then has the bytes of this last part only.
- The disk floor counts what is free now, never what a clearing has still to free. `alive.json` names the run whose output is being cleared.
- `once` waits for the clearing that it began.

What is in use is asked for again in the next round. A folder that cannot be cleared is named in `alive.json`, said once in `asks.log` (`CLEAN`), tried
again, and does not hold the others. The settings `runs` (the folder of the runs), `docker` (the container program) and `factory_dir` belong to this;
without `runs` or `docker` nothing is cleared away, and `alive.json` says so.

A finished run also keeps its own clone and its cache, much more than the build output. The factory throws them away by itself only after a merge. For the
others the loop asks it to (`discard`), at most one run in a round, and writes one line `discarded` with the bytes. It deletes nothing itself; events,
patch, branch and pull request stay, and the run can still be tried again. It asks only when all of this holds:

- The loop started the run itself, and the run ended `old_run_hours` ago (3 by itself). With less than `old_run_disk_gb` free (75 by itself) the hours do
  not count, and the oldest goes first.
- The ticket has a later run, or it is done. The last run of a ticket that was set aside stays until its issue is closed, and no run of a held ticket goes.
- The factory says that the run is not at work, has no open pull request and may be discarded. A run that waits for its reading or for its landing stays.

## The command

One folder, HOME, holds all of it. One program at a time works in it (`HOME/lock`); the other words may be said at any time.

| Command | What it does |
|---|---|
| `factory-loop HOME run` | works round after round until it is ended |
| `factory-loop HOME once` | one round |
| `factory-loop HOME status` | what it does now, and each ticket with its state |
| `factory-loop HOME stop [WORDS]` | nothing new is started, published or queued; `stop --runs` ends its runs at work too |
| `factory-loop HOME stop --starts [WORDS]` | nothing new is asked of the factory; open pull requests go on |
| `factory-loop HOME go` | takes the stop away, also one the loop gave itself |
| `factory-loop HOME verdict RUN DIGEST yes\|no --reader\|--person NAME [--closes] [NOTEFILE]` | the answer of a reader, or of a person; a yes without a name is refused, a no needs a note of 1 to 2,000 bytes |
| `factory-loop HOME retry ISSUE` | a ticket that was set aside is new again |
| `factory-loop HOME first\|later\|free ISSUE` | before all others, also when it is not on the list; not now, for a ticket that has not begun; or no word any more, which also ends a hold |
| `factory-loop HOME hold ISSUE` | nothing is done with this ticket, whatever its state, until `free ISSUE`; a ticket that is not on the list and has no line in the journal is refused |

It ends with 0 when all went well, 1 when something was refused or cannot be read, 2 for a command it does not know, 3 when another one holds the lock,
4 for a no that comes too late: publishing has begun, or the run does not wait for an answer any more.

| File in HOME | What it holds |
|---|---|
| `conf.json`, `tickets.json` | the settings and the list of tickets in their order; both are read again in each round |
| `journal.jsonl` | one event a line, only ever added to; all that the loop knows about a ticket comes from here |
| `alive.json`, `asks.log` | what it does now (`on`, `hold`, stopped, or `late` when a patch waits longer than `reading_minutes`, 20 by itself), and a line for each thing a person or a reader has to do |
| `readings/RUN/` | `patch`, `issue.md` (the issue, and later comments of its own account that are marked as a decision) and `request.json` for the reader, `yes.DIGEST.NAME.json` and `no.DIGEST.NAME.json` from them (12 characters of the digest; `verdict.json` and `verdict-second.json` of before still count) |
| `STOP`, `orders` | the stop, and what a person said since the last round: `word`, `retry` or `go`; every other event in `orders` is refused |

`open_at_once` is the number of finished pieces that may wait at the same time, from the reading to main; `unread_at_once` is the number of them that may
wait for their reading, `open_at_once` by itself. A ticket that names a file waits while a run whose ticket names the same file is at work, while a patch
that touches it is on its way, and while an open pull request changes it. Files below `docs/` and every `README.md` do not count.

A ticket that waits is asked for again after 10 minutes, and at once when the one thing it waits for has changed: the run ended or is another one,
became a patch or a pull request, or its ticket was finished or set aside. All of that stands in the journal, so a round in which nothing changed asks
GitHub nothing for the tickets that wait. After a no (of a reader, of a person, or of red checks before the reading) and after a run that ran out of
steps, that ticket goes on holding the others by its text, and its patch if one was laid for reading, until its next try has begun or it is set aside;
the no itself ends no wait early. When the files of the ticket it waits for are not known, because its issue cannot be read or its patch is not there,
a ticket goes on waiting and is asked for again after a minute. An own pull request that GitHub does not list, or lists without files, holds them by
its patch. A pull request of others is compared (text, draft, files) whenever the list of open ones is read for any ticket. One that is gone ends the
wait at once, one that changed does so at most every 2 minutes for each ticket; one without files, or missing from a full list of 100, ends no wait
early. Nobody asks for the list only to compare, so its end or its new files can stay unseen for up to 10 minutes. So can a new text of a ticket that
waits.

The factory works on several projects. The setting `project` (1 by itself) says whose tickets these are: runs of other projects are not looked at.

Keys it does not know are ignored in every file. A last line of the journal without its end, left by a loss of power, is cut off at the next start. Any
other line that cannot be read ends the program before it does anything.

## Where it is

| Folder | What is in it |
|---|---|
| `read` | the texts of the factory (`loopread`), the table above (`looprules`), one event of the journal (`loopevent`) |
| `issue` | settings and list (`loopconf`), what an issue asks for and waits for (`loopissue`), the answers of GitHub (`loopgithub`) |
| `book` | the state of all tickets out of the journal (`loopbook`), and what may start, land or be published (`looppick`) |
| `box` | the two boxes of the checks (`loopbox`) and what happens in them before the checks begin (`check-box`) |
| `change` | the tree of a patch and the question to `tools/guard` (`loopchange`), the table of all that is outside (`loopworld`) |
| `clean` | whether build output may go (`loopclean`), and its removal by folder descriptors (`looptree`) |
| `work` | one round, step by step (`loopwork`) |
| `work/desk` | what the steps share: the questions to the factory and to GitHub, the lines of the journal, and what a wait rests on (`loopdesk`) |
| `work/status` | what `status` prints, and whether a ticket is known (`loopstatus`) |
| here | the command line (`loopcli`), and files, clock, programs of the machine and the clearing beside the rounds behind `loopworld` (`loopsys`) |

`read`, `issue` and `book` only compute. `work`, `change` and `loopclean` reach the outside through `loopworld` alone, so their tests run in a made-up
world that ends the program after each command and in each write, and count what the factory was asked for.
