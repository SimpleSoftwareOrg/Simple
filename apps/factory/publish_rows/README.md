# apps/factory/publish_rows

The nine process-driver rows with which the factory puts a checked patch on a branch and opens its pull request (#307).
Pure: no I/O, no allocation. The module `run.publish` asks for the rows by name; `git-clone` and `git-switch` are rows of
`clone_rows`, `git-head` is a row of the brief.

| Row | Arguments | Slot |
|---|---|---|
| `git-remote-ref` | `ls-remote --heads <url> refs/heads/agent/<name>` | the branch name |
| `git-apply` | `apply --index --whitespace=nowarn <blobs>/<hash>` | the patch hash |
| `git-commit` | `-c user.name=agent -c user.email=agent@local commit --quiet --no-verify --cleanup=verbatim -F <blobs>/<hash>` | the message hash |
| `git-push` | `-c credential.helper= -c credential.helper=!<gh> auth git-credential push --quiet <url> HEAD:refs/heads/agent/<name>` | the branch name |
| `gh-pull-find` | `api --method GET repos/<repository>/pulls -f state=all -f head=<owner>:agent/<name> --jq ".[0].number // 0"` | the branch name |
| `gh-pull-make` | `api --method POST repos/<repository>/pulls --input <blobs>/<hash> --jq .number` | the request hash |
| `git-diff` | `--attr-source=<the empty tree> diff-tree -r -p <fixed options> <base> <commit> --` | the base and the commit |
| `git-fetch` | `fetch --quiet --no-tags --no-recurse-submodules --no-auto-maintenance <url> refs/heads/agent/<name>` | the branch name |
| `git-fetched` | `--no-replace-objects rev-parse FETCH_HEAD FETCH_HEAD^@` | |

- `publish_rows_build(spec, rows)`: `spec {git, hub, blobs, home, config, bare, repository}`; every path passes `clone_rows_path_ok` and
  `repository` (`OWNER/NAME`) `clone_rows_repository_ok`; `<url>` is its address on GitHub,
  else false and a cleared struct. `rows` holds the texts its rows point at, so it must stay where it is.
- `git-diff` prints what a commit changes, in the form of `factory-harvest`, and `run.publish` pushes, or opens a request for
  a branch that is there, only when that equals the scanned patch. A test holds its options and those of the harvest equal.
  `git apply` moves a hunk to where its lines match, so a patch can read otherwise than it applies. Every option that a
  setting could change is given, there is no user or system setting (`clone_rows`), no external diff, no text conversion, no
  replaced object, and no submodule is left out whatever `.gitmodules` says. `--attr-source` with the empty tree leaves out
  every `.gitattributes`, `GIT_ATTR_NOSYSTEM` the system's; the clone has no `info/attributes`, because it is made without a
  template. It needs git 2.41 or newer; an older one fails the step, so nothing is pushed.
- The only push is without force and to `refs/heads/agent/`.
- `config` is the directory of the `GH_CONFIG_DIR` setting. It stands in the environment of `git-push`, `gh-pull-find` and
  `gh-pull-make` and nowhere else; nothing is read or copied from it. The other rows run with the environment of
  `clone_rows`.
- `bare` is for local tests only: the path of a bare repository in place of the public address. NULL in the factory.
