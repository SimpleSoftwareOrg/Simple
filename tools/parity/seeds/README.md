# tools/parity/seeds: the shared seed event files of the parity kits

The parity case kits (`tools/parity/cases/*`) start a case from a seed. Until 2026-12-15 each kit converted the old seed
log (`tools/dump/new/golden/seed.dlog`, the phase 3 seed, deleted with the converters) at every case with `tools/convert`. These four files are those
conversions, recorded byte for byte, so the kits place them (`parity_new_place`) and link no converter:

| File | Symbol | Converted from | Used by |
|---|---|---|---|
| `typical.raw` | `parity_seed_typical` | the first 600 records, Venue, Front, Money and Books mappings | bank, books, cash, invoices, money, monthend, notifications, pos |
| `full.raw` | `parity_seed_full` | the whole log, the same mappings | the same kits |
| `typical_venue.raw` | `parity_seed_typical_venue` | the first 600 records, BA1's list dropped, Venue mapping (`parity_new_seed`) | calendar, feedback, labour, reservations, shifts |
| `full_venue.raw` | `parity_seed_full_venue` | the whole log, the same way | feedback, labour, people, reservations, shifts |

The kits' own seeds are `data/seed_<seed>.raw` in each kit, recorded the same day the same way. Every mapping set gave the
same bytes in every kit that used it. Each kit's goldens are unchanged, which shows the files equal the conversions they
replace. To change a seed, write its event file with the new side (`parity_new sim`) and commit it.
