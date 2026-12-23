# run_book

The states of three modules as others read them: the types, and pure questions about them. No I/O, no allocation, and it knows none of the
modules. Each module owns its state, folds it and publishes it; its header includes the one here, so a reader of the module sees both.

| Header | State of | Questions |
|---|---|---|
| `run_book.h` | `run.ledger` (`../run_ledger`): the book, its rows and the phases | the row lookup, `run_ledger_can` and the other readers (`src/run_ledger_rules.c`) |
| `run_book_issues.h` | `run.issues` (`../run_issues`): the issue list | `run_issues_text` |
| `run_book_screen.h` | `run.screen` (`../run_screen`): the view with the log and the open patch page | `run_screen_shows`, `run_screen_opened`, `run_screen_log_end` (`src/run_screen_seen.c`), the age of the issue list (`src/run_screen_age.c`) |

The functions keep the names of the module whose state they read.
