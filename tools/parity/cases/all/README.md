# tools/parity/cases/all: every case on the whole binary (T678a)

The T678a row of `plan/wave5/port.md` (section 11.1): every case file on the whole binary, transcripts and dumps;
`tools/list` and `initialize` equal to the golden files; the conformance script in managed mode. Measured on
2026-12-11 on wave5 e828ec00.

## Every case on the whole binary

There is no second runner here. Every family kit runs its new side on `tools/parity/new`, which links the whole
application (`//apps/club/app:app` and `//apps/club/clubd:root`): every system live, outside services scripted
(`tools/parity/outside`, T677a), no stand-in. Each kit compares the transcript and the dump after every case
(ruling AI4) with its golden old side and its accepted entries (`tools/parity/accepted`). Since 2026-12-15 the goldens are
the new side's own output (`tools/parity/rerecord.sh`) and there are no accepted entries.

| Kit | Case files | Golden files | Test targets |
|---|---|---|---|
| `bank` | 30 | 23 | 50 |
| `books` | 60 | 33 | 70 |
| `calendar` | 11 | 12 | 29 |
| `cash` | 12 | 13 | 30 |
| `feedback` | 48 | 14 | 32 |
| `icash` | 10 | 8 | 4 |
| `invoices` | 46 | 24 | 52 |
| `labour` | 45 | 15 | 35 |
| `money` | 21 | 15 | 34 |
| `monthend` | 8 | 9 | 22 |
| `notifications` | 17 | 12 | 28 |
| `people` | 17 | 10 | 24 |
| `pos` | 10 | 12 | 28 |
| `reservations` | 16 | 20 | 44 |
| `shifts` | 65 | 17 | 38 |
| total | 416 | 237 | 520 |

On 2026-12-15 the `calendar`, `feedback`, `money`, `people` and `reservations` kits were deleted (lead's decision, item 3
(c)), and then `bank`, `notifications` and `viva`: every line those three reach that the other tests miss is also reached
by a kit that stays, so the ten kits left keep all 719 such lines. A coverage run in cov mode of every test of the tree showed that they reach no line of `apps/`, `lib/` or
`systems/` that the tree's other tests (the parity kits aside) do not already reach. Together they cost 329 s of release
action time. Later the same day the lift tests of monthchange, monthcheck and labourwatch came to reach the lines only `labour`, `monthend` and `shifts` had reached, and those three kits went too (212 s of
release action time). A coverage run at main 9fc9eb54 then found `pos` and `sync` reaching no line the other tests miss, and
they went as well (61 s of release action time). With the lift tests of #135 to #138, #148 and #149 no kit reached such a
line any more at main 0ab8eb8a, and `books` and `cash` went next (142 s), then
`invoices` (91 s), `icash` (48 s) and `d1` (52 s). The table above is as measured on 2026-12-11.

Case files outnumber golden files where a golden file holds a group of cases or a sweep writes its cases. The
D1, Viva and sync kits (T677b-d) join this table when they land.

## `tools/list` and `initialize`

`tools/parity/new` `new_golden_test`: the whole first `tools/list` and `initialize` equal `golden/listed.txt` byte for
byte, and a signed-in caller is listed the same tools.

## The conformance script in managed mode

`tools/mcp-conformance.sh` with `CLUBD_BIN` set to the wave 5 `clubd`, on loopback without network: 308 passed,
0 failed, 3 skipped (ruling CQ). The skips are `clubd import`, which wave 5 removes (the converter replaces it),
and the calendar checks that read its event (sections 13 and 14; they come back from a converted seed after the
cutover). The script runs against a local `clubd` only, never against a deployed server.
