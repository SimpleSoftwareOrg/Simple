# opening: the table of recorded openings

Pure: no clock, no allocation. The caller keeps the 16 slots (`OPENING_SLOTS`, 72 bytes each) in its own memory, zeroed at the start,
and hands in the time in seconds. After a restart everything is closed.

A content that may be shown only after its opening is on record goes: `opening_ask`, the record is written, `opening_answered`,
`opening_take`, show only on `OPENING_STORED`.

| Function | Result |
|---|---|
| `opening_ask(slots, key, number, now_s)` | `number`, or 0: all 16 slots busy, `number` 0 or held by a live slot, `thing` empty or over 48 bytes, a time too large |
| `opening_answered(slots, number, stored, now_s)` | the asked slot of that number becomes stored or refused |
| `opening_take(slots, key, now_s)` | `OPENING_STORED` or `OPENING_REFUSED` exactly once, then the slot is free; `OPENING_ASKED` while unanswered |

The key is person, read and `thing` (the text of the address part, 1 to 48 bytes). Another person, read or thing gives `OPENING_NONE`.
A second ask with the same key takes the old slot, and the answer for the old number is ignored. A slot lives 60 seconds
(`OPENING_LIFE_S`) from the ask; after that an answer is ignored, a take gives `OPENING_NONE` and the slot is free.
Every call first empties the slots that are expired, and those asked after the time it is given (the clock went back), so an
emptied slot never comes back: an expired opening is not given when the clock is set back later. A clock set back to a time within
the life of a slot that no call saw expire leaves that slot alive until that time comes again.
`OPENING_WAIT_S` (5) is how long the caller waits for the answer; this module does not use it. `OPENING_CALL` and `OPENING_NOTE` name
the two ways an opening is recorded; they are the caller's.
