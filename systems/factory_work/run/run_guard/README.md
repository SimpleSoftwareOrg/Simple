# run.guard

A module of the `run` subsystem: it marks the protected files of a ready patch. A repository names the files that judge its changes in
`tools/guard/files.tsv`. When a good patch is ready, `run.guard` asks for that list as it is in the base commit of the run (the row
`git-guard` in the folder `mirror`, step field 45), compares it with the rows of the patch (`../patch`, `patch_guard`) and sends
`run.patch.guarded`. `run.screen` shows the answer beside Publish.

It only marks. Nothing waits for it and nothing is refused: `tools/guard` in the checks of the pull request compares the content.
`.github` and `gate` stay refused by the patch check itself.

**When the list is not read** (the repository has none, no place for the step, a restart in between, more than 65,536 bytes, or it does not
end with a line break and may be cut), no event comes, and the page says that it is not known here whether a protected file is in the patch. Nothing is tried again.

A patch with very long names has more files than rows: `unread_files` of the event counts those that were not compared.

**A log from before this module** folds to the same state, but a replay that runs the handlers again asks for a list at each old good patch,
which the old program did not.

Selector `run.guard`, 32,840 bytes: the rows of the last 4 good patches. It reads `run.ledger` for the base. Scratch: one `patch_guard_sum`.

`src/run_guard_on.c` holds the fold and the two handlers, `src/run_guard_glue.c` the tables. `tests/run_guard_test.c`: the question, the
answer, two runs at once, and each case without an answer.
