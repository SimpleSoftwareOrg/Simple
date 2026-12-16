# tools/parity: end-to-end regression cases of the club application

The parity kits began as the proof that wave 5's new application answers as the old one did. With the old code gone,
they are end-to-end regression tests. Each case drives the whole application through `clubd`'s root (`tools/parity/new`,
`hostsim`), with every system live and the outside services scripted (`tools/parity/outside`). It pins every reply text
and the state dump after the case against a golden file.

| Directory | What it holds |
|---|---|
| `case` | the case format, transcripts, and `casecmp`, which compares a golden with a fresh run |
| `cases/all` | the record of the deleted kits |
| `new` | the runner that plays a case on the new application, with the golden `tools/list` and one pinned reply per read tool |
| `outside` | the scripted outside services (Viva, iCash, D1) |
| `seeds` | the shared seed event files |
| `golden` | the old server's `tools/list`, `initialize` and tool rows, frozen |
| `keys`, `sweep`, `readsweep` | the key fixture, generated sweeps, and read sweeps |

## The kits

No kit is left. A kit was kept while it reached a line of `apps/`, `lib/` or
`systems/` that no other test reaches, as a coverage run in cov mode shows. The first run found 719 such lines. The
systems' own tests have since taken over all of them (0 left at main 0ab8eb8a), so the kits went one or two at a time:
`labour`, `monthend` and `shifts`, then `pos` and `sync`, then `books` and `cash`, then `invoices`, then `icash` and
last `d1`.

Six tests of `tools/parity/new` keep what the kits did beyond line coverage: `new_golden_test` compares the whole
`tools/list` and `initialize` replies with a golden, and `new_reads_test` pins one whole reply of each read tool of a
family whose kit was dropped since #182. `new_sync_reads_test` does the same for `sync`, and `new_secrets_test` looks for
every secret in every place the application writes. `new_website_test` and `new_website_crash_test` play the bookings against a
stand-in of the website's database.

## When a change moves a golden: `rerecord.sh`

A feature that changes a tool makes `new_golden_test` fail. The golden is the application's own output, and there are no accepted differences. To take
the change, write it again in one command and review the difference:

```
tools/parity/rerecord.sh listed     # tools/list and initialize
git diff -- tools/parity            # every changed line must be one the feature meant to change
```

The script builds the program (release) and rewrites `tools/parity/new/golden/listed.txt`. Commit it in the same PR as
the change, and say in the PR which lines moved and why. A run with no change rewrites the same bytes. The replies of the
`*_reads_test` files and of `new_website_test` stand in the tests themselves: edit them by hand.

Every comparison is of the whole text, byte for byte.
