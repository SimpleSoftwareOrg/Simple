# factory.root

The `factory` binary (`simple//apps/factory/root:factory`) and its `hostsim` test. `main.c` calls
`root_main(&factory_root_config, count, words)`.

Sign-in uses today's `issuer_kind` (`FACTORY_MCP_SIGNIN_ISSUER`) and `keys_selector` (`signin.keys`) path.

The binary adds the UI stream driver (`lib/drv/uistream`, #275) as a ninth root driver row: id 9, slot 7 (the
socket driver moves to slot 8). It listens on `<--dir>/ui.sock` with mode `0600`, pushes `ui.opened`,
`ui.action` and `ui.closed` into the `factory` system's `screen` subsystem, and draws the `screen.count`
selector with `screen_press_render` through `lib/view/uiscreens` (`factory_screens.c`, one surface).
`main` builds the row table with `factory_drivers_ready()` before `root_main`; tests do the same before
`hostsim_init`, and use the Unix twin (`factory_stream_use(hostsim_unix_table(), &twin)`), calling
`hostsim_unix_crash` between a stop and the next start. `tests/factory_screen_test.c` is the skeleton screen
end to end (#280): three presses, restart, two clients.

## The run screen (#294)

The binary adds the process driver (`lib/drv/proc`) as a tenth root driver row: id 10, slot 8 (the socket driver
moves to slot 9, the last). It runs the rows of `apps/factory/app` (`factory_programs.c`, and `factory_more.c` for each further project) (the agent and
the harvest container, clone, brief, issue list, scan, publish, discard and pull request checks) with the work root `<--dir>/work`; each run's directory is made there
(`factory_dirs_open`, mode `0700`). The instance key is the file `proc.key` in the data directory (16 letters or
digits, made once), so a restart sweeps the children of the earlier start (#291).

The screens glue draws two surfaces from one copy of the state, taken after every commit: `skeleton` from `screen.count` (#280)
and `run` from `run.screen`, `run.ledger` and `run.issues` (`run_screen_look`). After the surfaces, it sends each client the run's new output lines as
`juiAppendLog` messages (`run_screen_append`), at most one batch a second. `tests/factory_run_test.c` is the run
screen end to end: Start with an issue, three chunks of output, Stop, a Publish that is refused, a late client after a restart, and
that the agent's stdout reaches no client. `tests/factory_orders_test.c` gives the same orders by MCP, up to the pull request and
the discard, and holds that a patch with the model key, or one that could not be checked, cannot be published. Every hostsim test runs
the process driver on `simproc` (`tests/procs_twin.c`).

## A run that continues another (#302)

`factory_again` with a run number and a note starts a new run from a finished patch: the issue is read again, the brief gets the old base and the
quoted note, the scan looks at that brief before it is put in place, the clone gets the old patch by its hash and is compared with it, then the
container starts. While the new run works, the old one cannot be published; afterwards each can, as one commit on the base. `tests/factory_again_test.c`
holds that way with both engines, and that the note is in no argument, answer, line or request, only in the question, `run.follows` and the brief. Checks
that the agent reports may repeat it: they are shown by `factory_said` before Publish, because the pull request gets them.
`tests/factory_again_halt_test.c` has a restart at each step, the refusals and the try after the third. `tests/again_watch.c` notes every program that is
started, with all its arguments, as one letter each, so a test compares the whole order at once. A key in a note is refused, but the question with
the note is in the event file by then: such a key has to be replaced.

The files that are looked at before a start because a key or a login lies in them are read by `apps/factory/keyfiles`.

## The projects

`projects.conf` in the data directory names the projects that the factory works on (`apps/factory/projects/README.md` has its lines). It is read
once at the start. A file that is wrong, not whole, longer than 8,192 bytes or not readable stops the start with one line that says what and
where. Without the file the factory works on the one project of its settings, as before.

With the file, project 1 has its repository, label, image and tools from there. `FACTORY_TOOLCHAINS` and
`FACTORY_ISSUE_LABEL` may still be given, but one that says something else than the file stops the start by its name. `FACTORY_AGENT_IMAGE` counts
before the `image` of project 1 in the file: every version of the factory brings its own (`apps/factory/package`). `FACTORY_AGENT_IMAGE` stays the
switch: without it every project runs the placeholder. Each further project N gets command rows of its own (`apps/factory/app/README.md`), with its image
and tools, and the mirrors `work/mirror-pN` and `work/gate-mirror-pN`. A project without `gate_repository` has no mirror of a gate. The `tools` of a further
project must be an existing folder that a container may see, else the start stops with one line that names the project. For project 1 it is the line of
`FACTORY_TOOLCHAINS`. A closed further project needs none. Nothing asks for the rows of a further project yet: runs name their project later.

Each start compares the list with the book of the projects in the log (`projects.book`) and writes one `project.set`, with the next version, for every
project whose settings are new or changed. A project that is no longer in the file is closed. A start without a change writes none. When the log says that a
number belongs to another repository, or the book has no room, the start stops with one line and no `project.set` is written. Without the file the one project of
the settings is written the same way.

## How many runs at once

`FACTORY_RUNS_AT_ONCE` of the credentials file is `1`, `2`, `3` or `4`; without it, `1`. Any other value stops the start. The
program records `run.limit` when the number differs from the one `run.ledger` holds.

## A real agent run (#299, #300, #301)

Six local settings of the credentials file name what a run needs. Nothing is copied from any of them.

| Setting | Value | Without it |
|---|---|---|
| `FACTORY_AGENT_IMAGE` | the agent image, `<name>@sha256:<64 hex>` | a `busybox` placeholder writes a numbered line to stderr each second for ten minutes |
| `FACTORY_MODEL_KEY_FILE` | the model key file, mode `0600` or narrower; never mounted: the way out reads it | refused at start when an image is set |
| `FACTORY_OPENCODE_OUT_DIR` | the folder whose `1` to `4` are each the `--dir` of a `factory-out --program opencode` | refused at start when an image is set and `FACTORY_ENGINE` is not `agy` |
| `FACTORY_TOOLCHAINS` | the prefetched toolchain tree; mounted read-only | the run has no toolchains |
| `FACTORY_SCAN_FILE` | the `factory-scan` of a folder made from `apps/factory/leaks`, for both engines; it looks for the model key or the login, and for every other known token, before anything is shown or published | refused at start when an image is set, also when `factory-scan`, `factory-said` or `leaks.toml` there is not that of this build |
| `FACTORY_GH_CONFIG_DIR` | an existing `gh` configuration directory, given to `gh` as `GH_CONFIG_DIR`; never mounted into a container; a start is refused while its login file `hosts.yml` is open to the group or others, and the line names the `chmod` that closes it; its `HOME` is always `<--dir>/work/gh` | `<--dir>/work/gh` |
| `FACTORY_ISSUE_LABEL` | the label of the issues that are listed: 1 to 48 letters, digits, `_` and `-`, not beginning with `-` | `factory` |
| `FACTORY_DISK_ROOTS` | up to 5 `factory-disk watch` roots joined by `,`, at most 1,024 bytes, for example `/srv/disk:50:1:mount:-private,/srv/other:20:0` | only the factory's own three roots |

`factory-disk` must lie beside `factory-scan` when `FACTORY_DISK_ROOTS` is set.
Without the setting a start without the program works: the watch is off and one record says why (2).
Without `FACTORY_AGENT_IMAGE`, a placeholder path is used.
A root is `PATH:FLOOR:DEPTH`: FLOOR is the least free space in GiB (0: no warning), DEPTH 1 measures each folder directly below it, 0 only the free space. `apps/factory/disk_watch/README.md` explains every option.
Names of folders directly below a root are stored in the factory's log for ever; `:-NAME` hides a name while the folder is still measured.
`:!NAME` leaves a folder out, so the program never opens it, for example `/srv/disk:50:1:!private`.
Only a folder directly below a root can be left out.
A start is refused when `FACTORY_DISK_ROOTS` is invalid or repeats a path, or when it is set and `--dir` is longer than 53 bytes; the refusal never echoes the value.
Without the setting a longer `--dir` starts as before: the watch is off and one record says why (3).

A bad value stops the start of the binary with a line that names the setting. The key file and the toolchains are
checked again at the first step of every run (`factory_dirs_open` of `gh`), because docker would make a missing mount
source as an empty directory owned by root; a run is then refused.

Start with an issue number, on the screen or by the tool `factory_start` (#302), runs, in order: `run.brief` (the issue by `gh`, the base and
the agent rules from the mirror, the brief into `<--dir>/work/briefs/<run id>`), `run.clone` (the clone in
`<--dir>/work/runs/<run id>`) and `run.container`. The operator makes the two mirrors once:
`git clone --mirror <url> <--dir>/work/mirror` and the same for the `gate` submodule in `<--dir>/work/gate-mirror`; the
factory only reads them. At start the binary makes the empty hooks directory `<--dir>/work/hooks`. When a run's directory is
opened, its build cache `<--dir>/work/cache/<run id>` and the toolchains' mountpoint in the clone are made too, so the
factory's user owns them. The container gets 10 GiB, 6 processors and 2,048 processes.
