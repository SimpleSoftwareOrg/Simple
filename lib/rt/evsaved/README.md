# evsaved: the states of all systems at one place of the event file

A program can start in moments although its event file is years old: it goes on from a saved state and folds only the
events behind it. A saved state is a cache, never truth. Whatever is wrong with it, the answer is `EVSAVED_NONE`, and the
caller folds the whole file. The module does not know what the parts mean.

## The file

Two files in the folder of the port, `saved.0` and `saved.1`. So one folder serves one event file. Numbers are
little-endian. The bytes of a part are filled up with zeros to a multiple of 8.

| Piece | Bytes | Content |
|---|---:|---|
| Head | 128 | 0 magic `evsaved1`; 8 version `u32`, 1; 12 bytes of the head `u32`, 128; 16 offset `u64`; 24 number of the group `u64`; 32 CRC of the group `u32`; 36 parts `u32`, at most 512; 40 records `u64`; 48 key of the program, 32 bytes; 80 zeros; 124 CRC-32C of bytes 0 to 123 |
| Part: head | 64 | 0 name, 1 to 47 bytes, zero-padded; 48 length `u64`, at most 67,108,864; 56 index of the part `u32`; 60 zero |
| Part: bytes | rounded up to 8 | the bytes, then zeros |
| Part: end | 8 | 0 CRC-32C of its head and its rounded bytes; 4 zero |
| End | 32 | 0 magic `evsaved.`; 8 bytes of the whole file `u64`; 16 parts `u32`; 20 CRC of the head `u32`; 24 zero; 28 CRC-32C of bytes 0 to 27 |

The smallest file has 160 bytes.

## How it is called

1. `evsaved_init` with a window of 128 to 1,048,576 bytes, a multiple of 8. The window belongs to the module from then on.
2. `evsaved_find` with the key, always, also before the first writing. It gives the head of the newest usable file.
3. `evsaved_read_part` for each part, by name. In the order of writing no search is needed; any order works.
4. To save: `evsaved_begin`, then for each part `evsaved_part` with the same argument again while it says `EVSAVED_MORE`,
   then `evsaved_end` in the same way. A call writes at most one window. Small parts gather in the window.

| Answer | Why |
|---|---|
| `EVSAVED_MORE` | call again with the same argument |
| `EVSAVED_ARG` | a call in the wrong order, or a name, count, room or window that is not allowed |
| `EVSAVED_NONE` | nothing usable for this key, or no such part |
| `EVSAVED_SMALL` | the room is too small; `count` says how much is needed |
| `EVSAVED_NO_SPACE`, `EVSAVED_IO` | the write failed; this file is given up, the older one stays; `evsaved_begin` starts anew |

## The two files

A new state is written beside the good one, never over it, and counts only when its end is there. So a crash while writing
never costs the older one. `evsaved_find` takes the larger group; with equal groups `saved.1`.

When none is usable, the next state goes first over a file whose head or end is broken, or one for this key with a broken
part; then over the one with the smaller group. The parts of another program's file are not read. So such a file with a
broken part counts as whole, and a whole one with a smaller group is given up before it.

## What the caller must know

- `evsaved_find` reads the whole file that it accepts, and `evsaved_read_part` reads and checks its part again. After
  `EVSAVED_NONE` the room may be partly written.
- Nothing here compares the place with the event file. The caller does: offset, number and CRC of the group. When it does
  not fit, he folds the whole file; no older state is offered.
- The bytes of a part must stay the same until `evsaved_part` says `EVSAVED_OK`.
- Names of parts must differ. This is not checked.
- A part with an address of memory in it cannot be loaded by another process. That is the caller's rule.

## Tests

| File | Shows |
|---|---|
| `tests/evsaved_form_test.c` | the bytes of a small file; what was saved reads back equal with 0, 3 and 512 parts; the window changes no byte; how much a call writes |
| `tests/evsaved_doubt_test.c` | every changed byte and every cut of a small file, another key, another version, wrong fields with right sums |
| `tests/evsaved_turn_test.c` | the two files in turn; which file is given up; a death at every file step, torn writes, a full disk; calls in the wrong order |
| `tests/evsaved_fuzz.c` | any bytes, and changes of good files: usable exactly when a second reader in `tests/evsaved_judge.c`, with a CRC of its own, says so |
