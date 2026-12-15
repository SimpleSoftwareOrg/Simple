# tools/parity/cases/cash: the cash parity cases (T652b)

**Since 2026-12-15 the goldens are the new side's own output.** `tools/parity/rerecord.sh` (see `tools/parity/README.md`) writes them, there are no accepted entries (`tools/parity/accepted` and `tools/parity/settle` were retired), and this kit is an end-to-end regression test of the whole application. Where this README speaks of the old side, an accepted entry or a held difference, read it as the history of the parity proof.

The cash family of the parity proof of `plan/wave5/port.md` section 6 (6.1 to 6.4, rulings AI4, BA1, BB1, BB2), in the form of
the notifications kit (T636a, deleted on 2026-12-15): every test of the old `ledgertool` settled by a module test, a case block or a note, the sweeps of the eight
`cash` actions on four seeds, scripted sessions of the ledger, and a state probe after every case. No case touches the network, a deployed server, its log or its
credentials; callers are the fixture emails of `tools/parity/keys` (`caller01` to `caller06`). The package has no accepted difference: no entry is needed in
`tools/parity/accepted`, and no difference was found between the old and the new application in any of its cases.

**Phase 6 (T695a).** The old half of this package (the old runner's kit `old_side`, `old_check`, the `*_old_*` tests,
the golden writers and the fact and seed tools) was deleted with `tools/parity/old` and `tools/dump/old`. The committed
golden files are the old runner's answers as of the tag `wave5-old-final` and can no longer be written again; text below
that names the deleted targets tells how they were made. With the old tool modules (T696b) went `coverage.py`, which
read their tests: the `module` claims and counts below are its last result.

## How a case is judged (BB2)

The old and new sides cannot be one program, so the old side's answer is committed: `data/golden/<group>.old` holds, per case, `== <id> transcript` and the old
transcript, then `== <id> dump` and the old dump as a **delta against the old dump of the seed** (`data/base_<seed>.dump`; lines `=n` keep n lines of the base, `-n` drop
n, `+text` adds one). The old dumps hold the Venue, notification and Money families (`DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY`).

- `cash_old_<group>_test` links the old runner and old dump, regenerates every case of the group and requires the committed transcript and dump byte for byte.
  `cash_old_seeds_test` proves the ledger seed and each `data/base_*.dump`.
- `cash_new_<group>_test` starts from the same seed's event file, recorded on 2026-12-15 byte for byte from the conversion it ran before (Venue, Front, Money and Books mappings; `typical` and `full` are `tools/parity/seeds`, the others `data/seed_<seed>.raw`), runs the case and passes the old golden and the
  new result through `casecmp_run` with an empty list of accepted differences.
- To write the goldens again: build `cscase_golden_old`; `cscase_golden_old group <group>` prints a group's bundle, `cscase_golden_old base <seed>` a base dump (write the bases
  first and build again, the program embeds them). `cscase_try_old <case> <seed>` and `cscase_try_new <case> <seed>` run one case file by hand. `coverage.py <repository root>` checks
  the `module` claims below.

### What the dumps compare

The new dump prints the Money families (`DUMP_NEW_MONEY`, `dump_money_print` as `dump_new_config.money`, T651d) and the old goldens hold the `cash.*`, `money.*`
and the other Money lines (`pos.*`, `bank.*`, `invoices.*`, `books.*`, `monthend.*`), so `cscase_new_check.c` compares the whole dump line for line and drops nothing. Every
case still ends with a state probe appended by `cscase_text.c` (`cash.list` and `cash.counts` over 2026, `cash.balance`, `cash.summary` of November), so the replies agree on
every entry, void and count as well.

## Seeds

`empty`, `typical` (the first 600 records of the phase 3 seed) and `full` are the phase 3 seeds. One more is committed as data and proven by `cash_old_seeds_test`:

- `ledger` (`data/seed_ledger.raw`): the typical seed plus 29 old facts (`cscase_story.c`, `cscase_facts.c`, written with the old types of `systems/club/money/{ledger,sales}`): 8 ledger
  entries (an opening, an imported entry, a count correction, door and bar till income, a staff advance, one entry voided), 2 counts (one imported, one with pieces and coins),
  1 void, 6 receipts on two nights (one final with a refund and an other-register receipt, one not final with an open receipt), the totals of one imported night and the
  taken-up-to mark. Only one night with receipts is final: Venue's staffing rule raises one finding per tick, and the new host ticks more often than the old runner in a step
  (the tick scheduling difference of the notifications kit, the held case), so a seed with two final nights would differ in the raised time of the second finding.

The case clock is 2026-12-01 10:00 local (`at 1796119200`), the sweeps included (`SWEEP_CLOCK` is replaced as in the notifications kit).

## Groups and cases (`cases/<directory>/<name>.case`, id `<name with dashes><suffix>`)

- `empty` (seed `empty`): `empty_ledger`, `tools_and_initialize` (compared byte for byte like every case since 2026-12-15; editing the last byte of any line of its golden transcript or dump must fail the comparison)
- `sweep_empty`, `sweep_typical`, `sweep_ledger`: the eight actions of the golden `tools/list` on that seed
- `sweep_full_lists`, `sweep_full_sums`, `sweep_full_entries`, `sweep_full_counts`: the eight actions on the full seed, two a group (the full seed takes seconds to load in the sanitizer build)
- `writes` (seed `typical`): `entry_rules`, `counts_and_corrections`, `before_count_and_voids`, `long_notes`
- `page` (seed `typical`): `paging` (240 entries and 130 counts, the cut line, offsets at, past and beyond the end)
- `reads` (seed `ledger`): `lists_and_filters`, `balances_and_summaries`
- `till` (seed `ledger`): `till_booking`
- `args` (seed `ledger`): `args_reads`, `args_writes` (every refusal of every argument, both name forms of every action)

## Coverage of the old `ledgertool` tests (BB1)

`data/ledgertool_names.txt` lists the 131 old tests with how each is settled: `module` (the new test of the same name in `systems/money/money/{ask_cash,view_cash_books,view_cash_write,ledger,catalog}`
or `systems/front/system` holds every expected string, checked by `coverage.py`; seven map to a new name, `MAPPED` in `coverage.py`, as `view_cash_write/README.md` lists them),
`case` (a block `# ledgertool_<suite>/<name>` with `# expect` lines whose strings occur in the golden reply; `#` matches digits, `~` a run without a backslash) or `unreachable`
(a note in the block). **131 old tests: 122 module, 7 case (the `_meta` tests of the tool table, in `tools_and_initialize.case`), 2 unreachable** (`bind_needs_every_slice_and_a_caller`,
`a_tool_without_text_or_flag_storage_fails`: they call the old toolset functions directly).

Every target stays under 5 s in the sanitizer build.
