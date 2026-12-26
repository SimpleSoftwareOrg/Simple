# nodeframe: the frames between a head and its nodes

Writes one frame and takes one apart. Pure: no I/O, no allocation, no writable data. No byte of the network reaches a head or
a node without `nodeframe_read`.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 4 | length of the whole frame, these 8 bytes included; at most 4,096 |
| 4 | 2 | entry: its place in the catalog `nodework` |
| 6 | 2 | zero |
| 8 | length - 8 | body: the entry's record, as `lib/mod/nodework/catalog` has it |

Numbers are little-endian. Only `report` (0), `want` (1), `refused` (2) and `beat` (3) may travel. The largest frame today is a
report of 32 tries, 3,144 bytes.

| Answer | Why |
|---|---|
| `NODEFRAME_LENGTH` | below 8 or above 4,096 bytes, or the length field is not the number of bytes given |
| `NODEFRAME_ZERO` | the zero field is set |
| `NODEFRAME_ENTRY` | an entry that may not travel, or none of the catalog |
| `NODEFRAME_BODY` | `evcat_layout` or `evcat_values` refuses the body |

- `nodeframe_write` judges entry and body in the same way and writes nothing when it refuses; `*len` is then 0.
- After a refusal `nodeframe_read` leaves an empty body. After `NODEFRAME_OK` the body points into the frame, and may lie at any
  address: copy it into its struct.
- One field is not checked against another. A `run` without a wall limit, or an ended try without a cause, is for the caller to
  refuse.

Not here: sockets, collecting a frame from pieces, a handshake, proof of identity.

`tests/nodeframe_test.c` has the smallest and largest body of each entry and one case for each answer. `tests/nodeframe_fuzz.c`
takes any bytes apart, and any change of a good frame; what is accepted is written back to the same bytes.
