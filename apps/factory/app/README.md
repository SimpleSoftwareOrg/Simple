# factory.app

The application declaration of `factory`: two systems (`factory` at index 0, system number 1; `factory_front`
at index 1, system number 2), nine routes between them, 16 driver bindings (today's drivers, and the clock and the process driver for runs; the UI stream
driver takes no bindings, see `apps/factory/root`), the declare-table check (`factory_check`), and the host
template (`factory_host`).
`factory_programs` turns the app's container settings (`container_spec`, `apps/factory/container`) into
the rows of the process driver the factory may start, among them `docker` (`docker run ...`, one per run),
`docker-kill` (`docker kill`, started by a stop) and `docker-2` (the run in the second place; with a login it mounts the way out of
the second place). The rows point into the `factory_programs` object, which the
caller keeps in place. Wiring the driver into the app is not done yet.

`tests/factory_docker_real_test.c` runs a small image by digest through a real docker. It passes with a "skipped"
line when `/usr/bin/docker` is missing or the image is not pulled, which is always the case inside the CI worker
image.
The real test also runs a small script in a container built from the policy (#297). It has a per-run clone mount and a
planted fake key mounted read-only at `/run/factory/model.key`. The script exits 0 only when:

- the user is not root;
- neither `/var/run/docker.sock` nor `/run/docker.sock` exists;
- `/` is read-only and `/tmp` is writable;
- the key file reads back as planted, is read-only, and the key is in no environment variable.

The argument list never holds the key, only its path.

## The event file's group size

An event file keeps for ever the group size of the build that made it (`group_max` in its header, from `FACTORY_GROUP_BYTES`,
now 8 MiB). A build opens a file only when two things hold:

- the file's group size is not above the build's `FACTORY_GROUP_BYTES`, so that number never goes down;
- no system's step budget is above the file's group size. Files of 3 MiB exist (`FACTORY_FIRST_FILE_GROUP_BYTES`), so no step budget
  goes above 3 MiB. A test holds this: raising the budget past it would shut out every existing history.

`factory_plan_test` also prints the room left in the worst step of each system and fails below 200,000 bytes, so a
module that eats the room is seen at build time.

Otherwise the start stops with "cannot open the event file: it was made for another group size than this build can use" and keeps
every event (a torn end is cut and saved first, as at every start, and a line says so). Then either start the build that made the
file, or give an empty `--dir` and keep the old directory. Files from before the run tools (2 MiB) are in this case.

The free space the server wants before it takes work grows with the group size too: it is now between 32 and 64 MiB.
