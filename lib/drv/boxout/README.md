# boxout: the two output streams of a program in files

`lib/drv/boxout` appends standard output and the error stream of one program to two files of a `ports_kfs_t`, soon after they were written and
never past a limit. Later anybody who has the files can check them with one digest. All memory is the caller's `boxout` (about 580 KiB, so
static data). It allocates nothing and starts nothing.

| Value of `boxout_config` | Meant for real use |
|---|---|
| `limits[BOXOUT_OUTPUT]` | 64 MiB |
| `limits[BOXOUT_ERRORS]` | 4 MiB |
| `longest_wait_ms` | 2,000 |

## Rules

- `boxout_init` keeps the views of the two names: their bytes must live as long as the `boxout`. The names differ. A file that is there already
  is continued: its bytes count under the limit and are never cut off.
- A stream is appended and synced when its buffer (256 KiB) is full, when its oldest byte has waited for `longest_wait_ms`, and when
  `boxout_flush` is forced. The time rule works only inside `boxout_flush`, so the caller calls it in every turn. `now_ms` is a monotonic clock.
- `boxout_add` answers with a code and the number of bytes it took:

| Code | Meaning |
|---|---|
| `BOXOUT_OK` | all taken |
| `BOXOUT_LIMIT` | all taken, but only what fits under the limit is kept; the rest is dropped and counted (`boxout_dropped`) |
| `BOXOUT_FAILED` | an append failed; the bytes taken are still in the buffer, the caller offers the others again |
| `BOXOUT_REFUSED` | a wrong call, nothing taken |

- A piece of at most `boxout_room` bytes is always taken whole. Room is 0 only when a full buffer cannot be written.
- After a failed append the next attempt first cuts the file back to the last good length, then writes the whole buffer. So a torn append leaves
  no byte twice. A file that became shorter than that length cannot be mended: the append fails until the caller gives up.
- One stream that cannot be written does not hold up the other one.

## Digest

`boxout_digest` starts from 32 zero bytes. For standard output, then for the error stream, it takes first the length of the file (8 bytes, little
end first), then its content in blocks of 64 KiB (the last one may be shorter, an empty file has none). Each step is
`digest = SHA-256(digest followed by the piece)`. It reads the files, not the memory. A missing file counts as an empty one. While bytes still wait
(`boxout_waits`) there is no digest.

The same with another tool, for `job.out` and `job.err`:

```
python3 -I -c '
import hashlib, os, sys
digest = bytes(32)
for name in sys.argv[1:]:
    content = open(name, "rb").read() if os.path.exists(name) else b""
    blocks = [content[at:at + 65536] for at in range(0, len(content), 65536)]
    for piece in [len(content).to_bytes(8, "little")] + blocks:
        digest = hashlib.sha256(digest + piece).digest()
print(digest.hex())' job.out job.err
```

The sample of the test is `seq 1 20000 > job.out; printf 'two warnings\n' > job.err`, its digest
`98fd0152ca512d9e0fa9a31a713460c54b4004e9c158bedb4f5104a858f43c03`.

Output may hold secrets: this module does not look for them.
