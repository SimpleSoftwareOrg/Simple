# listframe: the frames in which event files and large files travel between machines

Writes one frame, takes one apart, and puts the pieces of one group together. Pure: no I/O, no allocation, no writable data of its
own. No byte of another machine reaches an event file without `listframe_read`.

A frame is 16 to 4,096 bytes, little-endian, without gaps. Head: 0 length u32 (the whole frame), 4 kind u16, 6 zero u16, 8 CRC-32C
of the body u32, 12 zero u32. Then the fixed part, the name, the bytes. The name and the bytes end the frame.

| Kind | No. | Fixed | Fixed part in this order | Bytes, most |
|---|---:|---:|---|---:|
| sign | 3 | 248 | cluster, list, machine, disk u32; boot u64; writer, group_crc u32; end, group, past, sums_place u64; sum_count, jobs, marks, crash.times u32; crash.system, crash.kind u16; crash.length, crash.cluster, crash.writer u32; crash.number, crash.place, crash.digest u64; 16 sums u64 | 0 |
| piece | 5 | 24 | list, writer u32; place u64; whole, begin u32 | 3,968 |
| stored | 6 | 20 | list, writer u32; place u64; answer u32 | 0 |
| ask | 9 | 40 | digest 32; begin u64 | 0 |
| part | 10 | 48 | digest 32; whole, begin u64 | 3,968 |
| tail | 12 | 56 | generation u32; name length, last u16; begin, whole u64; digest 32 | 3,584 |
| tail_at | 15 | 16 | generation u32; name length, answer u16; begin u64 | 0 |
| tail_drop | 17 | 8 | generation u32; name length, step u16 | 0 |
| vote | 18 | 4 | list u32 | 512 |

Any two kinds differ in at least two bits, because the sum covers the body only: one flipped bit never makes one kind of another. A
new kind must keep this.

## Answers, in the order in which they are found

| Answer | Why |
|---|---|
| `BAD_LENGTH` | below 16 or above 4,096 bytes, or not the number in the length field |
| `BAD_ZERO`, `BAD_KIND`, `BAD_CRC` | a zero field is set; none of the nine kinds; the sum is not that of the body |
| `BAD_SIZE` | shorter than its fixed part and name, or more bytes than its kind may carry |
| `BAD_NAME` | a name on a kind that has none; not 1 to 255 bytes; a byte below 32 or 127; an empty part, `.` or `..` between `/` |
| `BAD_NUMBER` | a number of the next table |

After a refusal `listframe_read` leaves `*into` all zeros. `listframe_write` judges size, name and numbers in the same way; when it
refuses it writes nothing and the length is 0.

## Numbers

A *place* is 0, or at least 64, a multiple of 8 and at most `INT64_MAX`.

| Kind | What holds |
|---|---|
| sign | cluster, list, disk at least 1; machine 1 to 31. end, past, sums_place are places, `sums_place <= past <= end`. A group exactly when `end > 64`, without one its CRC is 0. At most 16 sums, one or more exactly when sums_place is not 0; those behind the count are 0. Writer 0: nobody has said it yet |
| crash | times 0: all else 0. Otherwise system at least 1, length at most 65,504, cluster and writer both 0 or both not. With a number: place not 0, length and digest 0. Without: place, cluster and writer 0 |
| piece | list at least 1; whole 56 to 67,108,904 and a multiple of 8; place + whole at most `INT64_MAX`; begin a multiple of 3,968 below whole; exactly the bytes up to the next cut or the end |
| stored | list at least 1; a place; answer 1 to 4 |
| ask | begin at most `INT64_MAX` |
| part, tail | whole at most `INT64_MAX`; begin and bytes inside of whole. part: no bytes only when whole is 0. tail: last 1 ends the file, last 0 has bytes and a digest of zeros |
| tail, tail_at, tail_drop | generation at least 1; tail_at: answer 1 to 5, begin at most `INT64_MAX`; tail_drop: step 1 or 2 |
| vote | list at least 1, at least one byte |

## What the fields mean

- `jobs` is how many jobs run on this machine. `marks`: 1 wants a restart, 2 a release is in one of its steps here, 4 this machine
  takes no new work. A reader passes over a bit that it does not know and never takes it as good; every value is handed on.
- The crash is the event that ended the program last. It names a record of the file by its whole name (system, cluster, writer,
  number) and its kind, or an input of a driver by kind, length and digest. Its writer wrote that event; the writer of the sign
  writes now.
- `old writer` in `stored` carries the newer number in `writer`. A witness votes and is no second machine with a copy.
- A group is cut every 3,968 bytes, always. A piece with place 0 and whole 64 is the header of the event file, with which a new copy
  begins; no other piece has place 0.

## Groups

`listframe_group_begin` gives a group its memory; the first piece says which group it is. `listframe_group_take` answers `WAITS`,
`WHOLE`, `OTHER` (no sound piece, or one of another list, writer, place or whole; nothing changes) or `NO_ROOM` (the group stays
empty). Of two pieces for one place the first stays. The records of a whole group are still to be checked by its reader.

The frame must not overlap the bytes that go into it. After reading, name and bytes point into the frame. A `listframe` is about
500 bytes and a `listframe_group` about 2,200: keep them in static memory.

Not here: sockets, repeating, encryption, proof of who the other side is.

| Test | What |
|---|---|
| `listframe_frame_test` | each kind there and back: a sample, the smallest, the largest; fixed bytes and sums; the crash field by field |
| `listframe_refusal_test` | every changed bit; lengths, sizes, names, kinds |
| `listframe_number_test` | each number that is refused, and what is allowed at the edge |
| `listframe_group_test` | every order, doubled pieces, 65 pieces, two groups, too large, the header |
| `listframe_fuzz` | any bytes, changed samples with and without a new sum, pieces in any order |
