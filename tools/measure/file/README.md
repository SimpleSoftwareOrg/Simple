# tools/measure/file

Writes the records of the `measure` catalog into files of one hour that end by themselves (`docs/measurements.md`). It is a library: the
program that collects measurements gives it a folder, a source of random bytes, its limits and the time. All memory is the caller's
`measurefile` (about 140 KB, keep it as static data).

| Call | Does |
|---|---|
| `measurefile_open` | looks at the folder: this start has the highest start number found there plus one (`file.start`) |
| `measurefile_turn` | gives the time (UTC, ms). Call it at least once a second and before the records of a turn |
| `measurefile_add` | takes one record. `kind` is `measurefile_kind(entry)`, `seq` the caller's own number, which must rise |
| `measurefile_close` | writes what waits and closes the file |

None of them returns an error. What was not written is counted in `file.lost`.

## Files

- Name: `m-<yyyymmdd>T<hhmmss>-<start>.raw`, UTC, from 1970 to 2199. One file for each start and hour; another one after a failed write. A name
  that exists is never written again.
- Form: `lib/rt/rawfile`, so every reader of an event file reads it. Kinds are those of the first scope: 4096 plus the place in the catalog.
- System 1 is what was handed over, with the caller's numbers. System 2 is what the file says itself, `lost` and `closed`, numbered from 1.
- A group is written after 10 s, at 48 KiB, or when the clock goes back. The first group of a file has at most 32,784 bytes, because `rawfile`
  refuses a longer one that was torn. A crash loses the group that waits; the numbers and the next start show the hole.
- A new file begins with the newest `source` record of each source, unchanged, also in number and time: a reader that follows the numbers
  skips it. 64 sources are kept; the one that was silent longest gives way, never the first one told.
- **The first source told is the program that writes the files.** `lost` and `closed` name it.
- `closed` is a group of its own. After a crash, a failed write or on a full disk a file ends without it.

## What is lost

`lost` counts each record that is refused (not a sound entry of `measure`, a `closed`, a number that does not rise, a source that was not
told) and each record of a group that could not be written. A sound `source` is not counted: the next group tells it again, in the same file
or in a new one, so no record stands in a file before its source. The next group that is written says the number. When the file system cannot
take a failed group back either, that group may be counted and still be there.

Below `bytes_free` nothing is written. The open file goes on when there is room again.

## End date

For each new file at most two files are removed, oldest name first:

- when their hour lies more than `hours` before the hour of the new file, so 48 leaves 48 whole hours and the running one;
- when all files together have more than `bytes_most` (`UINT64_MAX`: no limit).

The two are the oldest in the folder, only names of exactly the form above count, and the running file stays. A clock that jumps a year
costs two files for each new one. When there is no room for a new file, the same is done once an hour, so the end date holds on a full disk too.
