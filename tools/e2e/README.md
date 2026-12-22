# tools/e2e: end-to-end regression cases of the club application

The parity kits began as the proof that wave 5's new application answers as the old one did. With the old code gone,
they are end-to-end regression tests. Each case drives the whole application through `clubd`'s root (`tools/e2e/app`,
`hostsim`), with every system live and the outside services scripted (`tools/e2e/outside`). A test
pins the reply texts it is about.

| Directory | What it holds |
|---|---|
| `case` | the case format and transcripts |
| `new` | the runner that plays a case on the new application, with the golden `tools/list` and one pinned reply per read tool |
| `outside` | the scripted outside services (Viva, iCash, D1) |
| `seeds` | the seed event file of the dump's tests and the speed test |
| `golden` | the old server's tool rows, frozen |
| `keys` | the key fixture |
| `desk` | the desk worker end-to-end scenario (`tools/e2e/desk/README.md`) |
| `same-bytes.sh` | compares the club's `data/events.raw` and `blobs/` SHA-256 listing at a base commit against the working tree (`app/same/session.case`) |

## The kits

No kit is left. A kit was kept while it reached a line of `apps/`, `lib/` or
`systems/` that no other test reaches, as a coverage run in cov mode shows. The first run found 719 such lines. The
systems' own tests have since taken over all of them (0 left at main 0ab8eb8a), so the kits went one or two at a time:
`labour`, `monthend` and `shifts`, then `pos` and `sync`, then `books` and `cash`, then `invoices`, then `icash` and
last `d1`.

Six tests of `tools/e2e/app` keep what the kits did beyond line coverage: `new_golden_test` compares the whole
`tools/list` and `initialize` replies with a golden, and `new_reads_test` pins one whole reply of each read tool of a
family whose kit was dropped since #182. `new_sync_reads_test` does the same for `sync`, and `new_secrets_test` looks for
every secret in every place the application writes. `new_website_test` and `new_website_crash_test` play the bookings against a
stand-in of the website's database.

## When a change moves a golden: `rerecord.sh`

A feature that changes a tool makes `new_golden_test` fail. The golden is the application's own output, and there are no accepted differences. To take
the change, write it again in one command and review the difference:

```
tools/e2e/rerecord.sh listed     # tools/list and initialize
git diff -- tools/e2e            # every changed line must be one the feature meant to change
```

The script builds the program (release) and rewrites `tools/e2e/app/golden/listed.txt`. The file holds the replies split
into lines (`e2e_app lines`): one for each action's text and one for each argument, so changes of different actions
move different lines. Commit it in the same PR as
the change, and say in the PR which lines moved and why. A run with no change rewrites the same bytes. The replies of the
`*_reads_test` files and of `new_website_test` stand in the tests themselves: edit them by hand.

Every comparison is of the whole text, byte for byte.
