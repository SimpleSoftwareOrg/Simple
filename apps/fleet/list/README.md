# fleetlist

`fleetlist DIR` prints what a head has stored in `DIR/events.raw`: one line for each record about a job, a try or a node, in the
order of the log. It only reads. It opens the file with `rawfile_open` and `read_only`, never through the host core, because
that takes the lock, writes a start record and cuts a torn end. Meant for a head that has stopped: beside a running one, a
group on its way to the disk looks like a torn end.

## Lines

One space between words, a line end after each line, only these forms. The first word is the number of the record.

| Line | Words after the name |
|---|---|
| `12 job_wanted pure DIGEST` | class `pure` or `exclusive`, digest of the order |
| `14 placed 12 node=2` | job, node |
| `19 ended 1-1-14 12 exit 7 counts DIGEST` | key, job, cause, exit code, `counts` or `extra`, digest of the result |
| `20 not_started 1-1-15 12` | key, job |
| `31 job_dropped 12` | job |
| `33 node 2 suspect` | node, `healthy`, `suspect` or `away` |

- The number of a job is that of its `job_wanted` record. A key is cluster, epoch and the number of the `placed` record.
- Causes: `exit`, `wall`, `stopped`, `memory`, `disk`, `reboot`, `lost`. The code says something only with `exit`.
- `counts`: this end is the job's result. `extra`: it is not, because it ended otherwise, or because the job had its result already.
- A digest is 64 hexadecimal digits; all zeros means "not known".
- All other records are left out.

## Errors

Reasons go to the error stream.

| Exit code | Meaning |
|---|---|
| 0 | listed. Bytes after the last whole group are not listed; a line `torn end` on the error stream says how many |
| 1 | wrong words |
| 2 | no such folder (it is not made), or no `events.raw` in it |
| 3 | the folder or the file is there but cannot be read, for example without the right to open it, or `DIR` is not a folder |
| 4 | the file is damaged, or not the log of this application. The lines before that place are printed already |
| 5 | the list cannot be written |

Every start record of the log must name this system and its catalog (`lib/rt/evlink` checks it), and every record must have the
form and the ranges of the catalog. So a log written by a newer head with new kinds is refused, not half understood.

## Tests

`tests/fleetlist_run_test.c` lists logs that the host core wrote on a simulated disk, `tests/fleetlist_line_test.c` checks each
form of a line, `tests/fleetlist_main_test.c` runs the program's function on a real folder, `tests/fleetlist_line_fuzz.c` prints
records of any bytes. `tests/listkit.*` writes the logs.
