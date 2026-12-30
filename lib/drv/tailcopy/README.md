# tailcopy

Copies up to 128 append-only files to another machine (or a second folder on one machine) over `listframe`, and keeps dropped names gone everywhere.

`folder` helps against a deleted or broken file, `disk` also against a lost disk, neither against a lost machine: R11 is met only with `machine`. Two parts of one disk look like two disks: set `one_disk`. A bind mount can hide that a folder lies in another. An empty file has no copy.

When the machine that said the drop is lost before every place has answered, somebody must say it again; the notes of the others last one hour. A file changed in its middle is seen only by a digest. A closed file gives its place to the next one; after `tailcopy_into` hand it in and close it again. More than 128 files: `tailcopy_leave` the ones that rest. `send` only puts a frame away, it never calls back. A copy may begin up to an hour late when another machine still notes an old drop of the name.

## Names and book

- Name: `SET/MACHINE/PATH` (at most 240 bytes). No path folder may end in `~` and 1 to 10 digits.
- Copy on disk: `NAME~GENERATION` inside the `copies` folder.
- Drop book: file `drops` in `book` (`ports_kfs_t`), 256-byte rows with 4-byte SHA-256 check. Torn last row or tail under 256 bytes is truncated at `init`; an earlier bad row returns `TAILCOPY_DAMAGED`.
- A `tailcopy` is about 3.5 MB (static).

## Steps

| Step | Action | Next |
|---|---|---|
| `ASKS` | Send `tail` (`last=1`, `whole=0`, `begin=0`) every 1 s | `behind` s=0 -> `GROWS`; s>size -> `GROWS` c+1; else `HASHES` |
| `HASHES` | Hash 0..`check` (2 MiB/turn) | `CHECKS`; read<=0 -> `ASKS` |
| `CHECKS` | Send `tail` (`last=1`, `whole=begin=check`, digest) every 1 s | `fits` -> `GROWS` (or `DONE` if closing); `differs` -> `GROWS` g+1 |
| `GROWS` | Look every 1 s; send up to 3,584 B/piece (`last=0`, zero digest) | closing and `safe==size` -> `HASHES` (or `DONE` if empty) |

Whatever puts a file into `ASKS` ends its running hash. A replaced or shorter file ends its hash too, but goes to `GROWS` with the next generation; only in `ASKS` it stays there. For `late` a mark stands at the size first seen above `safe`; it is late when the mark is not reached within 10 s. The mark never stands above the size of the file, so a file that became shorter waits only for what it still has.

A `DONE` file handed in again starts at `ASKS`, generation 1, `sent = safe = 0`.

## Answers

Sender (`tail_at`, from `into` only, not `DONE`):

| Answer | `ASKS` | `HASHES` | `CHECKS` | `GROWS` |
|---|---|---|---|---|
| `behind` | see steps | nothing | `ASKS` | h>g or x>size: `ASKS`; h=g: `sent=safe=x` |
| `fits` | nothing | nothing | h=g, x=check: pass | h>g: `ASKS`; h=g, x<=size: raise `safe`/`sent` |
| `differs` | nothing | nothing | h=g: g+1, `ANEW` | nothing |
| `full`/`dropped` | wait 10 s; `dropped` goes to `ASKS` | wait 10 s; `dropped` goes to `ASKS` | wait 10 s; `dropped` goes to `ASKS` | `full`: `sent=safe`; `dropped`: `ASKS` |

Receiver (`tail`, from matching MACHINE only; noted drop answers `dropped` first):

| Case | Bytes (`last=0`) | Check (`last=1`, sets `asked_ms`) |
|---|---|---|
| `g < c` | `behind c, synced` | `behind c, synced` |
| `g > c` | `b>0`: `behind g, 0`; `b=0`: new `NAME~g` | `behind g, 0` |
| `g = c` | `b>s`: `behind`; `b<s`: `fits` (after 2 s quiet); `b=s`: append | `W=0`/`s<W`: `behind`; `s>W`: `differs`; `s=W`: hash |

Only synced bytes are told. What the receiver finds on its disk, after a start or after an append error, it syncs with the folders on the way before it tells of it: the newest generation, and the older one as long as that is the one `tailcopy_whole` offers. When such a sync fails, no bytes of that name are told until one works.

## Drops

`DROPPED` comes when every machine of the list has answered. One that is off the list, by `tailcopy_machines` or at a start, is not waited for; when it is put back while the drop is open and it has not answered yet, it is waited for again. After `DROPPED` no machine is waited for or counted any more. The original counts as gone when it, or a folder on the way to it, is a link or not of the right kind: such a thing is left alone, and so is what a link points to.

## Limits and timings

128 files, 8 sets, 8 peer machines, 256 cached copies, 4,096 drop notes, 8 MiB/s rate (burst 838,860 B, 1 MiB ahead), look 1 s, sync 1 s, quiet 5 s, late > 10 s, drop resend 5 s, open drop refresh 10 min, drop note kept 1 h after `ENDED`. `tailcopy_open_drops(set, {from, into})` reports open drops from disk directly after `init`.
