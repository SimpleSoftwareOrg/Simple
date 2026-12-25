# tools/lake/tickets: show what each saved ticket would become

Reads saved lists of issues from files and prints one row per open ticket: what was understood, what is missing, and what the ticket would become. It never calls the network, changes no ticket and writes to no factory.

Save a list with:

```sh
gh issue list -R OWNER/REPOSITORY --state all --limit 100000 --json number,title,state,body,author > NAME.json
```

Without `--state all` closed tickets count as missing. Without `--limit` only 30 come, and nothing in the file shows that.

## Call

```sh
lake-tickets [--json] [--members FILE] (--public|--private) NAME OWNER/REPOSITORY FILE ...
```

`--json` and `--members` may stand at most once and before the first project. One of `--public` and `--private` must be given for each project.

| Exit | Meaning |
|---|---|
| 0 | done, also when rows need a look |
| 1 | wrong arguments, or a project is invalid or given twice |
| 2 | a file cannot be read, or a wrong line of the members |
| 3 | a file holds no whole JSON list |
| 4 | more than 2,048 open or 32,768 closed tickets in all lists together |
| 6 | the output cannot be written |

Exits 2, 3 and 4 print no row; one line on stderr names the file. Exits 1 and 6 print no reason. After exit 0 stderr holds the counts of each project.

## Columns

Both forms are sorted by project and number.

- **Table:** a head line, then one line per ticket, separated by tabs: `project`, `number`, `becomes`, `look`, `origin`, `sight`, `main`, `parent`, `waits for`, `ring`, `ticked`, `goal`, `done when`, `length`, `sha256` (the first 12 digits), `title`.
- **`--json`:** one object per line, without a head line: `project`, `number`, `title`, `becomes`, `look`, `origin`, `private`, `main`, `parent`, `waits_for`, `ring`, `ring_length`, `boxes_open`, `boxes_ticked`, `goal`, `done_when`, `length`, `sha256` (all 64 digits).

| Becomes | Rule |
|---|---|
| `look` | any reason stands in `look` |
| `note` | no reason, no parent, not main, no wait, no goal and no "Done when" |
| `part` | no reason and has a parent |
| `tree` | no reason, no parent and is main |
| `task` | otherwise |

Reasons: `unreadable`, `too long`, `twice`, `ring`, `parent ring`, `two parents`, `cut`, `parent closed`, `parent missing`, `parent not given`, `order missing`, `order not given`, `no goal`, `no done when`.

## Limits and notes

- At most 64 projects, 1,024 members, 2,048 open rows, 32,768 closed numbers, 262,144-byte body (32,768 read by `issuetext`), 200-byte cleaned title, 16 ring entries shown.
- **Nothing is guessed:** a missing goal is said, never made up.
- A number that is no ticket of the list is `missing`: also a pull request.
- A parent that the ticket names wins over a list that names the ticket. A ticket that names more than one gets `two parents` and shows the first; the same one named twice counts too.
- A closed ticket gives no row. A closed order is no reason to look; a missing one is.
- Everybody who is not in the list of members is foreign; the columns say nothing about what a foreign ticket may start.
- An unreadable ticket with a number counts as open for the others, unless its first valid state is `CLOSED`.
- Numbers of projects that were not given stand as `?#12`.
- **The output holds titles.** Of a private project they are marked `private` and not hidden: keep the output as private as the list.
- Rings of order and rings of parents are looked for apart; a ticket that waits for its own parent is not found.
- The text of a ticket is data and is never followed.

## Tests

- `tests/laketickets_hall_test.c`: hall fixture, determinism, twins, counts, privacy, foreign authors.
- `tests/laketickets_tie_test.c`: rings, parent rings, two parents, lists, closed orders, kinds, duplicates.
- `tests/laketickets_read_test.c`: unreadable rows, extra keys, authors, bad lists, read errors, the line of a fault, titles, validation.
- `tests/laketickets_limits_test.c`: long bodies, cut boxes, capacity limits, largest output line.
- `tests/laketickets_fuzz.c`: streaming fuzz and order-independence plus ring verification.
