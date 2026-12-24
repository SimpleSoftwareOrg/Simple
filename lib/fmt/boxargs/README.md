# lib/fmt/boxargs

What a program in a sealed box may see and use, as one record, and the arguments for bubblewrap that make this box. Pure: no I/O, no
allocation, no writable static data. It starts nothing.

| Call | Does |
|---|---|
| `boxargs_make` | writes the whole argument list, from `bwrap` to the last word of the command, ended by `NULL` |
| `boxargs_digest` | SHA-256 over the whole record, a part for the key of a build |
| `boxargs_version` | reads what `bwrap --version` says and refuses a program older than 0.13.1 |

## The record

| Field | Content |
|---|---|
| `mounts` | up to 32: `from` outside, `to` inside, `access`. `BOXARGS_MEMORY` is an empty folder in memory: it has a `size` in bytes and no `from` |
| `work` | the folder in which the command starts |
| `pairs` | up to 32 names with a value; a name has letters, digits and `_` |
| `limits` | processor time, wall time, memory, processes, open files; each must be named |

**There is no field for a network and none for more rights.** Text from the record stands only where bubblewrap expects a value, and the command
comes after `--`.

**The limits are not enforced here.** bubblewrap has no argument for them, so they are in the digest but not in the list. Who starts the box
applies them. Only the size of a folder in memory is in the list.

Paths begin with `/` and have no empty part, no `.`, no `..` and no `/` at the end. A mount is not `/` and not `/proc` or below, on neither side:
these would bring in everything, or the processes outside. All texts of a record together have at most 16,384 bytes.

**Order.** Mounts are sorted by their place in the box, pairs by their name. So an outer mount comes before an inner one, and the same box has the
same list and the same digest, in whatever order the caller wrote it. A writable mount or a folder in memory may lie inside a read-only one, a
read-only one never inside those. The inner place must exist in the outer folder when that is read-only: bubblewrap cannot make it there.

## What the box always is

Own user, process, mount, IPC, host name and network space; user and group 1000, host name `box`; no capabilities, a session of its own; a fresh
`/proc`; no value of the caller's environment. The root holds only the named mounts and is closed for writing. The box ends with its parent.

**The caller must close its own descriptors.** Every descriptor that is open and not close-on-exec when bubblewrap starts also works in the box: an
open file can be read there although no mount names it, an open folder shows all that is in it, a connected socket still reaches the outside. Neither
the record nor the digest shows this, and the list has no argument against it. So the caller closes every descriptor or marks it
close-on-exec, except 0, 1, 2 and the filter. What stands behind 0, 1 and 2 the program can use as well; bubblewrap closes the filter itself.

- Some more things are visible without being named: `PWD` (set by bubblewrap to the work folder) and what the kernel shows in `/proc`.
- There is no `/dev`, so also no `/dev/null`.
- A socket file in a mounted folder is a way out. The caller must not name such a folder; a path does not show it.
- The rule about read-only looks at places in the box. A folder that is mounted twice, once writable, can be changed.

## Calls

`filter` is `NULL`, or points to the open descriptor of a filter for system calls. A number below 3 is refused, so a failed `open` never gives a box
without its filter. The digest knows neither the filter nor the command: a key of a build needs both beside it.

The words of a list point into the record, into the command and into the list itself. It must not be copied, and all three must stay. After a
refusal the list or the digest is zeros. `store` is scratch room; it holds the text of the digest afterwards.

`boxargs_version` fills `found` and `smallest` for the message. After `BOXARGS_OLD_PROGRAM` or `BOXARGS_NO_VERSION` the caller reports a fault of the
machine; it never starts the command without a box.

A change of the fixed arguments that a program in the box can notice needs a new number in the first line of the digest's text (`box 1`).

## Refusals

| `BOXARGS_` | When |
|---|---|
| `TOO_MANY` | more than 32 mounts, 32 pairs or 96 words of the command |
| `TOO_LONG` | more than 16,384 bytes of text |
| `NO_LIMIT` | a limit is 0 |
| `NO_PATH`, `RESERVED_PATH` | not a path as above; `/` or `/proc` in a mount |
| `NO_ACCESS` | an unknown kind of mount |
| `SIZE_AND_ACCESS_DIFFER` | a folder in memory with a `from`, without a size or above `INT64_MAX`; another mount with a size |
| `PLACE_TWICE`, `NAME_TWICE` | two mounts at one place, two pairs with one name |
| `READ_ONLY_INSIDE_WRITABLE` | also inside a folder in memory |
| `NO_NAME` | the name is not as above, or there is no value |
| `NO_COMMAND`, `NO_FILTER` | no first word; a descriptor below 3 |
| `NO_VERSION`, `OLD_PROGRAM` | not `bubblewrap N.N.N`; older than the header asks for |
| `NO_HASH` | the hash library failed (not tested) |

## Tests

| Test | Covers |
|---|---|
| `boxargs_list_test` | the exact list of three records, the order, no way to a network |
| `boxargs_digest_test` | the fixed digest, each single field, borders between fields |
| `boxargs_refusal_test` | the refusals of the record, the command and the filter; the largest box |
| `boxargs_version_test` | older, equal, newer, no version |
| `boxargs_program_test` | real boxes: only the named files and values, no socket to outside, nothing left when the parent ends |
| `boxargs_fuzz` | any record: an accepted one gives only known options, with every wall once, and the same digest in another order |

No test covers inherited descriptors: they are the caller's part. They were tried by hand with 0.11.1.

`boxargs_program_test` needs bubblewrap and bash, and a machine that allows boxes. Elsewhere it says `SKIPPED` with the reason on standard error and
passes with one check. It takes an older bubblewrap too: it asks what the arguments do, not which version may be used. It has run with 0.11.1; the
list has not been tried with 0.13.1. Of filters for system calls only one that allows everything has been tried, by hand.
