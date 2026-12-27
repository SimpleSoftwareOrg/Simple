# run_say

The sentences of the run page (#294, #302): the state of a run, its time and tokens, why a button is off, the refused press, the line above
the issue list, results, file names and titles. Pure: each function appends to a buffer of the caller and needs no drawing kit.

- `run_screen_sight`: the states of `run.screen`, `run.ledger` and `run.issues`; each may be NULL.
- `run_screen_row`, `_full`, `_earlier`, `_issues_shown`, `_stopping`: what the sentences depend on, and the page (`../run_look`) as well.
- `run_screen_say_...`: one sentence each. A state with nothing to say appends nothing.
- `run_screen_say_answer` (`src/run_screen_refusals.c`): the refused press; the table of answers ends with `RUN_ANSWER_GONE`, and an assert holds the two together.
- `run_screen_say_not_started`, `_cut_off_press`: what is said of a run whose agent never started, and to a press of Publish on one that did not finish. A run that went on from another one is told to try again with a note, because Retry starts without it.
- `run_screen_say_log_...` (`src/run_screen_log_words.c`): the page of another run's log: title, facts, and the line that says how much is read, why the run ended so and that the newest run's log waits.
- `RUN_SCREEN_TITLE_MAX` and the limits beside it: how much of a title or a path is shown, and how many issues are listed.

- `run_screen_put_project`: " of project 2 (someone/kettle)" behind an issue. Nothing while project 1 is the only one in the book; from the second on, runs of project 1
  are named too. A repository of more than `RUN_SCREEN_HOME_MAX` bytes is cut and ends with "..."; only the link has it whole.

Words that the tools say too are in `../run_words` and `../run_tools_text`. The states and the questions about them are in `../run_book`.
