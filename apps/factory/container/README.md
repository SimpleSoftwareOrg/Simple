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
| `container_run_list` with `place` 2, 3 or 4 | `docker-2`, `docker-3` or `docker-4` | `docker run` of a run in that place |

`container_spec.place` is 1 (also when it is 0) or 2. `container_policy_check` is told the place of the row and refuses an
argument list whose way out does not belong to it: place 1 wants the source of `/run/factory/out` to end in `/1/box`,
place 2, 3 or 4 in `/2/box`, `/3/box` or `/4/box`, and the source of `/etc/hosts` to be that folder's `hosts`. Without the login's places both
places have the same text.

A list is a row of pieces. Each piece is fixed text with at most one number in it: the run id (filled by the driver
from the request's `run_id`) or a value (filled from the request's argument). Piece 0 is the client path; the
others are the row's argument templates. `container_render` writes the whole NUL-separated argument vector for a
run id and a value, byte for byte as the driver builds it, so tests compare whole lists. The pieces point into the
list's own text: do not copy or move a list once built.

## The run list

| Argument | From |
|---|---|
| the client path | `docker`, an absolute path |
| `run`, `--init` | fixed |
| `--name=<prefix>-<run id>` | `prefix` and the run id |
| `--env-file=<path>` | `env_file`, only when it is set |
| `--volume=<source>:<target>`, `:ro` when read-only | each of `mounts` (at most 5) |
| `--volume=<source>/<run id>:<target>` | a mount with `per_run`: the run's own work tree |
| `--memory=<bytes>` | `memory_bytes`, at least 6,291,456 |
| `--memory-swap=<bytes>` | the same number: memory and swap together, so no swap |
| `--ulimit=core=0` | fixed: no core file |
| `--cpus=<whole>.<three digits>` | `cpu_millis`, 1 to 1,024,000 |
| `--pids-limit=<count>` | `pids`, 1 to 4,194,304 |
| the image | `image`, `<repository>@sha256:<64 hex>` |
| the command | `command`, 1 to 5 words |

The image ends docker's options: every word after it is the container's own argument vector. The run list has no
`--rm`: `run.result` removes the container by name after every end, before the harvest, so nothing else removes it at
the same time (`docker rm -f` of a container that `--rm` is removing ends with 1 while the container may still be
there). `container_harvest_list` builds the harvest's list, the same with `--rm`. `--init`
starts a small init first in the container, so the SIGTERM the driver sends to the attached client, which the
client passes on, reaches the command. The client gets no resource limits of its own (they break a Go program);
the container's limits are the five docker options above.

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
| `mounts` | at most 5 |

No value can start with `-`, so none can become a docker option. Nothing passes through a shell: the driver starts
the client with `execve` and this argument vector, so `;`, `|`, `$( )` and quotes in a word reach the container's
command unchanged. Flags for the command belong in the image's entry program.

The largest run spec gives 28 pieces and 3,835 bytes of text (the harvest one more piece; with agy's login and three command words 28 pieces and 3,691 bytes). A list holds at most 32 pieces and 4,096 bytes, under the driver's 32 templates and 4,096 bytes per row.

## The policy

What an agent container may get is one table, `src/container_policy.c` (#297). `container_policy_check` judges a whole
rendered argument vector against it, and `container_run_list` refuses every list that does not pass.
`container_policy_check_harvest` is the same table for the harvest, the one list `--rm` belongs to.

| Kind | Rows |
|---|---|
| required, exactly once | `--init`, `--name=…`, `--memory=…`, `--memory-swap=…` (a whole number above 0, the same as `--memory`'s), `--ulimit=core=0`, `--cpus=…`, `--pids-limit=…`, and the guards: `--user=1000:1000`, `--cap-drop=ALL`, `--security-opt=no-new-privileges`, `--read-only`, `--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824`, `--env=HOME=/tmp/home` |
| the network, exactly one | `--network=bridge`; `--network=none` for every harvest and for every run of an agent, and only then |
| the harvest only | `--rm`, exactly once; refused for a run |
| with a way out only | `--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777`, exactly once; refused for every other container |
| allowed | `--env-file=…` once, `--volume=…` for the places below |
| never | `--privileged`, `--pid=`, `--network=` (any other), `--net=`, `--device`, `--cap-add`, `--cap-drop=` (any other), `--security-opt=` (any other), `--mount`, `--volumes-from`, `--ipc=`, `--userns=`, `--uts=`, `--cgroupns=`, `--group-add`, `--user=` (any other), `--env=` (any other), `--tmpfs=` (any other), `--ulimit` (any other), `--runtime=`, `-v`, `-u`, `-e` |

An option that matches no row is refused too: the table is an allow-list. Options take only the `--flag=value` form, so
the first word that does not start with `-` is the image.

| Place | Target | Mode |
|---|---|---|
| the run's clone | `/work/repo` | read-write; the source ends with the run id |
| the build cache | `/cache` | read-write; the source ends with the run id, so no run reads another's outputs |
| the prefetched toolchain trees | `/work/repo/gate/toolchains/prefetched` | read-only, shared by every run |
| the stand-in for the model key | `/run/factory/model.key` | read-only, one file: `model.key` of the way out's own folder and no other |
| the run's brief | `/work/brief` | read-only; the source ends with the run id (#300) |
| agy's login | `/run/factory/agy-login` | read-only; never with the stand-in |
| the way out | `/run/factory/out` | read-only (`apps/factory/out`) |
| the names that lead to it | `/etc/hosts` | read-only, one file |

The last two come together, with exactly one of agy's login and the stand-in, or none of the four is there. They come only without a network, and the harvest gets none of them.

**The model key** does not reach the container. `factory-out --login` holds it outside and writes a stand-in into its folder; the policy refuses every
other file at `/run/factory/model.key`, so a key cannot be mounted by mistake.
No `--env=` but `HOME` is allowed, and no key is ever put in an `--env-file`: an environment value shows in
`docker inspect` and in the container's process environment.

A mount source is refused when:

- it is `/`;
- it has an empty, `.` or `..` segment, or a segment ending in `.sock`;
- it equals or lies under `/home`, `/root`, `/run`, `/var/run`, `/var/lib/docker`, `/var/lib/containerd`, `/proc`,
  `/sys`, `/dev`, `/etc`, `/boot` or `/usr`.

So no host root, no home directory and no container runtime socket can be mounted.

**The network** is `none` for a run of either engine: it reaches
listed requests only, through `apps/factory/out`. The harvest of either engine has none: a copy of a login that an agent left behind has no way out there.
The harness's own tools (web search, web fetch, MCP, plugins) are denied in the image's `opencode.json`.

**The root file system** is read-only. `/tmp` is a 1 GiB tmpfs, counted in the container's memory, and `HOME` is
`/tmp/home`. The image finds OpenCode's config through `OPENCODE_CONFIG`. Nothing in `/tmp` can be started.

**No swap, no core file.** `--memory-swap` equals `--memory`, so no page of a container reaches the host's swap file, also no page
of a memory disk; a container that reaches its memory limit has processes ended. Without the option docker gives as much swap
as memory on top. `--ulimit=core=0` sets both limits on core files to 0, and the container cannot raise them: without it a
crashing program leaves its memory as `core.N` in the run's folder on the host. Both hold for every run and the harvest.

A run with agy's login
gets a second 2 GiB tmpfs, `/run/factory/tmp`, for the programs that a build makes and starts (#839); it counts in the container's
memory as well. The login's copy is under `HOME`, not there. `build.sh linux` uses none of it, and nothing stays after either. The
most that `gate_job.sh` held of its 2,048 MiB grows with JUI; compare the next one with these:

| JUI's main | most in `/run/factory/tmp` | the container's memory peak, of 8,192 MiB, with `build.sh linux` |
|---|---|---|
| 23 December 2026 | 907 MiB | 3,644 MiB |
| 24 December 2026, c3d7439 | 994 MiB | 3,874 MiB |
| 24 December 2026, fccfce8e | 1,053 MiB | 3,979 MiB |
