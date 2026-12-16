# mediabook: what the /media handler remembers

`lib/drv/mediabook` holds the three tables of the `/media` handler (task F541b): the permits to read a file, the open
uploads and the counts per person. It does no I/O, reads no clock (every call that needs the time gets `now_ms`, a
monotonic reading), allocates nothing and makes no decision about access: that is the module's (`lib/mod/upload/catalog`).
Nothing survives a restart, as the module forgets its side at `rt.started` too.

| File | Concern |
|---|---|
| `src/mbook_permits.c` | a permit's grant, search and age |
| `src/mbook_permits_end.c` | its use, its end and the record of it |
| `src/mbook_uploads.c` | the open uploads |
| `src/mbook_rates.c` | the counts per person |

## Permits (32)

`mbook_permit_open` takes an `upload.serve` with its part hashes and the email that asked. The grant must hold together:
1..64 parts, as many as the length needs at 1 MiB each, and one hash per part. A permit is for one email and one file of one
store (`mbook_permit_find`); two emails never share one. A permit for an original is marked so and is never found for a view.

| A permit ends | By |
|---|---|
| 10 s after the grant, if no answer began | `mbook_permits_age` |
| 10 minutes after the grant | `mbook_permits_age` |
| with the whole file sent in one answer without a range | `mbook_permit_finish`, `MBOOK_END_WHOLE` |
| with a part that could not be read | `mbook_permit_finish`, `MBOOK_END_MISSING` |
| by `upload.revoked` for the request that got it | `mbook_permit_revoke` |

A running answer asks `mbook_permit_live` before each chunk and stops when it says no. An ended permit keeps its place
until no answer runs under it (`mbook_permit_ended` then gives the one `upload.sent`) and the caller has handed that record
over and calls `mbook_permit_free`. The outcome is `MISSING` when a part could not be read, `WHOLE` when at least as many
bytes were sent as the file has, else `CUT`: ranges may overlap, so `WHOLE` does not prove that every byte was sent.

## Uploads (16)

A place is taken when the question is asked (`mbook_upload_open`, stage `ASKED`) and gets its number with the answer
(`mbook_upload_named`, stage `TAKING`). From then on an upload is known by its number and the email that opened it:
`mbook_upload_find` answers `MBOOK_NONE` for another email just as for an unknown number. `conn` is the request that waits
for House (`mbook_upload_of`). `mbook_upload_part_bytes` is the one size a part may have, `mbook_upload_mark` notes a stored
part, `mbook_upload_complete` is true when every part is there. The later stages belong to the handler: `ENDING` (done is
asked), `STORING`, `TELLING` and `WAITING` (the result goes to House), `CLEARING`. `mbook_upload_stale` names one that has
waited an hour for its client or for House.

## Counts (64 people)

| Act | Most | In |
|---|---|---|
| `READ`, a question for a file | 60 and 600 | a minute and an hour |
| `MISS`, an answer of 404 | 20, then no `READ` | 10 minutes |
| `OPEN`, a new upload | 60 | an hour |

A window begins with its first act and ends after its span, so up to twice the number can fall around the end of one. A
person not seen for an hour gives the place up. When all 64 are in use a new person is refused until one is free.
