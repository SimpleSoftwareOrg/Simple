# lib/io/markpage

A note that outlives the process. A program writes down what it is doing, often and nearly for free: into one page of a file that is
mapped into its memory. When it dies the page is still in the file, and the next start reads what the last one did.

    static markpage page;
    unsigned char last[MARKPAGE_NOTE_BYTES];
    (void)markpage_open(&page, path);
    uint32_t count = markpage_get(&page, last, sizeof last);
    (void)markpage_put(&page, "job 17", 6);
    markpage_close(&page);

- `markpage_open` makes a missing file with mode 0600; the folder must be there. A file of another size is written anew as one page of zeros,
  whatever was in it. A link is refused. On false the page is closed; `put`, `get` and `close` may still be called, so no start stops here.
- `markpage_put` is false for a closed page and for more than 256 bytes. An empty note is good and says "nothing going on".
- `markpage_get` gives the number of bytes of the newest whole note. It gives 0, and leaves the room as it was, when there is no note, when
  the note is empty, when the page is closed and when the room is too small. Give it 256 bytes.
- `markpage_sim` is the same page over 4,096 bytes of the caller. Nothing is cleared, so a note also outlives a simulated program.
- `put` and `get` take a `void *` (a `markpage *`), to fit into two function pointers. No package in `lib/rt` links this one.

## The page

Two places, at 0 and at 2,048. Note n lies in place n mod 2, so a new note never touches the one before. Numbers are little-endian.

| In the place | Bytes | Content |
|---|---:|---|
| 0 | 4 | CRC-32C of the rest: bytes 4 to 16 + count |
| 4 | 4 | count, 0 to 256 |
| 8 | 8 | number of the note, 1 to 2^63 - 1 |
| 16 | count | the note |

A place that does not fit is no note. After the last number the page is cleared and the count begins again at 1.

## What it keeps

| Event | The note |
|---|---|
| the process ends or is killed | is there; if it died inside of `put`, perhaps the one before |
| the machine stops or loses power | may be old, torn or gone: nothing is ever synced; a torn one is found by its sum |

- One writer. Two processes with the same page spoil each other's notes.
- Someone who cuts the file short while it is mapped ends the process with SIGBUS. The file belongs into the program's own folder.
- The zeros of a new page are written, so that the disk has room for them before the first note. A full disk was not tested.
