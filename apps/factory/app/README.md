# factory.app

The application declaration of `factory`: two systems (`factory` at index 0, system number 1; `factory_front`
at index 1, system number 2), the routes between them, the driver bindings (the clock and the process driver among them; the UI stream
driver takes no bindings, see `apps/factory/root`), the declare-table check (`factory_check`), and the host
template (`factory_host`).
`factory_programs` turns the app's container settings (`container_spec`, `apps/factory/container`) into
the rows of the process driver the factory may start, among them `docker` (`docker run ...`, one per run),
`docker-kill` (`docker kill`, started by a stop) and `docker-2`, `docker-3` and `docker-4` (the runs in the other places; with a login each mounts the way out of
its own place). The rows point into the `factory_programs` object, which the
caller keeps in place. Wiring the driver into the app is not done yet.

The first project has the 41 rows of `enum factory_program`, always the same. For each further project (`more`, at most four) `factory_more.c`
adds 14 rows: those that name a repository, a mirror or an image. They have the same words with the values of their project, and the name ends in `-pN`
(`lib/fmt/project_rows`). All other rows serve every project. `factory_more_test` holds the digest of the first 41 rows, made without a
second project, and that no row names what belongs to another project.

## Where new rows go

The arrays hold only includes, in a fixed order. The rows stand in files of their own, `factory_NAME_KIND.h`, so that two changes with
different names do not meet in one file.

| Array | Where its includes stand | Files, in order |
|---|---|---|
| systems | `factory_app.c` | `factory_work_systems.h`, `factory_front_systems.h` |
| routes | `factory_app.c` | `factory_front_routes.h`, `factory_work_routes.h` |
| bindings | `factory_binding_rows.h` | `factory_first_bindings.h` |
| tables of tools | `factory_check.c` | `factory_work_tables.h`, `factory_front_tables.h` |

A file holds only rows, each with a comma at its end, inside its include guard: no declaration and no include. The bindings of the first two
systems stand mixed, so they share the file `factory_first_bindings.h`. Counts of rows are computed; nobody edits one.

**New rows without a system** (two finished systems are joined, a driver is bound): make `factory_NAME_routes.h` or `factory_NAME_bindings.h`
with a new name, and add one include for it at the end of its array. Put the files into `headers` of `BUCK` and
into `fragments` of `tools/evscopes.toml`. A file that would be empty is not made. The kinds and entries that the rows name have to be known
where the rows are included, so the header of their catalog goes to the includes, and its target to `BUCK`:

| Rows | Header into | Target into |
|---|---|---|
| systems, routes | `factory_app.c` | `deps` of `app` |
| bindings | `factory_app.h` and `factory_bindings.c` | `exported_deps` of `app` |
| tables of tools | `factory_check.c` | `deps` of `app` |

**A new system**: the same, and

1. its file `factory_NAME_systems.h` goes to the end of the list of systems, and its name gets the next place in the enum of `factory_places.h`,
   before `FACTORY_SYSTEMS`. The place is its number in every event file for ever, so systems are added one after the other;
2. `FACTORY_INBOX_BYTES` and the scratch sizes in `factory_host.c` grow by what it needs;
3. `factory_plan_test` says when `FACTORY_PLAN_KINDS`, `FACTORY_PLAN_REFS` or `FACTORY_PLAN_INSTANCES` is too small.

The places that are given (as system numbers): 1 `factory`, 2 `factory_front`, 3 landing, 4 release, 5 workshop, 6 fleet, 7 crew, 8 items,
9 notices, 10 faults, 11 access. A system that is ready before the one with the number before it waits for it.

**Two names added at once.** Two branches that each add a name meet only where both add a line to the same list: the includes of an array, the headers
of catalogs, the lists in `BUCK` and `fragments`. Git then shows both lines as a conflict. Keep both; the order of two includes that are new matters only for
systems.

**May a new route stand in the middle?** Yes. A file finds its routes by their four numbers, not by their place:
`factory_middle_test` opens a file with undelivered records with one more route in the middle, delivers and replays them, and goes back (the older program replays such a file with `fold_only`, `lib/rt/evreplay`). Going back
works when the kind that the route begins at, or the system that it goes into, is new (and for a new kind into a system that is known, when
nothing of it is undelivered). A new route from a kind that is known into a system that
is known is opened, but the older program then refuses the file (`EVLINK_UNSAFE`), at every place in the list. Rows of today are never moved
and never taken out; a route that is not used any more goes to `retired` (`docs/architecture.md`, 6.4).

`tests/factory_docker_real_test.c` runs a small image by digest through a real docker. It passes with a "skipped"
line when `/usr/bin/docker` is missing or the image is not pulled, which is always the case inside the CI worker
image.
The real test also runs a small script in a container built from the policy (#297). It has a per-run clone mount and a
planted fake stand-in for the key mounted read-only at `/run/factory/model.key`. The script exits 0 only when:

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
