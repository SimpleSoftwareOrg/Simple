# posting_refusals

How every refusal of `approve` and of `schedule` begins: a `static const` list, data only. Nothing reads it at run time:
it is a helper of posting, and only tests use it, the guard below and the one that holds the words of the club's page
(`apps/club/clubd/press_words`) against it.

An entry is an id with a beginning; for a text of an approval the beginning follows "Not approved: " or "Not planned: ",
as the tool says it. A few answers about a time begin with a channel's name or a date: their entry also names a part that
the text holds. `posting_refusals_find` gives the longest beginning that fits, `posting_refusals_at` one entry of a tool.
A new refusal gets an id and a row here, then its sentence in `press_words` and its mark in that package's test; the guard
and that test are red until then.

## The guard

`tests/posting_refusals_guard.c` (target `guard`) is called from the kit of the system tests (`posting_approval_kit`)
and from the bench of `posting_ask`. Every error answer of approve or schedule that such a test meets must be in the
list; if not, the test binary stops there, red, and writes the beginning of the text to its standard error (a plain
`buck2 test` shows it; the summary of a remote run shows only "killed by signal 6"). There is no "unknown is allowed".

Not covered:

- `approve_period`: its rows hold the refusals of single posts.
- The system tests that read replies themselves: `posting_batch_hold`, `posting_caption`, `posting_compose`,
  `posting_desk_check`, `posting_args_served`.
- A refusal that no test of these two kits meets.
