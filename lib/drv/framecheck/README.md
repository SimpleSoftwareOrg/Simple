# framecheck: local hash and crop checks for a stored frame

`lib/drv/framecheck` is a driver of `lib/drv/loop`. It reads a stored frame blob and, for crop, a
reference crop blob through the `evhost_blob_fn` and context in `framecheck_config`. It runs
`lib/fmt/pngrows` with `lib/fmt/pixcheck` over the frame and answers with one `framecheck.done` event.
It uses caller-owned static storage only, allocates nothing, and has no dependency on `lib/drv/blobs`
(tests wire a real blob store).

## Entries and outcomes

`lib/mod/framecheck/catalog` holds the two external entries. No frame byte is ever copied into an
event: the done event carries only `request_num`, one outcome, a count and 32 digest bytes.

| Entry | Fixed part | Direction |
|---|---|---|
| `framecheck.wanted` | 88 bytes | module to driver |
| `framecheck.done` | 48 bytes | driver to module |

`framecheck.wanted` has `request_num` at 0, `frame_hash` at 8, `ref_hash` at 40, `left`, `top`,
`width`, `height` at 72, 74, 76, 78, `kind` at 80, `tol_pct` at 81, `delta` at 82 and 5 zero-checked
reserved bytes at 83. `kind` is 1 (`hash`) or 2 (`crop`). For hash, `ref_hash` is the expected
digest. For crop, `ref_hash` names the reference blob.

`framecheck.done` has `request_num` at 0, `outcome` at 8, 3 zero reserved bytes at 9, `differing` u32
at 12 and `digest` 32 bytes at 16. Outcome 0 is never sent.

| Outcome | Number |
|---|---|
| `FRAMECHECK_MATCH` | 1 |
| `FRAMECHECK_NO_MATCH` | 2 |
| `FRAMECHECK_FRAME_MISSING` | 3 |
| `FRAMECHECK_REF_MISSING` | 4 |
| `FRAMECHECK_FRAME_BAD` | 5 |
| `FRAMECHECK_REF_BAD` | 6 |
| `FRAMECHECK_REQUEST_BAD` | 7 |

## Failure cases and checks

- Request bad (7): payload length is not 88, payload is NULL, `kind` is not 1 or 2, `tol_pct` is
  over 100, or any reserved byte is nonzero. The driver answers once with `request_num` copied when
  at least 8 bytes are present.
- Frame missing (3): the blob callback returns NULL for `frame_hash`.
- Frame bad (5): `pngrows_info` or `pngrows_read` refuses the frame, or the rectangle is empty or
  outside the frame (`left + width > frame width` or `top + height > frame height`).
- Reference missing (4): crop kind and the blob callback returns NULL for `ref_hash`.
- Reference bad (6): crop kind and the reference blob length is not `width * height * 3`.
- Hash kind computes the rectangle digest and compares it with `ref_hash` in constant time with
  `pixcheck_digest_equal`; it always returns the digest, for 1 and 2 alike, and `differing` is 0.
- Crop kind returns `differing` (pixels past `delta`) and a zero digest.

A delivery with `again` set is ignored and pushes no second answer. Unknown kinds and other systems
are ignored. A request is checked to completion inside `take`, one at a time.

## Memory and limits

`sizeof(framecheck)` is 1,116,624 bytes: `pngrows_work_t` 1,115,368 bytes, `pixcheck_run` 224 bytes,
and 1,032 bytes of config, inlet, pending ring and counters. The caller allocates it statically.
The pending ring holds 16 answers behind `drv_inlet`; over 16 answers are dropped and counted.
`pngrows` limits frames to 4096 by 4096 and IDAT to 1,048,576 bytes. Frame width and height come from
the PNG header. The check holds at most the frame and reference blob windows at once, the two
windows `lib/drv/blobs` allows.

Time for one 1280x800 hash check: about 22 to 30 ms of CPU time on the test machine, measured inside
the release `framecheck_full_frame_test` process with `clock()` (five runs: 0.030, 0.022, 0.028,
0.023, 0.022 s).

## Files and tests

| File | Concern |
|---|---|
| `framecheck.h` | public types, config, init, driver vtable, dropped count |
| `src/framecheck_init.c` | config refusals, init, driver vtable, turn, idle, busy |
| `src/framecheck_emit.c` | inlet push, bounded pending ring, done emit |
| `src/framecheck_take.c` | take dispatch, payload framing, request number copy |
| `src/framecheck_check.c` | request/rect/reference checks, blob load, pngrows and pixcheck run, result |
| `tests/kit_*` | fixture app and host over `simfs` and a real `lib/drv/blobs` store |
| `tests/framecheck_driver_test.c` | hash and crop match and no match, every outcome, order, replay, ring capacity, init refusals |
| `tests/framecheck_full_frame_test.c` | a 1280x800 frame hash match |
| `tests/framecheck_fuzz.c` | arbitrary request bytes and grafted requests over stored blobs |
