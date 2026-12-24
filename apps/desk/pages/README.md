# apps/desk/pages: page plans and the reader

Loads a format 2 plan (`lib/fmt/deskplan`) with the description of its site (`lib/fmt/desksite`), and turns the numbers
of `systems/desk/work/page_run` into questions for the page reader (`lib/drv/pageread`). No allocation.

## What it does

- `desk_pages_load` parses both files, checks the plan against the description and takes the SHA-256 of both.
  A refusal says which file, a reason number of its parser and a line. It never quotes the file.
  A step on a screen without a control is refused too, with the number of the step: such a screen could prove nothing but
  its address. Every plan that is taken passes `run_page_plan_ok`, so the state keeps it; the fuzz target holds that.
- `desk_pages_order` refuses a plan whose steps the opening cannot carry out, with the number of the step:
  the first step has to be an `open` of the page that `start` names; a later `open` needs a `click` directly before it, because
  only a click leads there; after the first `type` there is no `open` and no `upload`, since the filter is closed by then.
  A plan that only looks therefore looks at one page.
- `desk_pages_event` packs `work.page_plan_loaded`: step kinds, waits and places in the plan, and the two hashes.
- `desk_pages_own_test` says whether a pair is for our own test pages: there is a host in both files, and every host of the plan, of its
  frames, of its start and of the description is below `.test.example`, by whole labels. The event carries it (`own_test`), and only this
  loader may set it: the module sees no names and has to believe it.
- `desk_pages_compose` fills in one question. The event says "screen 1, step 2, part 0"; names, address and the
  mark of the signed-in page come from the plan in memory. It refuses when the hash in the event is not the one loaded.
- `desk_pages_fill` is the reader's `fill`: it answers `work.page_asked` with the composed question.
  `work.page_stopped` ends an open question.

The log therefore holds numbers and hashes only. The names go to the reader and nowhere else.

## Failure rules

- A question that cannot be composed is answered at once as `bad request`, and the run stops.
- Without `--reader-socket` nothing is bound, and a settings file that names a plan is refused.
- One question at a time; the limits of a question are those of `lib/drv/pageread`.

`desk_pages` holds a whole plan and a whole description (more than 60 KB). It lives in the caller's static memory.

## Tests

`desk_pages_load_test`, `desk_pages_ask_test` and `desk_pages_fuzz` here; `apps/desk/root/tests/desk_root_pages_test.c` runs the whole
program with planted names and searches the log and the status file for them.
