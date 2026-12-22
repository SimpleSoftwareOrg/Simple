# apps/factory/brief_rows

The process driver's four rows for the brief steps of `run.brief` (#300). `brief_rows_build` takes the paths
(`brief_rows_spec {github, git, install, gh_home, blobs}`, each absolute, at most 256 bytes, no `.` or `..`) and fills
`brief_rows`: the texts, the gh environment, the put templates and the rows. The app copies the rows into
`factory_programs` after the clone rows.

| Row | Program | Arguments (the request's in angle brackets) | Environment |
|---|---|---|---|
| `gh-issue` | `gh` | `issue view <number> --repo SimpleSoftwareOrg/jui --json title,body,labels` | `LC_ALL=C`, `PATH=/usr/bin:/bin`, `GH_PROMPT_DISABLED=1`, `GH_NO_UPDATE_NOTIFIER=1`, `NO_COLOR=1`, `HOME` and `GH_CONFIG_DIR` set to `gh_home` |
| `git-head` | `git` | `rev-parse --verify HEAD` | the clone rows' five |
| `git-rules` | `git` | `cat-file blob <commit>:AGENTS.md` | the clone rows' five |
| `install-brief` | `install` | `-m 0444 <blobs>/<64 hex> brief.md` | `LC_ALL=C`, `PATH=/usr/bin:/bin` |

The rows run as the factory's user. `gh` reads its login from `gh_home` and nothing else from the user's home. The app
sets `gh_home` to the existing directory of the setting `FACTORY_GH_CONFIG_DIR`; nothing is copied out of it.
