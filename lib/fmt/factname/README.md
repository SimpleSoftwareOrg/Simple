# lib/fmt/factname

One short text that names an event, or a run that an event asked for. With it a line in a report, an old file or an act at
a service leads back to one event on one machine. Pure: no I/O, no allocation, no writable static data.

| Name of | Example |
|---|---|
| an event | `c1.l3.w12.s2.88413` |
| a run | `c1.l3.w12.s2.88413@p4.good.m2.b9f3c0a1` |

| Part | Mark in front | Least | Most | Written as |
|---|---|---:|---:|---|
| cluster | `c` | 1 | 4294967295 | decimal |
| list | `.l` | 1 | 4294967295 | decimal |
| writer number | `.w` | 0 | 4294967295 | decimal; 0: none has been given yet |
| system | `.s` | 1 | 65535 | decimal |
| number in the system | `.` | 1 | 18446744073709551615 | decimal; an event ends here |
| project | `@p` | 1 | 4294967295 | decimal |
| line | `.latest`, `.good`, or `.change` and a number | 1 | 18446744073709551615 | decimal, for example `.change77` |
| machine | `.m` | 0 | 65535 | decimal |
| start of the machine | `.b` | 0 | 18446744073709551615 | hexadecimal, small letters |

- There is one form only: no leading zeros, no other order, nothing before or behind. So equal names have equal bytes.
  The longest event has 63 bytes, the longest run 127.
- The writer number is there because after a change of the writer a number may be given a second time.
- The start of the machine is the number that `boot` holds in the records: `.b9f3c0a1` is the mark `.b` and 0x9f3c0a1.

## Functions

- `factname_event_write`, `factname_run_write` give false and the empty text for a struct with a part outside of the table.
  `change` must be 0 for `latest` and `good`.
- `factname_event_read`, `factname_run_read` give false and a struct of zeros for every other text. An event is no run.
- `factname_event_other`, `factname_run_other` give the first part that differs, in the order of the table, or
  `FACTNAME_SAME`. A different line and a different change are both `FACTNAME_LINE`. The values are not judged.
- `factname_key` is the SHA-256 of the text, for services that ask for a key of fixed length. A text that is no name gives
  false and 32 zeros.

## What the present records have

Each row holds all parts of a run. The name of an event ends with its number.

| Record | Has | Comes from the reader |
|---|---|---|
| `nodework_key` in `nodework` | cluster, writer number (`epoch`), number of `placed` (`seq`) | number of `job_wanted`, list, system, project, line, machine, start of the machine |
| `nodework`: `placed` | cluster, writer number (`epoch`), number of `job_wanted` (`job`), machine (`node`); its own number is in the head of the event | list, system, project, line, start of the machine |
| `nodework`: the head of a report, a beat | machine (`node`), start of the machine (`boot`) | cluster, list, writer number, system, number, project, line |
| `attemptfile`: `spec` | cluster, writer number (`epoch`), number of `placed` (`seq`), number of `job_wanted` (`job`) | list, system, project, line, machine, start of the machine |
| `attemptfile`: `started` | cluster, writer number (`epoch`), number of `placed` (`seq`), start of the machine (`boot`) | number of `job_wanted`, list, system, project, line, machine |
| `attemptfile`: `end` | cluster, writer number (`epoch`), number of `placed` (`seq`) | number of `job_wanted`, list, system, project, line, machine, start of the machine |
| OPEN of an event file | the systems in their order (system = place + 1) | cluster, list, writer number, number, project, line, machine, start of the machine |

- **The event that asked for a run is `job_wanted`.** So the number in the name of a run is `job`, never `seq`: `seq` names the
  event `placed`. For `started` and `end` it is in the `spec` of the same key. A `want` with `run`, an `ended` and a
  `not_started` of `nodework` have it as `job` beside the key.
- `epoch` is the writer number of `placed`. It is always 1 today.
- `nodework_report.number` is not the number of an event: it counts the reports of one start of the node.
- The file `starts` of `lib/drv/nodekeep` is a `started` record too, but its `seq` counts the starts of the node.
- OPEN also has a start number: it counts the starts on this file and is not the start of the machine.

Not here: looking something up, and names for people.
