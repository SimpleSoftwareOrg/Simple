# lib/drv/treeput: a version as real files, by writing only what differs

A build engine needs real files. `treeput_to` makes a folder hold exactly one version, a view of `lib/ds/treerows`. When the folder already
holds another version it touches only the difference, else it lays all files from nothing. All memory is the caller's: the struct `treeput`
has about 70 KiB, so `static`. The calls to the kernel go through the table `treeput_sys`; the real one is `treeput_sys_libc`.

## The calls

| Call | What it does |
|---|---|
| `treeput_init(folder, config)` | Checks and keeps the config, touches nothing |
| `treeput_to(folder, held, wanted)` | Lays `wanted`. `held` is the version the caller expects there, `NULL` when it expects none. The caller has asked `treerows_base_sound` and `treerows_view_sound` for both |

| Part of the config | Content |
|---|---|
| `folder` | The open folder. Everything lies in it, and the caller closes it |
| `source.bytes` | Gives the bytes of a row, for a link its target. Their length is checked, not their digest: that is the matter of the store |
| `source.repository` | A row "another repository" makes nothing here. The caller gets it by name with the open folder above it, and lays that folder itself: when the row is new or has changed, and always when the tree is laid anew. After a change the old content is still there. When somebody put something else in its place, the caller answers no, and the next call lays all anew |
| `machine_start` | A number that differs after each start of the machine |

| Answer | Means |
|---|---|
| `TREEPUT_OK` | The version is there. `folder->report`: files written, files removed, laid anew or not |
| `TREEPUT_NOT_GIVEN` | The source said no, or gave another length, or a target that no link can have |
| `TREEPUT_NO_ROOM` | The disk is full |
| `TREEPUT_FAILED` | The kernel refused something, also when all was laid anew |
| `TREEPUT_ARGUMENT` | No `wanted`, or a path that `treerows_path_ok` refuses |

After any other answer nothing has to be cleaned by hand: when the cause is gone (the disk has room again, the source gives the bytes), the
next call puts it right.

## In the folder

| Name | Holds |
|---|---|
| `tree` | The files. Only this one is for the engine |
| `note` | "in work" or "whole", the start of the machine and the digest of the version |
| `new` | The file being written. It is renamed into the tree. It can stay after a stopped run |
| `old` | What is being cleared |

These four names belong to the program. A folder that somebody else made under the name `note` or `new` is cleared when it is in the way.

## The rules

- **The order.** First the note "in work", then the files, then the note "whole" with the new digest. So a run that was stopped anywhere is
  repaired by the next one.
- **When the note is believed.** Only when it says "whole" with the digest of `held` and this start of the machine. Otherwise all is laid anew.
- **No sync.** After a loss of power a note can be there while the files are not. That is why it names the start of the machine.
- **Links are never followed**, neither one of the tree nor one that somebody put there. Every folder on the way is opened by itself.
- **Unchanged files are not touched** and keep their time. A file whose mode alone changed is written anew.
- **Not as expected.** When a file to remove is missing, or a folder on the way to a change is missing or is something else, all is laid
  anew. What somebody else changed or removed is not noticed where the two versions do not differ.
- **What others made in `tree`** (outputs of the engine) stays during a step, and a folder with such files stays too. When the tree is laid
  anew everything in `tree` goes, at any depth, also folders that are closed for writing.
- **One at a time.** Two calls for one folder at the same time are not safe: the caller holds a lock.

`tree` must not be a mount point, because files are renamed into it.

## Times

A copy of this repository, contents in memory, shared workstation. Five rounds each, for 12,208 files (83 MB) at load 18 and for 16,014 files
(102 MB) at load 11:

| | Files | In memory | On a disk |
|---|---:|---:|---:|
| from nothing, empty folder | 12,208 | 192 ms | 604 ms |
| | 16,014 | 249 ms | 566 ms |
| anew, over the old tree | 12,208 | 308 to 320 ms | 0.8 to 1.4 s |
| | 16,014 | 409 to 417 ms | 844 to 852 ms |
| 10 changed files | 12,208 | 10 to 12 ms | 11 to 16 ms |
| | 16,014 | 13 to 17 ms | 13 to 14 ms |
| the same version again | 12,208 | 5 to 6 ms | 6 to 8 ms |
| | 16,014 | 7 to 8 ms | 6 to 7 ms |

At load 30 to 36, with 15,669 files on a disk, all from nothing took 1.4 and 2.2 s and 10 changed files 13 to 29 ms, once 635 ms.
Most of a small step is reading the two tables: two digests and two walks.

## Tests

| Test | Covers |
|---|---|
| `treeput_steps_test` | 1,000 random steps on real files, each checked by walking the folder; times and file numbers of unchanged files; the same version again; a version with changes on top |
| `treeput_stop_test` | A run stopped at every call to the kernel, also in the middle of a write: in a step, in a new folder, over another tree; the next call goes on or goes back to the old version. Another start of the machine |
| `treeput_foreign_test` | Links that lead out, at every place; files and folders of others, 1,100 deep and 600 with long names in one folder, also under the names `note`, `new` and `old`; what is missing; other notes |
| `treeput_refuse_test` | Each refusal, a full disk, open folders after 200 stopped runs |
| `treeput_fuzz` | Any versions over a file system in memory, with faults, stops, damaged trees and notes |

A real loss of power is not tested. The names in the tests are all UTF-8: Buck2 watches the folder where tests write, and a file name that is
not UTF-8 there made one of its builds fail.
