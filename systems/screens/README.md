# systems/screens

System 9. It keeps the pages and blocks of the web screens that differ from the ones in the program, and has the tools that change them. A
changed page is an event, not a deploy.

- `book` (slot 1): `screenbook.book` (state, `lib/mod/screenbook`), `book.ask` (the tools), `declare.rows`, `call.unwrap_9`.
- shared: `screens.people` (who is an owner), folded from five facts of Venue.
- `foreign`: `call.request_9`, `endpoints.verdict` and the facts of Venue.
- Budgets: `step_bytes` 524,288 (the largest step needs 263,168), `inbox_bytes` 131,072, `inbox_inputs` 4. `clock.tick` and `clock.wake` are only there for `declare.rows`.

## The tools (`book/catalog/screens_table.c`, family `screens` in Front)

| Action | Tool | Changes something |
|---|---|---|
| `list` | `list_screens` | no |
| `show` | `show_screen` | no |
| `guide` | `get_screens_guide` | no |
| `try` | `try_screen` | stores a text only the owners can look at |
| `keep` | `keep_screen` | yes, for everybody; without `confirm` it shows what would change |
| `undo` | `undo_screen` | yes, for everybody, at once |
| `history` | `get_screen_history` | no |
| `drop` | `drop_screen_try` | throws a try away, or an earlier version when the store is full |

## Who may what

- Every tool is for owners only. Front refuses the others by `front_needs`, and `book.ask` looks at the caller again.
- An agent that works for an owner may keep a page or block that exists. A new page is kept only by an owner's own press (`conn` with the mark of
  `lib/mod/press`); an agent gets the address and is told so. The mark comes from Front and is no argument: an argument `press`, `doer` or `conn` is refused.
- `keep` with `confirm` needs `seen`, the number that stood in the look before. If something else stands by now, nothing changes.
- Rights to read data never come from a document. A block asks a read by name, and the read is asked for the person who looks.

## What the application gives (`book/screens_ask/screens_club.h`)

The tool knows no page of an application. `screens_of_the_club` is a table the application defines: the check of a change (a new document, one to
go back to, or none when it is taken away; the check has the book and may refuse, or say what else changes), the documents in the program,
the address where a try can be looked at, and the rules of `lib/view/screendoc`. `tests/screens_example_club.c` is one for tests.

## Going back

The system stands at the end. A program without it carries its records, shows the pages in the program, and finds the kept ones again when the system
is back. `club_screens_test` in `apps/club/app` shows it.

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `system/screens_rows.h` holds the tables, `screens_states.h` and `screens_states.c` the states: one
struct, `screens_memory`, the only writable data of the package. `screens_system.c` is the form that is linked into a program; `screens_file.c` has the
same rows without the addresses of the states, for a file that a program opens. Who grafts it gives the memory of the states.
`tests/screens_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` starts each state as told.
