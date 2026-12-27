# apps/factory/pull_rows

The process-driver row the factory uses to read a pull request's checks (#308), and the checks it rests on.
Pure: no I/O, no allocation. `pull_rows_build` fills one `procd_program` row named `gh-pull`.

- `pull_rows_spec {program, home, config, repository}`: the `gh` program path, the home directory and the existing GH config
  directory. Each is an absolute plain path of at most 256 bytes, checked by `clone_rows_path_ok`: segments of
  `A-Z a-z 0-9 . _ -`, never empty, `.` or `..`. Nothing is read or copied from `config`.
  `repository` is `OWNER/NAME` (`clone_rows_repository_ok`).
- `pull_rows_build(spec, rows)`: writes `HOME=<home>` and `GH_CONFIG_DIR=<config>` into `rows->home` and
  `rows->config`, copies the templates into `rows->templates`, lists the seven environment entries (nothing is inherited), and fills the row with program
  `gh-pull`, path `spec->program`, nine templates and that environment. A bad spec or NULL argument returns false and
  leaves a cleared struct.

The nine templates are the arguments `pr`, `view`, the pull number (`PROCD_SLOT_UINT` from the request), `--repo`,
the repository, `--json`, `state,statusCheckRollup,mergeable`, `--jq` and `pull_rows_expression`. The expression is
one string:

```
[.state] + ([.statusCheckRollup[]? | if .status then (if .status == "COMPLETED" then .conclusion else "PENDING" end) else .state end] | [length, (map(select(. == "SUCCESS" or . == "SKIPPED" or . == "NEUTRAL")) | length), (map(select(. == "PENDING" or . == "EXPECTED")) | length)]) + [.mergeable] | map(tostring) | join(" ")
```

It prints `STATE TOTAL PASSED PENDING MERGE`, for example `OPEN 31 28 3 CONFLICTING`.

The seven environment entries are `LC_ALL=C`, `PATH=/usr/bin:/bin`, `GH_PROMPT_DISABLED=1`,
`GH_NO_UPDATE_NOTIFIER=1`, `NO_COLOR=1`, `HOME=<home>` and `GH_CONFIG_DIR=<config>`. The row is for the app's
driver table; the module `run.pull` asks for it by name, the cwd `gh` and the pull number, and never asks when no
setting names the program and directories.
