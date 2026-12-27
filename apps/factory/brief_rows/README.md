# apps/factory/brief_rows

The process driver's four rows for the brief steps of `run.brief` (#300). `brief_rows_build` takes the paths
(`brief_rows_spec {github, git, install, home, config, blobs, repository}`, each absolute, at most 256 bytes, no `.` or `..`,
and the repository `OWNER/NAME`) and fills
`brief_rows`: the texts, the question, the gh environment, the put templates and the rows. The app copies the rows into
`factory_programs` after the clone rows.

| Row | Program | Arguments (the request's in angle brackets) | Environment |
|---|---|---|---|
| `gh-issue` | `gh` | `api graphql -F number=<number> -f query=<question> --jq <card>` | `LC_ALL=C`, `PATH=/usr/bin:/bin`, `GH_PROMPT_DISABLED=1`, `GH_NO_UPDATE_NOTIFIER=1`, `NO_COLOR=1`, `HOME` set to `home`, `GH_CONFIG_DIR` set to `config` |
| `git-head` | `git` | `rev-parse --verify HEAD` | the clone rows' five |
| `git-rules` | `git` | `show --no-textconv <commit>:AGENTS.md 4b825dc642cb6eb9a060e54bf8d69288fbee4904 <commit>:.github/factory/brief.md` | the clone rows' five |
| `install-brief` | `install` | `-m 0444 <blobs>/<64 hex> brief.md` | `LC_ALL=C`, `PATH=/usr/bin:/bin` |

The long number is the empty tree, which git knows in every repository: it prints one line for it, and `run.brief` tells the two files apart by that line.

The rows run as the factory's user. `gh` reads its login from `config`, which the app sets to
the existing directory of the setting `FACTORY_GH_CONFIG_DIR`; nothing is copied out of it. `gh` writes its own state
under `HOME`, which is the factory's own directory, never the user's.

The question asks for the issue and, in the same call, for the users that can be assigned in the repository. The card has
the five keys `brief_card_read` knows: `title`, `body`, `author_association`, `pull_request` and `labels`. An author who can
be assigned is a `COLLABORATOR`; for everybody else the word of GitHub stands. So a login that does not see who is a member
of the organisation, such as the token of a GitHub App, still knows the people of the repository. The first 100 of them
count; a later one is an outsider, unless GitHub says otherwise. Only the login of a person is asked for: a deleted author,
or a bot with the name of a person, is never made a `COLLABORATOR`.
