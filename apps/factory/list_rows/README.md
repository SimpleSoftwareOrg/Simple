# apps/factory/list_rows: the program that lists the issues

One row of the process driver's program table (#302), for `run.issues`: `gh-issues` runs `gh issue list` on one
repository with fixed arguments (open issues with one label, at most 40, one line `<number>\t<title>` each). No part of
the command comes from a request.

`list_rows_build(spec, rows)` takes `{github, home, config, label, repository}`: absolute paths, `OWNER/NAME` (`clone_rows_repository_ok`) and a label of letters, digits, `_`
and `-` that does not begin with `-` (`list_rows_label_ok`; `list_rows_label`, the default, is `factory`). It is false for anything else. The environment is `gh-issue`'s
(`apps/factory/brief_rows`): the fixed five, `HOME` set to `home` and `GH_CONFIG_DIR` set to `config`.
