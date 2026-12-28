# apps/factory/check/hands

`factory-hands` shows which programs, full argument lists, row limits, and environment digests
this version makes from `proc.start_wanted` events in `events.raw`, without starting any
program or changing `DIR`.

## Commands

```
factory-hands list DIR > FILE
factory-hands compare OLD NEW
```

| Command | Exit | Meaning |
|---|---|---|
| `list` | 0 | list written |
| `list` | 1 | `events.raw` is cut in the middle; stderr reports unread bytes |
| `list` | 2 | folder missing, `events.raw` missing or damaged, over 4096 blocks, text full, or write failed |
| `list` | 3 | wrong words |
| `compare` | 0 | all blocks matched and equal |
| `compare` | 1 | different, only in one list, or not compared |
| `compare` | 2 | a list cannot be read, is invalid, or has no blocks |
| `compare` | 3 | wrong words |

## List form

First line `factory-hands 1`, last line `end BLOCKS`. Without the last line a list is cut off
and refused. `list` emits blocks for two invented neutral setting sets: `least` and `all`. Both
sets set `.repository` to `owner/repo`. `all` enables `offline`, `env_file`, toolchains mount,
login/out/hosts mounts (7 mounts: `/data/out/1/box` for `docker`, `/data/out/2/box` to `/data/out/4/box` for
`docker-2` to `docker-4`, each with `hosts` beside it), extra disk roots, and `bare`.

```
program NAME set SET seq SEQ times TIMES arguments ARGS environment ENVS credential no limits MEM CPU NPROC UNTRUSTED
 v VALUE
 1 ARG
 e ENV_NAME digest HEX16
 e OTHER value not compared
```

Refused wishes write `program NAME set SET seq SEQ times TIMES refused REASON` (`unknown-program`,
`wrong-count`, `wrong-value`, or `wrong-form`). Run ids in `PROCD_SLOT_UINT` and `PROCD_FROM_RUN_ID`
slots (and raw values on refused wishes) are normalized to `{run}`. Environment values are never
written: fixed non-login names (`LC_ALL`, `PATH`, `GIT_CONFIG_NOSYSTEM`, `GIT_CONFIG_GLOBAL`,
`GIT_TERMINAL_PROMPT`, `GIT_ATTR_NOSYSTEM`, `GH_PROMPT_DISABLED`, `GH_NO_UPDATE_NOTIFIER`,
`NO_COLOR`, `HOME`, `GH_CONFIG_DIR`) write 16 hex digits of SHA-256; all other names write
`value not compared`. Bytes below `0x20`, `0x7F`, `\`, invalid UTF-8, and spaces in names use `\xHH`.

`compare` matches by `(set, program, values)`, prints up to 200 diff lines (`and N more`), never
calls a pair of `unknown-program` wishes `same` (`not compared`), and ends with
`same S, different D, only in old O, only in new N, not compared U`.

## What is not seen

- Settings, keys, files pointed to by arguments, container images, the daemon, and `SIMPLE_PROC_TAG`.
- Code in `apps/factory/root` (cpu, pids, offline, path of git), options neither set enables
  (model-key mount, `clone.gate = NULL`, `brief.people`), driver code, and refusals at the run limit.
- Other run numbers and revisions are not folded; 4096 blocks fit across both sets (up to 2048
  distinct wishes per `list`). Limits: 8 MiB text pool, 16 MiB list input file.
- Nothing is started. `DIR` is opened without making directories or changing files.
