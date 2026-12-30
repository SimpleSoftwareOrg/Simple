# factory_work/shared/factory_projects

The book of projects as an instance of the whole system `factory`. A module reads only the selectors of its own subsystem and those of the
whole system, so the modules of `run` read the selector `factory.projects` to know whether a project may start and what it is called.

The module only folds: the same two events and the same book as `projects/projects_keep`, which stays the instance of the subsystem
`projects`. It answers nothing and sends nothing.
