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

Five kits remain on 2026-12-15: `books`, `cash`, `d1`, `icash` and `invoices`. A coverage run of every test of the
tree, in cov mode, kept the smallest set of kits that still reaches every line of `apps/`, `lib/` and `systems/` that no
other test reaches (719 lines). The others were deleted, as was any kit that reached no such line. When a system's own
tests come to reach those lines, its kit can go too: the lift tests of monthchange, monthcheck and labourwatch took 302
of the 719 lines, and with them `labour`, `monthend` and `shifts` reached none, so they went as well. A later run (88
lines left) found `pos` and `sync` reaching none either, and they went next; `books`, `cash` and `invoices` still compare
a whole `tools/list` byte for byte in their `tools_and_initialize` cases.

## When a change moves a golden: `rerecord.sh`

A feature that changes a reply text, a tool list or a dump line makes the kits fail against their goldens. The goldens
are the new side's own output, and there are no accepted differences. To take the change, write them again in one
command and review the difference:

```
tools/parity/rerecord.sh            # every kit
tools/parity/rerecord.sh books cash # only these kits
git diff -- tools/parity/cases      # every changed line must be one the feature meant to change
```

The script builds each kit's `record` program (release), runs every case of the kit that has a golden, and rewrites
`data/golden/<group or case>.old`. Commit the goldens in the same PR as the change, and say in the PR which lines moved
and why. A run with no change rewrites the same bytes.

Every case compares its whole transcript and dump with the golden byte for byte. Until 2026-12-15 the
`tools_and_initialize` cases of books, cash, invoices and pos checked only their kit's own `tools/list` entry and
compared the transcript with itself, so a tool added to the application passed unseen. That mode is gone, and `pos`
was dropped later that day: in the `tools_and_initialize` cases of books, cash and invoices, editing the last byte of
any line of the golden transcript or dump must fail the comparison (the `*_new_check.c` helpers check this every run).

A new case needs a golden to exist before `record` writes it. Add the case and an empty `data/golden/<group or
case>.old` with its `c_embed` and table row, then run the script.
