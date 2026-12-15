# tools/parity: end-to-end regression cases of the club application

The parity kits began as the proof that wave 5's new application answers as the old one did. With the old code gone,
they are end-to-end regression tests. Each case drives the whole application through `clubd`'s root (`tools/parity/new`,
`hostsim`), with every system live and the outside services scripted (`tools/parity/outside`). It pins every reply text
and the state dump after the case against a golden file.

| Directory | What it holds |
|---|---|
| `case` | the case format, transcripts, and `casecmp`, which compares a golden with a fresh run |
| `cases/<kit>` | the kits: case files, seeds, goldens (`data/golden/*.old`) and their tests |
| `new` | the runner that plays a case on the new application |
| `outside` | the scripted outside services (Viva, iCash, D1) |
| `seeds` | the shared seed event files |
| `golden` | the golden `tools/list` and `initialize` replies |
| `keys`, `sweep`, `readsweep` | the key fixture, generated sweeps, and read sweeps |

## The kits

Three kits remain on 2026-12-15: `d1`, `icash` and `invoices`. A kit was kept while it reached a line of `apps/`,
`lib/` or `systems/` that no other test reaches, as a coverage run in cov mode shows. The first run found 719 such
lines. The systems' own tests have since taken over all of them (0 left at main 0ab8eb8a), so the kits go one or two at
a time: `labour`, `monthend` and `shifts`, then `pos` and `sync`, then `books` and `cash`. The three left go next.
`invoices` still compares a whole `tools/list` byte for byte in its `tools_and_initialize` case.

## When a change moves a golden: `rerecord.sh`

A feature that changes a reply text, a tool list or a dump line makes the kits fail against their goldens. The goldens
are the new side's own output, and there are no accepted differences. To take the change, write them again in one
command and review the difference:

```
tools/parity/rerecord.sh            # every kit
tools/parity/rerecord.sh d1 icash   # only these kits
git diff -- tools/parity/cases      # every changed line must be one the feature meant to change
```

The script builds each kit's `record` program (release), runs every case of the kit that has a golden, and rewrites
`data/golden/<group or case>.old`. Commit the goldens in the same PR as the change, and say in the PR which lines moved
and why. A run with no change rewrites the same bytes.

Every case compares its whole transcript and dump with the golden byte for byte. Until 2026-12-15 the
`tools_and_initialize` cases of books, cash, invoices and pos checked only their kit's own `tools/list` entry and
compared the transcript with itself, so a tool added to the application passed unseen. That mode is gone, and of
those kits only `invoices` is left: in its `tools_and_initialize` case, editing the last byte of any line of the golden
transcript or dump must fail the comparison (`ivcase_new_check.c` checks this every run).

A new case needs a golden to exist before `record` writes it. Add the case and an empty `data/golden/<group or
case>.old` with its `c_embed` and table row, then run the script.
