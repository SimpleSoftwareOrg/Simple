# lib/fmt/attemptfile

The files that prove what became of a try of a job on a node: their names and their content. Pure: no I/O, no allocation,
no writable static data. Reading, writing and deciding when a key is closed are the caller's.

A **key** is `(cluster, epoch, seq)`; none of the three is ever 0. A **name** is `c1-e1-a48213.spec`, `.started` or `.end`,
without leading zeros, at most 53 bytes. Only names in exactly this form are read.

## Records

Each is a head (`u32 version` = 1, `u32 record`), the C struct of `attemptfile.h` and the SHA-256 of all bytes before it.
Numbers are little-endian. The structs have no hidden padding.

| Record | Bytes | Content |
|---|---|---|
| 1 `spec` | 136 | key, job, wall limit, demand (memory, disk space and network a second in bytes, thousandths of a core, disk operations a second), spec digest |
| 2 `started` | 64 | key, boot number of the machine |
| 3 `end` | 104 | key, cause, exit code, CPU time in ms, peak memory in KiB, result digest |
| 4 closed keys | 2,112 | the floor, the number of keys, 256 places |

A reader refuses another length, version or record number, a wrong checksum, a key with a 0, a cause outside 1 to 7, and a
list that is not in order; then the caller's record is all zeros. A writer refuses the same values. Other fields are not judged.

## Closed keys

- A list of zeros is an empty list. The first key gives it its cluster and epoch; a key of another cluster or epoch is not
  taken, and `attemptfile_is_closed` is false for it.
- `attemptfile_close` puts a key in; twice is harmless. When all 256 places are taken, the lowest `seq` becomes the floor.
- `attemptfile_is_closed` is true for a listed key and for every key at or below the floor. **So it may also be true for an
  old try that still runs.** Ask it only about a key of which the node holds nothing; never delete files because of the floor.

## Tests

| Test | Covers |
|---|---|
| `attemptfile_records_test` | names and records there and back, the fixed bytes, each changed byte, each refused value |
| `attemptfile_closed_test` | the floor, the order, another epoch, the list as a record |
| `attemptfile_fuzz` | any bytes as a name and as each record, also with a right checksum; any keys against a plain model |
