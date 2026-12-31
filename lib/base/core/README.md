# lib/base/core

Byte slices, text buffers, number reading and an arena.
Look here before you write a string helper of your own; most packages use it. Nothing here allocates: the caller gives the memory.

| Header | What it gives | Take it when |
|---|---|---|
| `str.h` | `core_str_t`, a view of bytes that owns nothing, with compare (also of C strings), a view of a bounded field, find, trim and split | text comes in, or goes to another function without a copy |
| `buf.h` | `core_buf_t`, which puts bytes, text and numbers one behind the other into a fixed buffer | text goes out |
| `bytes.h` | `core_load_le16` to `core_store_be64`: numbers of 16, 32 and 64 bits in bytes, lowest or highest byte first | a file, a wire or a hash has numbers in bytes |
| `hash.h` | `core_mix64`: the mixing step of SplitMix64 (Steele, Lea, Flood 2014), no two numbers give the same; `core_fnv1a32`: FNV-1a of 32 bits. They hide nothing, and their values stand in stored data: they never change | a table needs a bucket, or a draw has to come out the same every time |
| `hex.h` | `core_hex_write`: bytes as hex digits, small letters; `core_hex_read`: the way back, capital letters refused | a hash or an id is shown or sent as text |
| `narrow.h` | `core_narrow_u16`, `core_narrow_u32`, `core_narrow_i32`: a number into a smaller type, or a no; `core_low_u8`, `core_low_u16`, `core_low_u32`: only its low bits | a length or an amount goes into a smaller field |
| `parse.h` | an unsigned decimal number, one hex digit, small letters of ASCII, the digits, the letters, the visible and the control bytes of ASCII | a number stands in text |
| `arena.h` | `core_arena_t`, which hands out pieces of one block, all given back together | several parts whose sizes are known only at run time share one block |

For memory that is an array you name, start with `CORE_BUF_START(&buf, array)` or `CORE_ARENA_START(&arena, array)`: that cannot fail and gives nothing back. For memory that comes in as a pointer, `core_buf_start` gives nothing back either: without storage the buffer starts overflowed, and the look at `core_buf_overflow` finds it. `core_buf_init` and `core_arena_init` say it at once; look at their result.

Not here: text with a form of its own, such as JSON or an address (`lib/fmt`), and tables, queues and rules (`lib/ds`).
