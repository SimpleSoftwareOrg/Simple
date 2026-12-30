# apps/factory/keep

`keep` stands between `apps/starter` and `apps/factory/launch`: it is the process that the starter starts and watches for a version of the factory.
`launch` does not change.

```
keep [--haproxy TREE] LAUNCH-WORDS...     (with --dir DIR and --settings FILE among them)
```

- **`ready`.** When the factory answers a question of its own tool (`factory-call --dir DIR status`) twice, it writes `ready` once to descriptor 3,
  the pipe of the starter. The answer counts only when `launch` wrote the port after this start; so a factory that was there before is not taken for
  this one. With descriptor 3 closed it goes on in silence.
- **`HALT`.** With a file or link `DIR/HALT` it starts nothing (it looks before each of its steps until `launch` begins), writes `ending` and ends
  with 0, so the starter rests too and goes back to no other version. Who writes the file is not decided here (#1109).
- **Docker.** It waits up to 300 s for it, as after a start of the machine. The ways out may take 60 s more. Give the starter a `--ready-ms` above
  both.
- **Ways out.** With `--haproxy` it starts `out/factory-out` of its own version for place 1 (and for 2, 3 and 4 up to
  `FACTORY_RUNS_AT_ONCE`), before the factory: for `FACTORY_ENGINE=agy` in `FACTORY_AGY_OUT_DIR`, for `opencode` in `FACTORY_OPENCODE_OUT_DIR`
  with `--program opencode --login FACTORY_MODEL_KEY_FILE`. Each must write its own configuration and answer with a refusal first:
  another one in the same place ends the start. One that ends later is started again, with a pause that grows to 60 s.
- **The end.** `TERM` goes on to `launch`, and its code is the code of `keep`; then the ways out are ended (`TERM` to the whole group, as the
  starter sends it, ends them at once). `launch` takes up to 40 s for its own end, so give the starter an `--end-ms` above that. When `launch` ends
  unasked with 0, the code is 1: for the starter that is a crash. A closed window is such an end, so under the starter `launch` gets `--no-window`.

It expects `launch`, `factory-call` and `out/factory-out` beside itself, as in the package. Nobody else gets the pipe.

`tests/keep_test.sh` runs it with scripts in place of launch, docker, curl and the way out.

Later: `apps/factory/package` puts it into a version and starts it, and a test with the real starter leaves a version that ends and one that never answers.
