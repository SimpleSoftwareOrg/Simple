# desk work run_yes module

The only one that says whether a person agreed to a run that does more than look. `work.page_run` asks it, nobody else decides.
No I/O, no clock of its own, no name: a person is a number, everything else is a hash.

## Three questions

| Asked | How | Answer |
|---|---|---|
| May this run start? | `run_yes_start_problem`, a read of the state in the step of the start | 0, or a `WORK_YES_WHY_*` |
| May it open the page? | `work.yes_wanted` with `before` = open | `work.yes_answered` in the same step |
| May it change something now? | `work.yes_wanted` with `before` = change | `work.yes_answered` in the same step |

An answer carries the number of its question, when it was asked and when the yes ends. Everything but `yes` = 1 is a stop for the one who asked.

## Who may say yes

- **A command on the host** (`work.run_yes_set`, sender host) counts only when the loaded plan is marked as one of our own test pages. The
  mark is computed by the loader from every host of the plan and of the site's description (`desk_pages_own_test`): each has to lie strictly
  below `.test.example`, and that ending stands in the code (`deskaddress_is_test_host`). No setting, plan or job can widen it. A command on
  the host does not prove who gave it.
- **For every other plan** only the answer of the club would count. That way is not built: such a plan gets `WORK_YES_WHY_SWITCHED_OFF`, always.

## What a yes of the host covers

One plan (hash), one description of the site (hash), one content (hash), one site (key), one run. Whole hashes only, a person's number that is
not 0, one hour at most from the time it was given, never with a time of its own in the future. A newer yes takes the place of an unused one.
The start of a run uses it up, whatever becomes of the run. `given` = 0 from anybody takes it back, also in the middle of a run.
After a restart an unused yes stays; one in use is gone with its run.

## Limits

- One yes at a time, over all sites.
- The state holds no name and no text, and the log neither.
