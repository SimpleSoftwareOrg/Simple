# project library catalog

The `project` library catalog (`EV_SCOPE_LIBRARY`): which projects a factory works on, and which of them starts nothing new for now. It
defines no kind numbers. Both entries are external and consumed, and are kept for ever: a field never changes, a new event comes at the end.
Runs, landings, items and releases carry a project number; this list says what the number means.

| Index | Entry | Bytes | Behind it |
|---|---|---|---|
| 0 | `project.set` | 80 | name, repository, branch and label, one after the other |
| 1 | `project.held` | 48 | a note, 0 to 200 bytes |

| Entry | Fields |
|---|---|
| `set` | 0 `digest` u8[32]; 32 `question` u64; 40 `spare_long` u64; 48 `project` u32, from 1; 52 `version` u32, from 1; 56 `set_by` u32; 60 `spare_number` u32; 64 `name_bytes` u16, 1 to 48; 66 `repository_bytes` u16, 3 to 140; 68 `branch_bytes` u16, 1 to 100; 70 `label_bytes` u16, 1 to 48; 72 `spare_text_bytes` u16; 74 `digest_form` u16, 1 to 65,535; 76 `state` u8, 1 open, 2 closed; 77 `starts` u8; 78 `release` u8; 79 `forge` u8, 1 GitHub |
| `held` | 0 `question` u64; 8 `reference` u64; 16 `spare_long` u64; 24 `project` u32, from 1; 28 `person` u32; 32 `spare_number` u32; 36 `note_bytes` u16; 38 `spare_code` u16; 40 `act` u8, 1 holds, 2 lifts; 41 `holder` u8, 1 a person, 2 a release, 3 the loop, 4 a limit; 42 `runs` u8; 43 `writer` u8; 44 `spare_count` u32 |

- **`digest` covers all settings of the project**, also those that are not in the event, such as its image and its tools. So a change of any
  of them is a new version, and a run that names project and version names all of them. `digest_form` says how the settings
  were written down for it, so a program that knows one setting more takes a new form.
- `question` is the number of the question or act it comes from, `set_by` and `person` who did it; 0 when there is none or the number is not known.
  A `set` from a settings file has 0 in both.
- `starts` says who may start work by himself: 1 nobody, so a person starts each run; 2 a script; 3 the items.
- `release` says how the finished software goes out: 1 not by us, 2 as the club's program, 3 as the factory itself. The steps are not here.
- `runs` says what happens to work that is under way: 1 it goes on to its end, 2 it is stopped. 0 is for a lift; a hold with 0 is refused.
- `writer` says who wrote the event: 0 not said, 1 the press of a person, 2 an agent, 3 a program.
- `reference` is the release for the hold of a release, else 0.
- **The spare fields** are plain fields with the range 0 to 0. A later version may widen the range and give them a meaning. `spare_text_bytes` is
  the length of a fifth text; the texts together may have 1,024 bytes.

## The book (`project_book.h`, target `:book`)

State, folds and readings as plain functions; they lie here because a module may use only the catalog of another module. `project_book` (45,576
bytes) holds 32 projects and, for each, one hold of each kind of holder. A replay gives the same book. State types are not part of the lock.

- **A number belongs to one repository for ever, and a repository to one number.** A `set` that breaks this is refused, also when the project is
  closed. A repository that moved is a new project. Large and small letters are the same.
- **A name belongs to one open project.** A closed project gives its name free.
- **Only the next version is taken.** The first is 1. So of two writers the second one is refused and reads again.
- **A lift takes the hold of the holder that it names, no other.** When a release has ended, the hold of a person stays. Whoever writes a lift
  for a person's hold must know that a person pressed, and says so in `writer`;
  the book does not refuse it.
- A hold stays when the facts change. Holding again takes the place of the hold of the same holder.
- `project_may_set` and `project_may_hold` give the reason before the event is written. A refused event changes nothing and is counted in `refused`.
- `project_may_start`: open and held by nobody. `project_stops_runs`: some hold says that work is stopped.

`project.lock` is the output of `python3 -I -B tools/evlock.py write lib/mod/project/catalog`; `project_lock_test` holds it to the catalog.
