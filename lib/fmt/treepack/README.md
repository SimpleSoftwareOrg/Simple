# lib/fmt/treepack

The list of the files of a tree as bytes: all of it, or only what differs from a version the other side has. Pure: no I/O, no memory of its own. Names, sizes and digests only; contents travel another way. `treepack_write_whole` and `treepack_write_difference` write, `treepack_head_read` says which version a record needs, `treepack_apply` gives the rows of the result, `treepack_missing` says which contents are not there yet: each once, small ones first.

| Place | Bytes | Content |
|---|---|---|
| 0 | 10 | `treepack`, version (1 byte: 1), form (1 byte: 1 whole, 2 difference) |
| 10 | 32 | digest of the tree that results (`treerows_digest`) |
| 42 | 32 | digest of the base; zeros in the whole form |
| 74 | | rows, in the byte order of their paths |
| end | 3 | three zero bytes, then nothing |

A row holds mode (1 byte; 0 is deleted), shared prefix length with the path before (1 byte), further byte count (1 byte), and those further bytes. For a mode above 0 it is followed by size (8 bytes, low byte first) and content digest (32 bytes). A deleted row has neither. The first row shares 0 bytes. Modes are those of `treerows_mode`.

There is one way to write a tree, so equal trees produce equal bytes. The shared prefix is as long as possible, and a difference holds no row equal to the base and no deleted path missing from the base. Reading refuses every other encoding: when `shared` is below the length of the previous path, the first further byte must be greater than `last[shared]` as unsigned bytes.

**Refused** is every record whose rows do not give exactly the tree it names. Only for `NO_ROOM` more memory helps; for every other fault ask for the whole form.

Before calling, the caller must check `treerows_base_sound` on the base version. The `treepack_room` storage must not overlap the base memory. The output buffer for writing needs one byte more than the record size (`core_buf_t` keeps a trailing zero byte). After a refused write the buffer holds the same content as before; after `NO_ROOM` it must be started again with `core_buf_init` before more is written.

A repository has no content, so it is never missing. `NO_HASH` has no test.

The 15,729 files of this repository on 25 December 2026 are 839,583 bytes, the first 13,000 of them 692,955, so they fit into 1 MiB. 20 changed files are 1,770 bytes. (Counted by a separate program in another language.)

| Test | Covers |
|---|---|
| `tests/treepack_form_test.c` | exact whole and difference bytes, empty records, overlay equivalence, a size of eight different bytes, longest paths, buffer room and rollback, unsound trees, header reading, high path bytes |
| `tests/treepack_refuse_test.c` | all cuts, wrong or missing base, result digest check, unknown forms, non-canonical rows, no-op rows, paths above 255 bytes, unsound results, trailing bytes, room edges |
| `tests/treepack_missing_test.c` | small-first order, skipping present contents, deduplicating repeated content and skipping repositories, short list refusal |
| `tests/treepack_random_test.c` | 1,000 random tree pairs, with sizes that fill all eight bytes, round-tripped as whole and difference with wrong-base checks; 1,000 random trees checking missing order, uniqueness, and completeness |
| `tests/treepack_fuzz.c` | fuzz entry calling `treepack_fuzz_run` (`tests/treepack_fuzz_run.c`) over arbitrary bytes, mutations of the fixed records, random pairs of 64-path trees, and `treepack_missing` invariants |
| `tests/treepack_fuzz_replay_test.c` | replays whole, empty whole, difference, and empty byte inputs through `treepack_fuzz_run` |
