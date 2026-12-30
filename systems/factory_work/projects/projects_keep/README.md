# factory_work/projects/projects_keep

Holds the book of projects (`lib/mod/project/catalog`, `project_book.h`) in the system `factory`. The module only folds: `project.set` and
`project.held` go into the selector `projects.book`. It answers nothing and sends nothing.

`project.held` is written by `../projects_hold` for the tools `factory_hold` and `factory_open`; `project.set` comes from outside the system, from the
list of projects that the program reads when it starts.

Who needs to know what a run's project is, or whether it may start, reads `projects.book`.
