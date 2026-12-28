# lib/fmt/project_rows

The name of the command row that a project uses. Pure: no I/O, no allocation. An event never carries an address: it names a row of the process
driver (`apps/factory/app/factory_programs.c`), and the row holds the repository, the mirror and the image.

`project_rows_name(program, project, into, room)` writes the name. Project 1 uses the plain names. The rows in `project_rows_programs` name a
repository, a mirror or an image; for project N their name ends in `-pN` (`gh-issue-p2`, `docker-p2`, and `docker-2-p2` to `docker-4-p2` for the other places).
It is false for project 0 and when `room` is too small; `PROJECT_ROWS_NAME_BYTES` is always enough for a row of the list.
All other rows are shared and keep their name; `project_rows_own_name(program)` tells the two kinds apart. Most shared rows work in the
folder of a run. `git-head`, `git-rules`, `factory-scan-text`, `factory-scan-publish` and `git-remote-ref` work in the folder `mirror`, and that folder
comes from the event: `project_rows_place("mirror", project, into, room)` writes `mirror-pN` for project N. Both functions are false for project 0 and
when `room` is too small; `PROJECT_ROWS_NAME_BYTES` is always enough for a row of the list.

`run.keep` starts every program of a run and turns the plain words of the modules into these names, so no module can forget it.

The rows and the modules that ask for them take the name from here, so the two cannot differ.
