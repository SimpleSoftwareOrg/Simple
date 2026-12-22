# factory.app

The application declaration of `factory`: two systems (`factory` at index 0, system number 1; `factory_front`
at index 1, system number 2), seven routes between them, 16 driver bindings (today's drivers, and the clock and the process driver for runs; the UI stream
driver takes no bindings, see `apps/factory/root`), the declare-table check (`factory_check`), and the host
template (`factory_host`).
`factory_programs` turns the app's container settings (`container_spec`, `apps/factory/container`) into
the two rows of the process driver the factory may start: `docker` (`docker run ...`, one per run) and
`docker-kill` (`docker kill`, started by a stop). The rows point into the `factory_programs` object, which the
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
