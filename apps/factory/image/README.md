# factory agent image

What a factory run's container holds: a layer on a local base image that has OpenCode, agy, Buck2 behind `b2`, `git`, `jq` and the
tools JUI's checks call. The layer adds two commands, the log formatter, Claude Code and the settings of the three programs. The Dockerfile
names the versions of OpenCode and agy in the base (`FACTORY_OPENCODE_VERSION`, `FACTORY_AGY_VERSION`), and the image test compares them with
what the programs say of themselves. It also names the version and the SHA-256 of Claude Code, as the vendor publishes them; the
build refuses a program with another sum. The base of JUI is built outside this
repository, that of Simple by `simple/build-base.sh`, which downloads; neither can be rebuilt bit by bit (issue #296). `build.sh` itself downloads
nothing and has no network.

```
apps/factory/image/fetch-claude FOLDER        # downloads the pinned Claude Code into FOLDER, or finds it there; checks its sum
apps/factory/image/build.sh FOLDER [TAG [BASE]]   # default factory-run:1 on the image factory-agent:3; prints the image Id
apps/factory/image/tests/image_test.sh TAG SIGNS   # no network, no model; ends with "image_test: ok"
```

`SIGNS` is the built program `//apps/factory/image:image-signs`. It says what `lib/fmt/agentrow` makes of an agent's output; the image test gives it
what the image's Claude Code prints without a login. The factory does not read with `agentrow` yet, so this shows only that it could.

The factory runs an image by digest (`<name>@sha256:<64 hex>`, the Id `build.sh` prints).

## The container

| Path | What |
|---|---|
| `/work/repo` | the run's clone, read-write |
| `/cache` | the run's cache: temporary files, OpenCode's data, Buck2's client copy |
| `/work/brief/brief.md` | the run's brief, read-only; line 3 names the base commit (40 hex) |
| `/run/factory/model.key` | the stand-in for the model key that the way out made (`stand-in-…`), read-only, for `factory-agent` with OpenCode only |
| `/run/factory/agy-login` | in place of the key, for `factory-agent agy` only: the folder with agy's login, read-only |
| `/run/factory/claude-token` | in place of the key, for `factory-agent claude` only: the file with its login, read-only |
| `/run/factory/out`, `/etc/hosts` | the way out of this engine and the names that lead to it, read-only |
| `/run/factory/tmp` | `TMPDIR`, a memory disk on which programs start |
| `/work/repo/gate/toolchains/prefetched` | prefetched toolchain trees, read-only. Make the directory in the clone first, else Docker makes it as root |

## One base for each project, one layer for all

`build.sh` puts the same layer on any base. `factory-agent:3` is the base of JUI. The base of Simple is made here:

```
apps/factory/image/simple/build-base.sh TREE [TAG]     # default factory-agent-simple:2; TREE is a checkout of Simple with gate/; needs the network
apps/factory/image/factory-downloads fetch GATE STORE   # every pinned download of the gate into the folder STORE; needs the network
apps/factory/image/simple/unpack-compiler.sh TAG TREE STORE   # the compiler of TREE/gate, unpacked once into STORE; no network; TAG is an image of build.sh
apps/factory/image/simple/keep-compiler.sh STORE WORK TAG   # for a timer: lays the compiler of main's gate when it is missing; needs the network
apps/factory/image/tests/simple_test.sh TAG TREE STORE  # no network, no model; TREE stays as it is; ends with "simple_test: ok"
```

It needs the images `factory-agent:2` and `factory-agent:3`. It holds the packages of Simple's build image at their pinned versions, the pinned Buck2 behind `b2`, and the tools of the debt check, made by
the script that the hosted checks use. `CHROME` names a program that this base does not have.

## Builds without a network

Simple's gate downloads its compiler while it builds. In a run STORE is mounted where JUI has its trees, at
`/work/repo/gate/toolchains/prefetched`, as `SHA256/NAME`. `factory-agent` then calls `factory-downloads serve`: the addresses in the `BUCK` files of the
run's own copy of the gate name a small server of this box on `127.0.0.1:8792`. Every SHA-256 stays, so Buck2 still checks each byte. A download that is
not in STORE keeps its address, and a build that needs it fails. The harvest does not show these changes, and `git status` leaves them out. For a
folder without such names nothing happens, and `git status` stays as it was.

The compiler is unpacked once for all runs. `simple/unpack-compiler.sh` builds it in a box of the image from the stored downloads and compares every file
with the gate's own `toolchains/llvm.manifest`. Only then the folder gets its name, `STORE/trees/SUM`: the SHA-256 over the sums of `llvm.manifest`, `BUCK`
and `fetch.bzl` of `gate/toolchains`, so a changed rule has another name too. TREE is your own unchanged checkout, never an agent's, because a program of its
gate runs outside a box. When it is killed, `STORE/trees/*.part.*` and its folder below `TMPDIR` stay and may go.

At the first start in a clone `serve` compares the folder with the manifest again and makes `:llvm` of the run's own gate this folder, which the run can only
read: no copy of the archive, nothing to unpack. When the folder is missing or a link, when one file differs, or when the run's gate has another rule, another
manifest, none, or names its compiler in another way, `serve` says what is wrong and ends with 66, and the run ends before its agent starts. No run unpacks a
compiler by itself or uses another one, so a gate with other `toolchains` needs `unpack-compiler.sh` before its first run. `factory-downloads archives` is
`serve` without the compiler; only `unpack-compiler.sh` uses it. The sysroot is small and has links that lead nowhere, which Buck2 refuses in a source
folder, so each run still unpacks it.

A machine that runs Simple calls `simple/keep-compiler.sh STORE WORK TAG` every few minutes. It reads the tip of Simple's `main`; when that moved, it fetches this
one commit and its gate into its own folder WORK, and `factory-downloads name GATE` names the compiler. For each new tip `factory-downloads fetch` brings
what is missing in STORE, and a folder that is there is compared with the manifest once. One that is missing is laid by `unpack-compiler.sh`. `WORK/state` is one line for a watch:

- `is there: SUM`
- `is being laid since ...`
- `MISSING since ...: runs of Simple end at their start, because ...` and exit 1
- `MISSING since ...: ..., so builds of Simple that need a new download fail` and exit 1
- `UNKNOWN since ...: the gate of main cannot be fetched` and exit 1
- no file: the line could not be written

When main cannot be read, it ends with 1 and the line stays as it was. After a kill the line can be old until the next call, which also clears its own
folders in WORK; `STORE/trees/*.part.*` stays, as above. It lays nothing when fewer than `KEEP_FREE_GB` (10) are free. A folder that it laid has a mark `SUM.main` beside it, and only such a folder is ever removed: a week after main
left it, before the free space is measured, and not while a container named `factory-...` runs. The program runs outside a box. Of the gate it calls only `tree_manifest.sh` there, from main's own pin.

## Chrome for web tests

`CHROME` names `/opt/google/chrome/factory-chrome`, which starts the base image's Chrome with `--no-sandbox`: the run policy
refuses the namespaces Chrome's own sandbox needs, so the container is the only boundary. The wrapper sits beside Chrome because
JUI's web tests look there for the bundled SwiftShader driver.

## factory-agent [opencode-go/MODEL]

Runs OpenCode once on the brief (default model `opencode-go/deepseek-v4.1-flash`). Exit 64: bad arguments; 66: no brief, or no
stand-in for the key; 69: no way out; 75: the runs before used up this hour's requests; 77: it went silent; otherwise OpenCode's
exit code, but 1 when that is 69, 75, 76 or 77 (see below).

- stdout: the agent's JSON event stream, one event per line, unchanged.
- stderr: one short line per event (`factory-log` reads both OpenCode `type` lines and agy `event` lines; step starts, `ACTIVE`
  updates, `init` and `user_input` are left out, and the key is replaced by `[key]`), and whatever OpenCode itself writes there. An event of
  an unexpected shape gives the line `event: unreadable`; stdout has it unchanged like every other.

For both engines `JUI_TOOLS_CACHE` is `/cache/jui-tools`, a folder of this run alone. For each folder below `jui-tools/` of the mounted toolchains
folder that holds a program (`../launch/tools-folder` makes them) it holds a link, so JUI's checks use that program and download nothing; through
the link nothing can be changed, because the mount is read-only. Any other version JUI's script downloads beside it, into the run's cache, which a
discard removes. No engine's container has a network, so the two checks that need esbuild fail when the folder is outdated.

The container has no network and does not hold the key: `/run/factory/model.key` is a stand-in, and `apps/factory/out` puts the real key into the one
request that OpenCode needs. A file there that is no stand-in is refused (66) before anything starts. The way out is opened and asked as for agy
(below), and `TMPDIR` is the same memory disk; OpenCode trusts the way's certificate through `NODE_EXTRA_CA_CERTS`.
OpenCode also asks for its list of models, for its account's settings and for a title by another model. None of the three gets out; it goes on
with the list that it brings along and asks the run's own model for the title (measured with 2.2.0).

## factory-life LOOK-MS CPU-STAT PROGRAM [ARGUMENT]...

`factory-agent` starts every engine through it, with one look a minute (60,000 ms). A sign of life is a byte
from the agent's standard output (error output alone does not count: a program that only writes errors is not at work), or at least a
twentieth of one processor used by the whole box (`usage_usec` of `cpu.stat`) since the last look. After 12
looks without one it ends the agent and exits with 77; every sign starts the count anew. So a command that prints nothing for long goes on
while it works, and one that hangs is ended too. After the agent has ended, the signs of life are watched on until its output closes; after
12 looks without one, reading the output is stopped, one line on error output says that something still held it, and the agent's own code
is passed on. When `cpu.stat` cannot be read, nothing is ended. The clock is in the box, so nothing outside the
box resets it. The agent's own end is passed on, but 77 as 1 with one line on error output that names 77.

Measured on the last 100 runs: up to 72 s without a line while no command was open, up to 964 s during one; a closing check used 0.6 to 6
processors, a waiting box less than a hundredth of one.

## factory-agent agy gemini-MODEL

Runs agy once on the same brief. `FACTORY_ENGINE=agy` starts it. Exit 64: bad arguments; 66: no brief or no
login; 69: no way out; 70: the event stream could not be read; 75: the runs before used up this hour's
requests; 76: agy failed and the sign-in server gave no answer; 77: it went silent; otherwise agy's exit code. 69 comes only from the check
before the start, because the page tells what to do about it: when the agent itself ends with 69, 75, 76 or 77, that is passed on as 1 and the log has the true one.

- **No answer is not a refused login.** agy says "authentication failed" also when its sign-in got a 502. So the start and a failed
  end ask the way out what it counted: sign-ins asked, waiting since the last answer, and refused. 76 means that between the two
  one was asked, the last ones got no answer (502, 503, 504, nothing at all, or the way out itself is gone) and none was refused
  (400, 401, 403). The run's cause is then "no answer from the service, the login is not to blame" in place of "the model key was
  not accepted". An agy that ended by a signal (128 or more) keeps its code, so that half-done work is never offered for
  publishing. The counts belong to one way out, and each place has its own, so another run's sign-ins do not count.

- **The login.** agy renews its login in place, so it gets a copy: the mounted folder is copied to `$HOME/.gemini`. The original is never
  written. The start is refused when `$HOME`, `/tmp/factory-agy` or `/run/factory/tmp` is not on a memory disk, when
  `/sys/fs/cgroup/memory.swap.max` is not 0 or cannot be read (a memory disk can be swapped out), and when a core file may be
  written (`ulimit -H -c` is not 0). The copy is removed after
  the run, and it is gone with the container in any case.
- **Temporary files.** `TMPDIR` is `/run/factory/tmp`, a memory disk of 2 GiB on which programs start, so that a build can run what it
  made (#839). The start is refused (66, nothing copied) when nothing starts there, or when something starts in `$HOME`, beside the login.
- **The way out.** The container has no network. `/run/factory/out` is the folder of `apps/factory/out`: the start opens port 443 of the loopback
  address as its inner end and asks for an address that is not listed until the refusal (403) comes, for up to 45 seconds. An open port
  alone says nothing: the inner end opens it also when nobody is behind it. agy trusts that way's own certificate (`SSL_CERT_FILE`).
- **stdout and stderr.** `factory-log --agy-login FILE` writes `[login]` in place of every token, in the events and in the readable lines.
  FILE is the mounted original, never the copy that agy rewrites. Every text of 16 or more characters in FILE counts as a token, whatever its
  field is called, so an address or a date in it is hidden too. When none of them can be a token, the run does not start.
  Tokens that agy got later are known by their form: `ya29.`, `1//0` and `eyJ` with two parts. Slashes may be escaped.
- **A token in two events.** While the agent's text ends like the beginning of a token, its events wait for the next one. After 16,384
  characters the waiting text and the rest of that step become one `[login]`.
- So for agy the events are not always the ones agy wrote; an event without a token is passed on unchanged.
- **agy's own error output is held back**, because without a valid login it prints a sign-in address there. One fixed line says that there
  was something. The reason of a failed login is in the events: "authentication failed".
- **agy.json** denies `git push` and `gh`. That list prevents accidents. It is no protection: the agent has a shell.

What is not prevented: the login must be readable for agy, so it is readable for the agent and for every command it runs, in the copy and in the
read-only mount. An agent that changes a token before it prints it is not noticed by `factory-log`; a line break inside it is enough. agy's web search
runs at the provider and is not stopped here, and neither is a program that the agent writes itself. What the container may reach is decided by
whoever starts it.

## factory-agent claude claude-MODEL

Runs Claude Code once on the same brief, with the words of `lib/fmt/agentrow`. Exit 64: bad arguments; 66: no brief, no login, or the vendor
refused the login; 69 and 75: the way out, as for agy; 70: the event stream could not be read; 77: it went silent; otherwise the
exit code of Claude Code, but 1 when that is 69, 75, 76 or 77.

- **The login** is one line in the mounted file `/run/factory/claude-token`, a token that `claude setup-token` makes. It reaches the program as an
  environment value, never as an argument. Claude Code does not pass it on to the commands it starts, but they can read the file.
- **The same rules as for agy** hold for memory disks, swap, core files, `TMPDIR` and the way out, which must list `api.anthropic.com`.
- **stdout and stderr:** `factory-log --claude-login FILE` writes `[login]` in place of the token and of every text of its form (`sk-ant-`).
  Of what the program writes to its own error output the last five lines are shown, cut at 400 characters and cleaned of texts of that form.
- **claude.json** is its settings. Its answers are kept below `$HOME/.claude` and go with the container. Its own memory, helpers, workflows,
  background tasks, planned starts, hooks, updates and reports are off. A tool that is not on the list is refused without a question.

Tools of Claude Code: `Bash`, `Edit`, `Read`, `Write`.

`git push` and `gh` are denied, which prevents accidents and is no protection, as for agy.

## factory-harvest

Run after the agent, in the same image with the same mounts and without the key or the login.

- stdout: the diff of the clone against the base, new files included, binary, without renames, at most 262,145 bytes (one over the
  limit of 262,144, so that the reader sees that it was cut). Files that the sparse checkout hides are included when they were
  written, so the patch check sees them. The clone's own index is not changed.
- stderr: the agent's report from `/work/repo/.git/factory/result.json`, a regular file of at most 16,384 bytes. One JSON object alone goes out
  byte for byte. When a whole object is followed by anything else (a stray `EOF`, a second object), only that first object goes out,
  written anew by `jq` in at most 16,384 bytes, and nothing says what stood behind it. Anything else gives nothing: a cut object, a list, words,
  an object nested deeper than `jq` reads, and, only where it would be written anew, a number past 2^53 or `nan`. A report that cannot be read, or a `jq` that
  fails or takes more than 10 seconds, also gives nothing, and the harvest still ends with 0: a run has a patch and no report then.
- Exit 0; 65: no base commit in the brief; 66: no brief; 70: git failed (stderr then holds git's last lines).

The clone's `.git` belongs to the agent: its settings, attributes and index can name programs or hide changes, and a program that
runs during the harvest could print any text in place of the patch. So the harvest uses none of them. It makes a git directory
of its own in `/cache`, with its own settings and a fresh index of the base, and removes it at the end. From the clone it takes:

- the objects, read through `objects/info/alternates`;
- the list of files that the sparse checkout hides, from the index, and only to leave out those that are not there. The index must
  be a plain file of at most 64 MiB, not a link, and must stand alone (no split index), else the harvest ends with 70;
- the commit that each submodule of the base stands at. A submodule is never opened with a git that reads its settings.

Attributes come from the base commit when files are read and from nowhere when the diff is printed, with the same fixed options
as the publisher's `git-diff` (`../publish_rows`).

What remains: the objects themselves are the agent's, and git does not check a stored object against its name, so the old side
of a diff can still be false. The patch is therefore only a proposal. What counts is the comparison in `run.publish`: the
commit made in the factory's own clone must equal the patch, byte for byte, or nothing is pushed.
