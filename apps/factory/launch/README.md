# factory launcher

One command starts the factory and JUI's Linux window connected to it, and stops both. It is a bash script, not a C program: it only
checks, clones and supervises processes, and needs no build.

## Build both programs

In Simple: `gate/tools/buck2 build simple//apps/factory/root:factory --show-output`, and the same for
`simple//apps/factory/scan:factory-scan`, `simple//apps/factory/said:factory-said` and `simple//apps/factory/disk:factory-disk`; put these into the folder that `apps/factory/leaks/README.md` describes, under the names it gives them (`factory-disk` is needed only for `FACTORY_DISK_ROOTS`). In JUI: build the Linux app as its README says.
Build the agent image: `apps/factory/image/fetch-claude FOLDER` brings the pinned Claude Code into a folder, and `apps/factory/image/build.sh FOLDER` prints
the Id for `FACTORY_AGENT_IMAGE`.

## Settings

A file of `NAME=value` lines that is yours and not in the repository. It is read line by line and never run; a value is taken as it
stands. Empty lines and lines that start with `#` are skipped.

| Name | Value |
|---|---|
| `FACTORY_AGENT_IMAGE` | the agent image by digest, `factory-run@sha256:<64 hex>` |
| `FACTORY_MODEL_KEY_FILE` | a file holding the model key, readable by you alone (mode 0600) |
| `FACTORY_SCAN_FILE` | the `factory-scan` of a folder made from `apps/factory/leaks`, absolute path, for both engines; its README says what lies beside it, and `factory-disk` when `FACTORY_DISK_ROOTS` is set |
| `FACTORY_TOOLCHAINS` | the prefetched toolchain trees |
| `FACTORY_GH_CONFIG_DIR` | the configuration directory of a signed-in `gh` |
| `FACTORY_JUI_URL` | where JUI is cloned from (a URL or a local mirror) |
| `FACTORY_GATE_URL` | where JUI's gate submodule is cloned from |
| `FACTORY_ISSUE_LABEL` | the label of the issues that are listed; may be left out, then it is `factory` |
| `FACTORY_DISK_ROOTS` | up to 5 `factory-disk watch` roots joined by `,`, at most 1,024 bytes, for example `/srv/disk:50:1:mount:-private,/srv/other:20:0`; may be left out |

Names of folders directly below a root are stored in the factory's log for ever; `:-NAME` hides a name while the folder is still measured.
`:!NAME` leaves a folder out, so the program never opens it, for example `/srv/disk:50:1:!private`.
Only a folder directly below a root can be left out.

More names may be there:

| Name | Value |
|---|---|
| `FACTORY_RUNS_AT_ONCE` | `1` (also when the line is absent), `2`, `3` or `4`: how many runs are prepared or work at one time |
| `FACTORY_ENGINE` | `opencode` (also when the line is absent) or `agy`; each run at one time has a way out of its own. When the settings of both are there, this line alone changes the engine |
| `FACTORY_MODEL` | the engine's model, `opencode-go/NAME` or `gemini-NAME`; without the line the build's own choice |
| `FACTORY_AGY_LOGIN_DIR` | for `agy`: the folder agy signed in with, mode 0700, its login file 0600; no `FACTORY_MODEL_KEY_FILE` is needed then |
| `FACTORY_AGY_OUT_DIR` | for `agy`: the folder `DIR` whose `1` to `4` are each the `--dir` of one running `apps/factory/out/factory-out` (as many as `FACTORY_RUNS_AT_ONCE` says) |
| `FACTORY_OPENCODE_OUT_DIR` | for `opencode`: such a folder too, not the one of `agy`; each `factory-out` there runs with `--program opencode --login FACTORY_MODEL_KEY_FILE` |
| `FACTORY_PROJECTS_URL` | where the repositories of further projects are cloned from, `https://github.com` without the line; `/OWNER/NAME.git` is added |

With both engines the launch starts the factory only if the scan finds made-up tokens (`--self-test`); the program of `apps/factory/scan` alone cannot, and
is refused. The factory itself compares the scan's files with its own build at the start and before every run. The way out must answer too.

The launch also tries the scan on made-up files, once with a made-up login and once with a made-up model key: `factory-scan SECRET --plain FILE` must
find it in one file and nothing in another. They lie in `scan-check` below `--dir` for that moment. The real key and login are not used for that. A scan that cannot do it is refused.
Then the launch asks the scan only for the form of the real file (`--kind`): a login for `agy`, a key for `opencode`. Any other file is refused, and
nothing of it is printed.

The launch needs 20 GB free, 30 GB with two runs at once, 42 with three, 54 with four: a run leaves up to 11.5 GB. A Start does not look at the disk again. When the number goes
from 2 to 1 while two runs work, both go on to their end, and nothing new starts until fewer than one works. Each run
may take 10 GiB of memory, and 2 GiB more are kept for a harvest container that is late to leave. With two runs the launch
refuses a machine with less than 32 GiB in all (42 with three, 52 with four), and one whose memory `free` does not tell. With less than 22 GiB available (32, 42)
it starts with as many runs as fit, says so, and writes that number into the settings. Processors are not checked: each box may use six, so four may take
4 x 6 = 24.

A version that knows only two runs refuses `3` and `4` at its start. So raise the number only after the trial of the first version that knows them, and set
it to 2 or less before going back.

With `agy` and more than one run the launch also asks the way out of every place, and each must answer 403 (not 429, which says that this hour's requests are used up).
No two may be one folder or have the same `ca.crt`. A setting that names the folder of one place (the old form, `DIR/box`) is refused by name.

## The toolchains folder for agy

JUI's builds and checks start programs that they download, and an agent's container has no network. This makes a folder that brings them along:

```
apps/factory/launch/tools-folder TREE TOOLCHAINS ARCHIVES OUT [A2UI]
```

`TREE` is JUI's main, checked out by you and never an agent's tree: its `tools/outside/programs.tsv` names every such program, one row for
each, with its place below `jui-tools/`, its SHA-256, the address of its archive, the archive's own sum and the program's name there. A new
program or version is a row there and needs no change here. `ARCHIVES` is a folder with those archives, which you download, each under the last part of its address.
`TOOLCHAINS` is the folder of prefetched toolchain trees, of which `jui-tools/` is left out; its links are kept when they stay inside it. `OUT`
is a new folder with copies of the trees and `jui-tools/`, and `FACTORY_TOOLCHAINS` names it. The script downloads nothing. When an archive is
missing it names each one, and then, or when a sum is wrong, a link leads out or `OUT` exists, it makes nothing. An archive is held to its sum before
anything is unpacked, and a program has at most 256 MiB. `A2UI` is a git checkout of a2ui: its suites and catalogs, at the commit that
`TREE/conformance/a2ui.version` names, go to `jui-tools/a2ui-COMMIT`, where JUI's closing checks look for them; without them those checks say that
the suites did not run.

The launcher compares that list, from its own local mirror and without a network, with the programs in `FACTORY_TOOLCHAINS`: each must be there with
its sum. It says which are missing at each start, as its last line, and once more when that changes while the factory runs (it looks after each
refresh, one minute apart). It refuses nothing, because other projects need none of these programs; without a list in the mirror it says "could not
be compared". The line goes to the launcher's stderr. An operator's script that starts the launcher as a service has to show the end of that output,
or nobody reads it; later warnings can push the line out of a short end.

## Start and stop

```
apps/factory/launch/launch --dir DIR --factory FACTORY --jui JUI --settings FILE [--port 18120] [--no-window] [--refresh 60] [--fetch-timeout 120]
```

It checks everything first and names all that is wrong. The first start clones both repositories, which takes a while; later both
are fetched at the start and every `--refresh` seconds.

Each mirror holds `refs/heads/main` alone, with no tags: a run's clone takes every object its mirror holds, so a mirror with other
branches or pull request heads would hand the agent commits that anyone may have written. A mirror with another fetch line (an older
launcher made a full one) is set aside as `<name>.aside-<time>` and cloned again. A run does not fetch: it can start up to one
refresh behind `main`. The mirror is never packed by itself, so that nothing is removed under a run that is cloning; removing it
makes a new one. Each fetch of an existing mirror is limited to `--fetch-timeout` seconds
(default 120, with a 10 s grace before `SIGKILL`); on timeout it warns and goes on. It then prints the socket, the MCP address and a command for agents, and
starts the window with `--connect unix:DIR/ui.sock` and your environment (choose the Vulkan driver there). A `jui-linux` that takes
`--title` is called "Factory"; the launcher looks for the option in the program, because an older one ends at a word it does not know.

Close the window, or send `launch` SIGTERM or SIGINT, and both end; the exit code is the factory's. If the factory ends first, the
window is ended and the exit code is 1. `--no-window` runs until SIGTERM. A run's container that is still there is left to the
factory's restart rules.

## Calls

```
apps/factory/launch/factory-call --dir DIR ACTION [JSON]
```

One MCP call of the tool `factory`. It prints the answer's text; exit 1 for a tool error, 2 when there is no answer. The token goes
to `curl` on stdin, so it is in no process list.

For an MCP client, give the header from an environment variable and do not write the token into its configuration:

```json
{
  "mcpServers": {
    "factory": {
      "type": "http",
      "url": "http://127.0.0.1:18120/mcp",
      "headers": { "Cf-Access-Jwt-Assertion": "${FACTORY_LOCAL_TOKEN}" }
    }
  }
}
```

`FACTORY_LOCAL_TOKEN` is the value of `ACCESS_LOCAL_TOKEN` in `DIR/credentials`.

## More than one project

`DIR/projects.conf` (`apps/factory/projects/README.md`) lists the projects. Project 1 is the one of the settings file. For
every further project that is not closed the launcher checks that its image is here and that its folder of `tools` exists, and names what is
missing. Then it makes `work/mirror-pN` from `repository` and `branch`, and `work/gate-mirror-pN` when there is a `gate_repository`; both are
fetched like the first ones. A mirror whose repository is another one in the file now is set aside and cloned again.

The projects share one start: when the first clone of a further project fails, the launcher stops and says which one, and a clone has no time limit. Later
a fetch that hangs costs the others up to `--fetch-timeout` seconds per mirror in each round. Close a project to start without it. The factory itself reads the whole file and checks the rest.

## What is in DIR

| Path | What | May it be deleted when stopped |
|---|---|---|
| `events.raw`, `blobs/`, `proc.key` | the factory's history | no: it is the factory |
| `credentials` | the local token and the settings; the settings lines are rewritten at each start | yes: a new token is made |
| `work/mirror`, `work/gate-mirror`, `work/*mirror-pN` | what runs are cloned from | yes: cloned again |
| `projects.conf` | the projects; yours | no: you wrote it |
| `work/*.aside-*` | mirrors an older launcher made | yes |
| `work/runs/`, `work/briefs/` | each run's clone and brief | only those of ended runs |
| `work/hooks`, `work/gh` | empty directories the factory uses | yes |
| `factory.log`, `launch.lock`, `port`, `ui.sock` | this start | yes |

## Test

```
apps/factory/launch/tests/launch_test.sh [PART]
```

Stand-ins for docker, git, gh, curl, jq and both programs: no network, no container, no window. The stand-in's socket is a copy of `tests/stand_in.sock`,
which the C tests lay beside the script; where there is none, `node` makes one. A name runs one part, no name all of them. A part that needs a program which the machine does not have says so and ends with 3.

The parts in `real_parts` are about what `jq` reads: the calls of `factory-call`, and the form of a key or login file as `factory-scan`
sees it. They use the machine's own `/usr/bin/jq`, and `mirrors` the real `git` on repositories it makes. The image in which the
build's tests run has neither.

Three test programs run the parts in `parts` in each build, each as a test of its own: `launch_program_test` (the window, stops and scans),
`launch_login_test` (the login's folder and the way out) and `launch_settings_test` (places, missing programs, room and numbers).
`tools_folder_program_test` runs those of `tools-folder`. The `checks` job of `.github/workflows/ci.yml` runs the whole script, the real
parts too, on the hosted runner. A new part needs its line in `parts` of the script and a test in the program of its kind.
