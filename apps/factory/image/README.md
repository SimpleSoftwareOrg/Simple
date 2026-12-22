# factory agent image

What a factory run's container holds: a thin layer on a local base image that has OpenCode, Buck2 behind `b2`, `git`, `jq` and the
tools JUI's checks call. The layer adds two commands, the log formatter and OpenCode's configuration. The base is built outside this
repository (issue #296 is the pinned, reproducible image); the build here downloads nothing and has no network.

```
apps/factory/image/build.sh [TAG]             # default factory-run:1; needs the image factory-agent:3; prints the image Id
apps/factory/image/tests/image_test.sh TAG    # no network, no model; ends with "image_test: ok"
```

The factory runs an image by digest (`<name>@sha256:<64 hex>`, the Id `build.sh` prints).

## The container

| Path | What |
|---|---|
| `/work/repo` | the run's clone, read-write |
| `/cache` | the run's cache: temporary files, OpenCode's data, Buck2's client copy |
| `/work/brief/brief.md` | the run's brief, read-only; line 3 names the base commit (40 hex) |
| `/run/factory/model.key` | the model key, read-only, for `factory-agent` only: the bare key, or one `OPENCODE_API_KEY=KEY` line |
| `/work/repo/gate/toolchains/prefetched` | prefetched toolchain trees, read-only. Make the directory in the clone first, else Docker makes it as root |

## Chrome for web tests

`CHROME` names `/opt/google/chrome/factory-chrome`, which starts the base image's Chrome with `--no-sandbox`: the run policy
refuses the namespaces Chrome's own sandbox needs, so the container is the only boundary. The wrapper sits beside Chrome because
JUI's web tests look there for the bundled SwiftShader driver.

## factory-agent [opencode-go/MODEL]

Runs OpenCode once on the brief (default model `opencode-go/deepseek-v4.1-flash`). Exit 64: bad arguments; 66: no brief or no key;
otherwise OpenCode's exit code.

- stdout: OpenCode's JSON event stream, one event per line, unchanged.
- stderr: one short line per event (`factory-log`; step starts are left out, the key is replaced by `[key]`), and whatever OpenCode
  itself writes there.

The key is in OpenCode's environment, so the agent's own shell commands can read it, as they can read the mounted file.

## factory-harvest

Run after the agent, in the same image with the same mounts and without the key.

- stdout: the diff of the clone against the base, new files included, binary, without renames, at most 262,145 bytes (one over the
  limit of 262,144, so that the reader sees that it was cut). Files that the sparse checkout hides are included when they were
  written, so the patch check sees them. The clone's own index is not changed.
- stderr: `/work/repo/.git/factory/result.json`, when it is a regular file of at most 16,384 bytes; else nothing.
- Exit 0; 65: no base commit in the brief; 66: no brief; 70: git failed (stderr then holds git's last lines).

The clone's git configuration is the agent's to change. It can make this container run commands, which gain nothing: the container
has the run's policy and no key, and the factory itself never runs git in the clone.
