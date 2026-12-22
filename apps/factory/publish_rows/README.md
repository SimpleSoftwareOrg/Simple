# apps/factory/publish_rows

The six process-driver rows with which the factory puts a checked patch on a branch and opens its pull request (#307).
Pure: no I/O, no allocation. The module `run.publish` asks for the rows by name; `git-clone` and `git-switch` are rows of
`clone_rows`, `git-head` is a row of the brief.

| Row | Arguments | Slot |
|---|---|---|
| `git-remote-ref` | `ls-remote --heads <url> refs/heads/agent/<name>` | the branch name |
| `git-apply` | `apply --index --whitespace=nowarn <blobs>/<hash>` | the patch hash |
| `git-commit` | `-c user.name=agent -c user.email=agent@local commit --quiet --no-verify --cleanup=verbatim -F <blobs>/<hash>` | the message hash |
| `git-push` | `-c credential.helper= -c credential.helper=!<gh> auth git-credential push --quiet <url> HEAD:refs/heads/agent/<name>` | the branch name |
| `gh-pull-find` | `api --method GET repos/SimpleSoftwareOrg/jui/pulls -f state=all -f head=SimpleSoftwareOrg:agent/<name> --jq ".[0].number // 0"` | the branch name |
| `gh-pull-make` | `api --method POST repos/SimpleSoftwareOrg/jui/pulls --input <blobs>/<hash> --jq .number` | the request hash |

- `publish_rows_build(spec, rows)`: `spec {git, hub, blobs, home, config, bare}`; every path passes `clone_rows_path_ok`,
  else false and a cleared struct. `rows` holds the texts its rows point at, so it must stay where it is.
- The only push is without force and to `refs/heads/agent/`.
- `config` is the directory of the `GH_CONFIG_DIR` setting. It stands in the environment of `git-push`, `gh-pull-find` and
  `gh-pull-make` and nowhere else; nothing is read or copied from it. The other rows run with the environment of
  `clone_rows`.
- `bare` is for local tests only: the path of a bare repository in place of the public address. NULL in the factory.
