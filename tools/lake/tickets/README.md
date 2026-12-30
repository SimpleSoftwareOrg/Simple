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

# lake-ticket-sides: compare the saved list and the factory, day by day

Compares saved ticket lists ("here") with saved factory items ("there"). It never calls the network and never writes to either list.

```sh
lake-ticket-sides --now S [--book DAYS] --counts COUNTS --items ITEMS NAME OWNER/REPOSITORY FILE ...
lake-ticket-sides --now S --days DAYS
lake-ticket-sides --now S --since 2026-12-24 --items ITEMS
```

| Exit | Meaning |
|---|---|
| 0 | equal, or `--days` / `--since` output was written |
| 1 | differences found in a comparison |
| 2 | missing project, age > 93,600 s (93,601 s is old), > 300 s ahead, cut off, bad/out-of-order line, empty or unreadable file, or book day after today |
| 3 | wrong arguments |
| 6 | output or `--book` append failed |

The counts file (one line) and the first line of the items file share the head form: `{"made":1798156800,"projects":[{"name":"amber","count":13}]}` (`made` in UTC seconds).
Each further line of the items file is `{"project":"amber","number":2,"item":102,"made":1798000000,"changed":1798000100,"closed":null,"now":FACE,"was":FACE}`.
Each `FACE` holds `state` (`open`/`closed`), `title` (cleaned, cut at 200 bytes as in #1300), `sha256` (64 lowercase hex digits), `parent` (`null` or with `#`), `waits_for` (up to 128 strings with `#`), `boxes_open`, and `boxes_ticked`.
`was` is `null` exactly when `number` is `null`; `closed` is a nonzero time exactly when `now.state` is `closed`. Lines are sorted by project bytes, then number; items without a number come last by `item`.

- Fields: `ticket`, `state`, `title`, `words`, `parent`, `order`, `boxes`. Reasons: `only here`, `only there`, `changed here`, `changed there`, `changed on both sides`, `not readable here`.
- Order ignores position and matches entries one-to-one: equal names first, then a `?` name with the same number. A name that stands twice there never hides a missing one.
- A difference is one row for each field, never only a sum.
- The day book appends `YYYY-MM-DD`, then `NAME`, compared, differences per project. The day is a day in UTC.
- Each comparison adds one line; a day counts as equal only when compared > 0, differences == 0, and every comparison that day was equal. A missing day breaks the run; yesterday still counts for `--days`.
- The lists are read, never written.
- An item that was made in the factory is `only there` every day, so such a project never has equal days until the item is gone or has a ticket.
- A closed ticket is compared by its state alone, and one that the factory never had is no difference.
- A parent or an order out of a project that is not in the call stands here as `?#12` and is compared by its number only. It never equals a ticket of a project in the call, but two projects outside of the call with the same number count as the same. A ticket that waits for both has one `?#12` here and differs every day. So give all projects in one call.
- When a ticket that lists others is closed, its children lose this parent here.
- `--since` names the item where the words stand; the list holds only their hash.
- **The rows hold titles, also of private projects:** keep them as private as the lists.
- A last line of the day book without its end makes the book unreadable: a person looks at it.

## Sides tests

- `tests/laketickets_sides_test.c`: field differences, both-sides changes, one-to-one order, external refs (never a project of the call), closed and unreadable rows, long tickets, each printed row with both values.
- `tests/laketickets_sides_lists_test.c`: cut lists, 26-hour and ahead boundaries, missing/bad heads, extra items, order checks, bad items, other projects.
- `tests/laketickets_sides_days_test.c`: missing day, zero-ticket day, mixed day comparisons, strict book parsing, day-line round-trip.
- `tests/laketickets_sides_since_test.c`: new, changed (each field), closed, new+closed items, before-start filter, reverted changes, duplicate waits, long order lines.
- `tests/laketickets_sides_fuzz.c`: raw head/item/day-book fuzzing plus equal-and-one-mutation invariant checks.
