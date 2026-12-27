# apps/factory/projects

Reads `projects.conf`, the list of the projects that a factory works on. Pure: no I/O, no allocation. `projects_read(bytes, list, why)` fills
`projects_list` or writes one line into `why` that says what is wrong and where; of the values only the number of a project is repeated in it.

The file has lines `NAME=value`; empty lines and lines that begin with `#` are skipped. A line `project=N` begins a project, and all lines up to
the next one belong to it. The order of the others is free.

| Name | Value | May be left out |
|---|---|---|
| `project` | its number, 1 to 999. A number belongs to one repository for ever (`lib/mod/project/catalog`) | no |
| `name` | 1 to 48 letters, digits, `.`, `_` and `-` | no |
| `repository` | `OWNER/NAME` on GitHub | no |
| `branch` | the branch that work begins from and goes back to | no |
| `label` | the label of the issues that are listed | no |
| `image` | the image of its box, `NAME@sha256:<64 hex>`, that begins with a small letter or a digit | no |
| `checks` | the file in its repository that tells an agent how to check its work, for example `.github/factory/brief.md` | no |
| `starts` | who may start work by himself: `nobody`, `script` or `items` | no |
| `release` | how it goes out: `none`, `club` or `factory` | no |
| `state` | `open` or `closed`. A project that ends is closed and stays in the file | yes: `open` |
| `gate_repository`, `gate_branch` | where the submodule `gate` comes from, and the branch that holds its pin | yes, both: no such submodule |
| `tools` | the folder of its prefetched toolchains; it is put into the submodule `gate`, so it needs one | yes: none |
| `people` | whose words count: 1 to 8 GitHub logins with commas between them, large and small letters the same. Only an issue that one of them wrote and nobody else changed starts a run, and only their marked comments are decisions | yes: then every insider of the repository can write issues, and no comment is a decision |

At most 5 projects and 8,192 bytes. Project 1 is always there: it is the one that is meant when nothing names a project. Two projects never have the
same number, name or repository; large and small letters are the same there.

`projects_event_at(ask, event, why)` says which `project.set` is missing in the book: none, one to write, or a refusal with one line. The
digest in the event is over all settings of the project, so a changed image is a new version. `projects_setting` gives that answer to the driver that
writes settings at the start (`lib/drv/rootsetup`). The driver asks for all places before it writes one, so all are judged against the book as the last start
left it: two open projects cannot swap their names, and a new one cannot take the name of one that is gone, in one start.

`projects_read_test` has a wrong and a missing value for each name with the whole sentence; `projects_fuzz` holds that every file is either read
whole or refused with one line.
