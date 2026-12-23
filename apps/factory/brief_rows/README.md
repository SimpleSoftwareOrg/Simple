# apps/factory/brief_rows

The process driver's four rows for the brief steps of `run.brief` (#300). `brief_rows_build` takes the paths
(`brief_rows_spec {github, git, install, home, config, blobs}`, each absolute, at most 256 bytes, no `.` or `..`) and fills
`brief_rows`: the texts, the gh environment, the put templates and the rows. The app copies the rows into
`factory_programs` after the clone rows.

| Row | Program | Arguments (the request's in angle brackets) | Environment |
|---|---|---|---|
| `gh-issue` | `gh` | `api repos/SimpleSoftwareOrg/jui/issues/<number> --jq {title,body,author_association,pull_request:has("pull_request"),labels:[.labels[]|{name}]}` | `LC_ALL=C`, `PATH=/usr/bin:/bin`, `GH_PROMPT_DISABLED=1`, `GH_NO_UPDATE_NOTIFIER=1`, `NO_COLOR=1`, `HOME` set to `home`, `GH_CONFIG_DIR` set to `config` |
| `git-head` | `git` | `rev-parse --verify HEAD` | the clone rows' five |
| `git-rules` | `git` | `cat-file blob <commit>:AGENTS.md` | the clone rows' five |
| `install-brief` | `install` | `-m 0444 <blobs>/<64 hex> brief.md` | `LC_ALL=C`, `PATH=/usr/bin:/bin` |

The rows run as the factory's user. `gh` reads its login from `config`, which the app sets to
the existing directory of the setting `FACTORY_GH_CONFIG_DIR`; nothing is copied out of it. `gh` writes its own state
under `HOME`, which is the factory's own directory, never the user's.
