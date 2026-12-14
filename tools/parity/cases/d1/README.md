# tools/parity/cases/d1: the D1 parity kit (T677b)

The Outside parity proof of `plan/wave5/port.md` (T677b) for the D1 connector (the website's reservations, events and
series): cases that run on the old and the new runner with scripted D1 answers, the old side's answers committed, the
crash points of the new side, and the measured size of one idle day. No case touches the network or a real database;
the venue values (`venue.txt`) and every body under `cases/bodies/` are invented examples shaped as the joint fixtures,
chosen so that no id shares ten hex digits with a canary of `parity_outside_credentials` (the https driver refuses an
answer that echoes a secret it holds for the host).

**Phase 6 (T695a).** The old half of this package (the old runner's kit `old_side`, `old_check`, the `*_old_*` tests,
the golden writers and the fact and seed tools) was deleted with `tools/parity/old` and `tools/dump/old`. The committed
golden files are the old runner's answers as of the tag `wave5-old-final` and can no longer be written again; text below
that names the deleted targets tells how they were made.

## How a case is judged

As in `tools/parity/cases/icash`: every request goes through `tools/parity/outside`, whose D1 route names a read of a
known stream `query.select.<stream>` (changed, events, series, all, missing, check) and any other statement
`query.<verb>` (`query.update`, `query.insert`), so an `answer d1 <operation> <status> <body>` step answers the next
request of that stream whatever order the two sides call in. `data/golden/<case>.old` is the old side's bundle
(`d1case_golden <case>`), `d1_old_test` requires it again, `d1_new_test` compares the new side's bundle with
`casecmp_run` and the entries of `tools/parity/accepted/d1.txt` (none today), and scans the raw file and the lake for the
canaries, with the exchange log as a positive control. `d1case_try_new <case> [events file]` prints the new side's bundle.

Two cases are judged against a new-side golden instead (F504, issue #3): `pull_cold` and `website_missing` compare with
`data/golden/<case>.new`, which `d1case_try_new <case>` printed. The new side makes one more change read after the cold
pull than the old side (CU11, CU12 of `plan/wave5/cutover-readiness.md`): that read is the last poll of the case, so it
has no warm neighbour for the unanswered-repeat class, and the sync status of `pull_cold` shows the pull a minute
earlier. A longer case would have meant re-recording the old side, which phase 6 removes. `d1_old_test` still requires
the `.old` bundles of both. `d1_new_test`'s `only_the_accepted_cases_are_new_only` pins the list to these two and pins
how far each `.new` is from its `.old`: 2 differing lines in `pull_cold` (the status, the extra read) and 1 in
`website_missing` (the extra read). A change of the new side's behaviour in either case shows up as a failure against
its `.new` bundle; regenerate one only when the change is meant:

    buck2 run //tools/parity/cases/d1:d1case_try_new -- pull_cold > tools/parity/cases/d1/data/golden/pull_cold.new

Each case starts with `at`, so the first change read goes out before any answer is queued and is unanswered on both
sides; the answers of a staff change are queued before the call, because the old side sends its check in the same step.

## Cases (`cases/`)

| Case | What it covers |
|---|---|
| `pull_cold` | the cold pull: changes, events, series, the missing check |
| `website_change` | a reservation changed on the website (party size), then cancelled there (website `put`, `put_cancelled`) |
| `website_missing` | a reservation gone from the website: the missing check drops it (`drop`) |
| `push_update` | a staff table change: check (not applied), update, applied (`apply`) |
| `push_book` | a staff booking: check (no row), insert with the manage token, applied; the same id on both sides |
| `push_cancel` | a staff cancel: check, update, applied |
| `push_failed` | a change to a reservation the website has cancelled: the check fails it (`fail`) |
| `push_unsure` | an update that answers `changes 0`: checked again, then applied |
| `push_limited` | a 429 on the check: the back-off, then check, update, applied |
| `want_restart` | a staff change waiting out a 429 when the host restarts: after the restart it is checked and written once |

## Crash in flight (new side only)

`d1_crash_test` crashes the new side at every write point of the data directory from 15 before to 8 after the serving
of one exchange per class of port.md 4.7, as `icash_crash_test` does: the change read (read only, `crash/read`), the
check (read only, asks whether a write landed), the update (deduplicated by key, `crash/update_early` and
`crash/update_late`), and the booking insert (askable through the check, `crash/book_early` and `crash/book_late`). The
`_late` case of a write is used for crash points after its first sending: there the check after the restart finds the
write applied. At every point: one crash, no call open at the end, the watched operation sent at least once and at most
as its class allows (a write once), nothing waiting or failed for the website, and the reservation holds its final
value. For a write, no request of the watched operation is sent twice byte for byte (`watched_repeats`): D1 has no
session, so the https driver's `again` flag is the only guard against sending a redelivered request after a restart; a
mutant that ignores `again` fails `d1_crash_test` (the update and booking sweeps). A read is not counted, because the
same read after a restart has the same bytes.

The check's sweep starts 12 write points before its serving, not 15 (P751, the asked clock). Its points must come
after the update call is committed, since the premise of every point is a change the venue already holds. Under the
asked clock, the log between that commit and the check's sending holds only the steps the wake rule asks for: the
request's own steps, the 1-second `clock.wake` that `d1_sync` posts when the outbound change lands (M9, BM1), the one
`clock.tick` of Outside's binding that answers it, and the check's `outcall.go` and answer. Dense mode also wrote every
other binding's tick for each second in between, so the commit lay more than 15 points back. Now it lies 12 back: a
crash at 13 to 15 points before the check dies before the call's request is durable, the client gets no answer and the
venue never sees the change. That is the lost-call case `club_crash_call_test` covers, not a crash in flight of the
check, so those points are left out rather than expected to keep the change.

## The idle day (`idle_day_records_and_bytes`)

`d1case_idle [exchanges file]` runs `idle_day` (a website of 90 events in two pages, 10 series and 300 reservations in
twelve pages, read whole by the first change read, then nothing changes for a day) and the same day with no outside
service, and prints the bytes of the file, the records, the records of Outside, the exchanges and both scans. Each
hour's answers are queued at its start, and each answer step moves the new runner's clock about 2 s, so each hour's
`ticks` is 3,600 less 2 s an answer. On 2026-12-11 (release build):

| Day | Bytes | Records | Of Outside | Exchanges |
|---|---|---|---|---|
| with D1 | 109,140,568 | 1,491,360 | 88,254 | 2,217 |
| no outside service | 87,331,640 | 1,302,025 | 87,205 | 0 |
| D1 adds | 21,808,928 | 189,335 | | |

The exchanges: 1,395 change reads, 145 rounds of events (290 pages), 145 of series, 24 whole reservation reads (312
pages) and 25 missing checks (75 calls). The prediction of 4.9 M3b was about 25.5 MB a day. `d1_idle_test`
(`idle_quarter_hour_records_and_bytes`) runs `idle_quarter`, a quarter of an hour.

## Differences found

None between the transcripts and dumps of the cases above. Two findings of the harness, not of the connector:

- The new runner moves its clock about 2 s on every answer step, so a call can go out while a case is still queueing
  answers (the idle day orders its answers so each stream's are queued before it is due); for P751, as for iCash.
- After a restart both sides read the whole reservations table again (the change cursor is not kept, on either side);
  a scripted answer of no rows to that read leaves the cursor at zero, so every later change read is a whole-table read
  again, which no real website would cause. The idle day therefore does not restart.
- A call with no queued answer is a failure and is retried within a minute; with too few answers for a stream the
  idle day's figure grows with those retries, so each hour queues an answer or two more than the stream needs.
