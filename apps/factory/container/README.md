# apps/factory/container: the docker argument lists

A pure library of the `factory` app (#292): no I/O, no allocation, no writable data. It lives in the app, not in
`systems/factory_work`: a subsystem helper may serve only its own modules, and these lists are the app's process-driver
rows. The `run` modules take the same program names from `systems/factory_work/run/run_names`; a test of the app
checks that the two agree. From the app's container
settings (`container_spec`) it builds the two argument lists the factory runs through the process driver
(`lib/drv/proc`):

| List | Driver row | Program |
|---|---|---|
| `container_run_list` | `docker` (`container_run_program`) | `docker run`, the run itself |
| `container_kill_list` | `docker-kill` (`container_kill_program`) | `docker kill`, started by a stop as a second child |

A list is a row of pieces. Each piece is fixed text with at most one number in it: the run id (filled by the driver
from the request's `run_id`) or a value (filled from the request's argument). Piece 0 is the client path; the
others are the row's argument templates. `container_render` writes the whole NUL-separated argument vector for a
run id and a value, byte for byte as the driver builds it, so tests compare whole lists. The pieces point into the
list's own text: do not copy or move a list once built.

## The run list

| Argument | From |
|---|---|
| the client path | `docker`, an absolute path |
| `run`, `--rm`, `--init` | fixed |
| `--name=<prefix>-<run id>` | `prefix` and the run id |
| `--env-file=<path>` | `env_file`, only when it is set |
| `--volume=<source>:<target>`, `:ro` when read-only | each of `mounts` (at most 2) |
| `--volume=<source>/<run id>:<target>` | a mount with `per_run`: the run's own work tree |
| `--memory=<bytes>` | `memory_bytes`, at least 6,291,456 |
| `--cpus=<whole>.<three digits>` | `cpu_millis`, 1 to 1,024,000 |
| `--pids-limit=<count>` | `pids`, 1 to 4,194,304 |
| the image | `image`, `<repository>@sha256:<64 hex>` |
| the command | `command`, 1 to 5 words |

The image ends docker's options: every word after it is the container's own argument vector. The container is
removed by `--rm`, which the daemon applies when the container ends, even when the client was killed. `--init`
starts a small init first in the container, so the SIGTERM the driver sends to the attached client, which the
client passes on, reaches the command. The client gets no resource limits of its own (they break a Go program);
the container's limits are the three docker options above.

## The kill list

`<client> kill --signal=KILL <prefix>-<value>`, the value being the stopped run's id.

## Checks

`container_spec_ok`, and both builders through it, refuse a spec unless:

| Value | Rule |
|---|---|
| `docker`, `env_file`, mount `source` and `target` | absolute, at most 256 bytes, segments of letters, digits, `.`, `_`, `-`, never empty, `.` or `..` (so never `:`, `,`, a space or a control byte) |
| `prefix` | 1 to 32 bytes of lower-case letters, digits, `.`, `_`, `-`; first a letter or a digit |
| `image` | a lower-case repository (letters, digits, `.`, `_`, `-`, `/`, first a letter or digit), then `@sha256:` and 64 lower-case hex digits; no tag, no registry port |
| `command` | 1 to 5 words, each 1 to 256 bytes of printable ASCII without space, never starting with `-` |
| `mounts` | at most 2 |

No value can start with `-`, so none can become a docker option. Nothing passes through a shell: the driver starts
the client with `execve` and this argument vector, so `;`, `|`, `$( )` and quotes in a word reach the container's
command unchanged. Flags for the command belong in the image's entry program.

The largest spec gives 17 pieces and 3,247 bytes of text, under the driver's 16 templates and 4,096 bytes per row.
