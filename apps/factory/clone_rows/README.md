# apps/factory/clone_rows

The argument lists of the seven process-driver rows that prepare a run's own clone (#301), and the checks they rest
on. Pure: no I/O, no allocation. `apps/factory/app/factory_programs.c` turns the lists into driver rows; the module
`run.clone` asks for the rows by name and reads their output (`systems/factory_work/run/clone` has the names, the
step ids and the output parsers; a test checks that the names here are the same).

- `clone_rows_spec {git, usage, mirror, hooks, gate}`: the git and `du` programs, the mirror, the hooks directory and the
  mirror of the `gate` submodule. Each
  is an absolute plain path of at most 256 bytes: segments of `A-Z a-z 0-9 . _ -`, never empty, `.` or `..`.
- `clone_rows_build(spec, step, list)`: piece 0 is the program path, the rest are the row's templates. The switch
  step's last piece is the revision slot (no text). The lists are in `run/run_clone/README.md`.
- `tests/sparse_test.sh` gives the words in `tests/data/sparse.txt` to the real git, on a repository made for it, and looks at
  what is in the clone. The `checks` job of `.github/workflows/ci.yml` runs it on the hosted runner, because the image of the
  C tests has no git. `clone_rows_build_test` holds the file to the built row, so the two are the same.
- `clone_rows_programs`: the row names `git-clone`, `git-sparse`, `git-switch`, `git-unremote`, `git-base`,
  `du-size`, `git-gate`.
- `clone_rows_environment`: the five pairs every row runs with: `LC_ALL=C`, `PATH=/usr/bin:/bin`,
  `GIT_CONFIG_NOSYSTEM=1`, `GIT_CONFIG_GLOBAL=/dev/null`, `GIT_TERMINAL_PROMPT=0`. No system or user git setting
  (credential helpers, URL rewrites, hooks) applies, and git never prompts.
