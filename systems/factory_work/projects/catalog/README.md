# factory.projects

The kinds of the subsystem `projects` of the system `factory` (scope 4): 0 `project.set`, 1 `project.held`. Both are entries of the library
catalog `lib/mod/project/catalog`, which says what the fields mean. Both come from outside the system.

`projects.lock` is the output of `python3 -I -B tools/evlock.py write systems/factory_work/projects/catalog`. A kind is never removed or moved.
