# apps/factory/clone_rows

The argument lists of the nine process-driver rows that prepare a run's own clone (#301, #305), and the checks they rest
on. Pure: no I/O, no allocation. `apps/factory/app/factory_programs.c` turns the lists into driver rows; the module
`run.clone` asks for the rows by name and reads their output (`systems/factory_work/run/clone` has the names, the
step ids and the output parsers; a test checks that the names here are the same).

- `clone_rows_spec {git, usage, mirror, hooks, gate, blobs}`: the git and `du` programs, the mirror, the hooks
  directory, the mirror of the `gate` submodule and the blob store directory. Each is an absolute plain path of at
  most 256 bytes: segments of `A-Z a-z 0-9 . _ -`, never empty, `.` or `..`. `gate` may be NULL for a repository without that
  submodule: then `git-gate` only asks for `HEAD`, so the steps stay the same.
- `clone_rows_repository_ok(repository)`: `OWNER/NAME` of at most 140 bytes, both of the same letters and neither beginning with
  `-` or `.`. The other rows folders use it for the repository that they name.
- `clone_rows_build(spec, step, list)`: piece 0 is the program path, the rest are the row's templates. The switch
  and follow-diff steps have a revision slot (`CLONE_ROWS_REVISION`, no text). The follow-apply step's last piece is
  the hash slot (`CLONE_ROWS_HASH`, prefix `<blobs>/`). The lists are in `run/run_clone/README.md`.
- `tests/sparse_test.sh` gives the words in `tests/data/sparse.txt` to the real git, on a repository made for it, and looks at
  what is in the clone. The `checks` job of `.github/workflows/ci.yml` runs it on the hosted runner, because the image of the
  C tests has no git. `clone_rows_build_test` holds the file to the built row, so the two are the same.
- The sparse step hides the files and folders from which coding programs take instructions. The patch check refuses the same names
  (`patch_agent_names` in `systems/factory_work/run/patch`). That package is private to its system, so the names stand in both places,
  and `clone_rows_follow_test` holds the two lists together, name by name and in the same order.
- `clone_rows_programs`: the row names `git-clone`, `git-sparse`, `git-switch`, `git-unremote`, `git-base`,
  `du-size`, `git-gate`, `git-follow`, `git-follow-diff`.
- `clone_rows_environment`: the five pairs every row runs with: `LC_ALL=C`, `PATH=/usr/bin:/bin`,
  `GIT_CONFIG_NOSYSTEM=1`, `GIT_CONFIG_GLOBAL=/dev/null`, `GIT_TERMINAL_PROMPT=0`. No system or user git setting
  (credential helpers, URL rewrites, hooks) applies, and git never prompts.

## Real-git test

```
apps/factory/clone_rows/tests/follow_git_test.sh
```

Exercises the real `git` on a sparse clone made with steps 0 to 2 and checked with steps 7 and 8 (normal patch,
binary file, symlinks, wrong old mode, hidden sparse files, and a filter program in `.gitattributes`). Then it makes a
whole clone, with the steps that remove the remote and bring `gate`, and reads its settings: no remote, no credential
helper, no URL rewrite, the hook path is the factory's empty directory, and no hook file. The `gate` submodule keeps one
remote, the factory's own mirror of `gate` by its path on the host; the test holds that it is that one and no other.
Fails if `git` is missing.
