# lib/fmt/desksite

Reads the reviewed description of one site and judges a format 2 plan against it.
No I/O, no allocation, no writable static data. Depends on `//lib/base/core` and `//lib/fmt/deskplan` with its packages `names` and `address`.

A description is code. It comes through review and merge, never from a tool call and never from a page.
The descriptions in this repository are invented and belong to test pages.

## Interface

- `desksite_parse(text, out, err)`: reads one description. A refusal zeroes `out` and gives a closed reason and the line.
  Line `0` means the file as a whole. A refusal never holds text from the file.
- `desksite_judge_path(site, path)`: says whether a path may be visited.
- `desksite_lists_host(site, host)`: says whether an exact host is listed.
- `desksite_check_plan(site, plan, finding)`: says whether a plan stays inside the description. `finding` holds a reason and a number.

`desksite_t` is about 60 KB. Callers hold it in static memory, never on the stack.

## Format

Lines end with LF. Their parts stand one space apart. The kinds of line come in this order:

| Line | Count | Meaning |
|---|---|---|
| `desksite <name> 1` | 1 | the name has 3 to 32 of `a-z 0-9 _` and starts with a letter |
| `host "<name>" <use> "<reason>"` | 1 to 64 | a host the guest may reach. `use` is `site`, `style`, `script`, `font`, `picture` or `data` |
| `refuse "<name>" "<reason>"` | 0 to 64 | a host that must never be allowed |
| `path <path>` | 1 to 64 | a page a run may visit. `/` at the end means everything below it |
| `never <path>` | 0 to 32 | a page no run may visit, also when a `path` line covers it |
| `forbidden "<name>"` | 0 to 16 | a control that no step and no gate may use |
| `untargeted "<name>" "<reason>"` | 0 to 16 | a link that says no target and may still be clicked |
| `form <path> <focus>` | 0 to 16 | whether the page moves the focus while somebody types: `stays`, `moves` or `unknown` |

A file has at most 32768 bytes, a line at most 512. Hosts follow the rules of `address`, also with `*.` in front.
Names and reasons have 1 to 128 bytes and follow the rules of `names`. An unknown word is refused.

The file as a whole is refused when:

- there is no `path`, or no exact host with the use `site`;
- a line repeats a host, a path, a form or a name that looks the same;
- a refused host is also allowed, directly or through `*.` on either side;
- a `never` line takes away a whole `path` line, a `form` is not an allowed page, or a forbidden name is also `untargeted`.

## Paths

A path is brought to one form before it is compared. `%41` becomes `A` when it stands for a letter, a digit or one of `. _ ~ -`.
Everything unclear is refused as `NOT_NORMAL`: any other percent sign, one that hides a second one, `//`, a part `.` or `..`, `?`, `#`, `:`, `@`,
`;`, `\`, a path without `/` in front, and more than 256 bytes.

- `never` is compared without regard to case and to a `/` at the end.
- `path` is compared exactly.
- A path with a part that reads like a host is allowed only by a `path` line that names all of it, never by a line that ends in `/`.

## A plan against its description

| Reason | Number in `finding` | When |
|---|---|---|
| `DESKSITE_PLAN_HOST` | host, then frame hosts | a host is not covered by a `host` line |
| `DESKSITE_PLAN_START` | 0 | the start is not on a host with the use `site`, or its path is not allowed |
| `DESKSITE_PLAN_PATH` | screen | the screen's path is not allowed, or it ends in `/` and a `never` lies below it |
| `DESKSITE_PLAN_FORBIDDEN` | forbidden names, then steps, then the gate | the plan forbids a name the description does not know, or uses one it forbids |
| `DESKSITE_PLAN_FORM` | step | a step fills in something on a page without a `form` line that says `stays` |

The page of a step is the one of the last `open` step before it, or of `start`. It must be the page of the `form` line, letter for letter.
