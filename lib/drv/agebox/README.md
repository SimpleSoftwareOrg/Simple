# agebox: lock and open bytes with the program age

`lib/drv/agebox` locks bytes for 1 to 32 openers at once and opens them with the opener of this machine. The program `age` (1.4.0 or
newer, format age-encryption.org/v1) does all of it; there is no cryptography here. It gets the bytes through a pipe. No clear byte is
written to a file or stands in an argument, and there is no file port in this package.

| Answer | Meaning |
|---|---|
| `WRONG_CALL`, `BUSY` | a hole in the call or the setup; a call while another one runs |
| `OTHER_PROGRAM` | the file is missing, unreadable, above 32 MiB, or its SHA-256 is not the one of the setup |
| `BAD_OPENER` | none, more than 32, or not `age1pq1` with small signs: the makers of age warn of the older kind |
| `TOO_MUCH`, `OTHER_FORM` | above 1 MiB clear or 1,179,648 bytes locked, or the room is too small; not a file of age |
| `NOT_STARTED`, `TOO_LATE` | it could not be started; it was not done after 10 s and was ended |
| `REFUSED`, `BROKEN` | it said no: not for this opener, or changed; it died, or left before it had read everything |

- A call waits until it is done. The caller gives the clock and `pause`; `pflock_sys_libc.pause` is a real one.
- When a run ends with another answer than OK, all that it wrote into the room is wiped. A call that is refused before the start writes
  nothing and leaves older bytes in the room: wipe them yourself before you use a room again. A call out of `pause` needs a room of its own.
- Clear bytes that the caller gave or got are his: `agebox_wipe`.
- What age says is read and dropped. A locked file does not prove who made it: compare its digest with the one you expect.
- The file of the program is checked once, at the start. Nobody but the administrator may write in its folder: a later exchange is not seen.
- `folder` is the working folder of the program; give an empty one. Input and room must not overlap.
- An `agebox` has about 150 KB: static memory.

## Measured figures

| Openers | Time | Largest memory | Locked size |
|---|---|---|---|
| 4 | not measured yet | not measured yet | not measured yet |
| 32 | not measured yet | not measured yet | not measured yet |

## Trial folder

To run `agebox_real_test`, set `AGEBOX_TRIAL` to a folder that holds:

- `age`: the program `age` (1.4.0 or newer)
- `one.key`, `two.key`, `three.key`, `four.key`: private key files made with `age-keygen -pq`
- `one.pub`, `two.pub`, `three.pub`, `four.pub`: matching public parts, one line each
- `empty`: an empty folder

Key files and public parts never go into the repository.
