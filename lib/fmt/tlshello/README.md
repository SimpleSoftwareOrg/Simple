# lib/fmt/tlshello: TLS ClientHello server name reader

`tlshello` reads the first TLS handshake message from a client byte buffer.
It reports the server name extension before a forwarder passes traffic on.
The library is pure: no I/O, no allocation, and no writable global state.

## What it reads

Pass all bytes received from the client starting at byte zero.
Call `tlshello_read` again as more bytes arrive.
The reader walks TLS handshake records (type 22, version major 3, size 1 to 16,384) with a small cursor.
It joins a ClientHello message (type 1) split across multiple records without copying the message.

When the greeting ends cleanly at the end of a record within `TLSHELLO_RAW_MAX` (16,384) bytes, it returns `TLSHELLO_READY`.
`facts->used` is the raw byte count up to the end of that record.
Bytes after that record are ignored.
It reads one greeting. A later one in the same connection, as after a retry request of the server, is the caller's business.
`facts->name` holds the visible server name as sent, with a trailing zero byte.
`facts->encrypted` is 1 when extension 65037 or 65486 is present, and 0 otherwise.

The name is the visible one. An encrypted greeting can carry another name; the caller decides what to do when `encrypted` is set.
After a matching name, the Host line inside the encryption can still name another site on the same front. No reader outside the encryption can see that.

`tlshello_asks` returns true only when `facts` holds a valid name that equals `host` byte for byte, ignoring ASCII case.
An empty `host`, a longer `host`, or a `host` ending with a dot returns false.

## Refusals

`tlshello_read` returns `TLSHELLO_REFUSED` and sets `facts->why` to one of the values below.
`facts` is zeroed at the start of each call.
NULL arguments return `TLSHELLO_REFUSED` without crashing.

| Code | Meaning |
|---|---|
| `TLSHELLO_WHY_NOT_TLS` | Wrong record type (not 22) or version major byte (not 3). |
| `TLSHELLO_WHY_LONG` | The greeting does not end within the first 16,384 raw bytes. |
| `TLSHELLO_WHY_BROKEN` | Bad record length, bad handshake type, trailing handshake bytes, or inner length mismatch. |
| `TLSHELLO_WHY_NO_NAME` | No extension block, no extension 0, empty server name list, empty name, or only another entry type. |
| `TLSHELLO_WHY_TWO_NAMES` | More than one extension 0 or more than one entry in the server name list. |
| `TLSHELLO_WHY_BAD_NAME` | Name length outside 1..253, disallowed byte, leading/trailing/double dot, or only digits and dots. |
