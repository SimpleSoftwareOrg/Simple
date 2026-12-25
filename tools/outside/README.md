# tools/outside

`outside.toml` is the one list of what this repository uses and what is not ours: libraries, build tools, programs in images, services.
`outside.py` looks at the tree and compares both ways. It does not see everything: the last part says what. Only Python's standard library is used.

```
python3 -I -B tools/outside/outside.py check [--quiet]    # --quiet says nothing when all is good
python3 -I -B tools/outside/outside.py found              # way, name, version, digest, files: what is there
python3 -I -B tools/outside/outside.py repin              # new versions of listed things into the list
```

Exit 0: good. Exit 1: `check` found something, one line each. Exit 2: usage, or something cannot be read; the submodule `gate` must be
fetched. `--root DIR` in front takes another tree. Nothing in the CI calls it yet. Tests: `python3 -B tools/outside/tests/test_outside.py -v`.

## Before something new comes in

1. Look for a finished tool first, above all for parsing, encryption and filtering. Own code only for a gap that somebody has shown.
2. A library in a program of ours must work with static memory and build with our compiler.
3. A service needs a limit for money that a person has set, and a way out.

## A row

| Field | Content |
|---|---|
| `name`, `for` | what it is called, and what we need it for |
| `kind` | `library`, `build tool`, `image program`, `service` |
| `licence` | its short name, or whose terms hold |
| `pins` | name, version and digest of each part, as `found` prints them. `-` is what the tree does not say, for example the digest of a package that apt checks |
| `where` | files or folders that use it |
| `instead` | what we would write ourselves, and why we do not |
| `leave` | how to get away from it |
| `watch` | who looks for new versions |
| `limit` | only for a service, and always there: the limit for money. "Not set yet" is an answer, and somebody has to change it |

`[[ours]]` with `name` and `why` is for what the program finds and what is ours or nothing from outside. Its version may change freely.

**A new version:** run `repin` and look at the difference. It changes a pin only when one old and one new pin of a name stand against each
other; the rest is work for a person. The weekly `pins.sh` and `filter.sh pin` of the desk need it too.

## What is found

| Way | Where |
|---|---|
| folder | directly below `third_party`, `vendor`, `external`, `node_modules` and their like, and each folder with a licence file of its own, in capital or small letters. The digest is over all files but `BUCK`, `README.md` and `tests/`; there is none when its `BUCK` fetches the archive |
| file | a single file directly in `third_party` and its like, such as `third_party/sqlite3.c`, but for `BUCK` and `README.md` |
| manifest | a file of a package manager: `requirements.txt`, `package.json`, `pyproject.toml`, `Cargo.toml`, `go.mod` and their like (`MANIFEST` in `outside.py`). The whole file is one thing with one digest |
| archive | each `http(s)://` address in `BUCK` and `.bzl` files, with the `sha256` beside it, and in `RUN`, `ADD`, `ARG` and `ENV` of image files |
| submodule, program | `.gitmodules`; files `NAME.version` |
| python | `name==1.2`, `name[part]==2` in `.py` and `.sh` files, not in tests. A comparison looks the same without blanks: write `count == 2` |
| image | `FROM` (with the value that `ARG` gives), `COPY --from`, `RUN --mount=from=` and `# syntax=` in Dockerfiles; `container:`, `image:` and `docker://` in workflows and `action.yml`; `NAME@sha256:...` in C, `.py` and `.sh` files, not in tests |
| package | what `apt`, `apk`, `pip`, `npm` and their like (`INSTALLERS`) install in a Dockerfile with a word of `INSTALL_WORDS` or `SHORT_WORDS` (`npm i`, `go get`), also in here-documents and in the form `RUN ["..."]`, and `..._VERSION`. In a `versions.txt` each package that `packages.txt` asks for or that is not from Debian; all others are one thing with one digest |
| action, runner | `uses:` and `runs-on:` of the workflows, `uses:` of each `action.yml` |
| host | a text in C that is a whole host name with a common ending, not in tests and not in the gate; lines `POST host /path` in `.txt` files, the form of `apps/factory/out/allowed.txt` |
| provider | the model services that an `opencode.json` allows (`provider.use`) |

**Not seen:**

- programs of the machine that scripts call (`curl`, `docker`, `uv`, `gh`, `agy`, `claude`, `haproxy`), and the paid service behind such a program,
  unless its host or its name in `opencode.json` is found;
- hosts in scripts and in other settings, inside a longer text such as `"https://host/path"`, with a rare ending, or put together from parts;
- what scripts and the steps of workflows install or download, images that they name without a digest, and Python packages that are asked for without `==`;
- packages that a Dockerfile installs in another way: by a program that is not in `INSTALLERS` (`npx`), with another word
  (`npm ci`), or by a script that it copies;
- addresses in other instructions of an image file, such as `LABEL` and `CMD`, and addresses without `http(s)://`;
- copied code without a licence file in a folder with another name than those above;
- the digest of an archive whose address does not stand in the call that has the `sha256`, and the commit of a submodule: a change there is not reported;
- folders of build output: `buck-out`, `.buckd`, `__pycache__`, and `cache` directly in the root or in a submodule;
- what is inside our own base image;
- whether a sentence in a row is true, and whether `where` names every user.
