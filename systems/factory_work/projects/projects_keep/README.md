# factory_work/projects/projects_keep

Holds the book of projects (`lib/mod/project/catalog`, `project_book.h`) in the system `factory`. The module only folds: `project.set` and
`project.held` go into the selector `projects.book`. It answers nothing and sends nothing.

Both events come from outside the system. Nobody writes them yet: a build that knows them comes before the one that writes them, so there is
a way back from the first event on.

Who needs to know what a run's project is, or whether it may start, reads `projects.book`.
