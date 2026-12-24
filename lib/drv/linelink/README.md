# `linelink`

One lasting line between a small helper program and the application: a unix socket of our own, mode 0600, for up to 4 helpers. Lines go
both ways and have numbers; a cut or a restart of either side loses none, and doubles none for a helper that remembers its number.

An application takes three parts: the events of `lib/mod/line/catalog` as inputs (all but `line.out`, which its own module emits),
`linebook_module` in the same system, and this driver (`linelink_init`, `linelink_driver`). The driver takes no outlets. It reads the
state `line.lines` after each group, so it says and sends only what is stored.

## What a helper says and hears

| Message | Meaning |
|---|---|
| `line 1 PLACE NUMBER` | the first message of both sides: "I have your lines up to NUMBER"; a helper names the last one it has printed. PLACE is 1 to 4, and always the same for one helper |
| `say NUMBER LENGTH`, then LENGTH bytes | one line, at most 16,384 bytes of any kind, with nothing after them |
| `taken NUMBER` | "I have your lines up to NUMBER" |

Each head ends with a newline; numbers have no zeros in front (`linewire.h` reads and writes them for both sides). A helper keeps each
line until it is taken. After a cut it greets again and repeats all lines above the answered number. A helper that starts without
memory greets with 0 and counts its own lines on from the answer.

**The greeting counts more than an earlier `taken`.** The driver sends again all lines above its number that are among the last 256, with
their old numbers. So a helper that took line 40, died before it was printed and greets with 39 gets 40 again. One that greets with 0 gets
up to 256 lines again: whoever does not want to print them twice keeps the number of the last printed line. For older lines see `heard` in
`lib/mod/line/catalog`.

## Rules

- `taken` is sent only when `line.in` is stored. One line of a helper is on its way into the log at a time.
- A line of the application is sent when it is stored. It waits until the helper says `taken`; at most 256 wait for one helper.
- A helper that has bytes to read and takes none of them for 10 s is cut off. So is a connection that does not greet for 10 s. Time in
  which the application itself stood still does not count.
- The newest connection of a place wins, whichever of them greets first: an older one is cut off. This also holds with four helpers
  connected: five connections can be open at once. One more waits until one of the five ends. That happens soon: two of the five are of
  the same place, or one does not greet and is cut off after 10 s.
- A greeting is answered when no line and no earlier greeting of that place is on its way into the log. So a new line never gets a number
  that is already used. Lines are sent after a greeting when its `line.opened` is stored.
- When 256 lines wait and one more comes, `line.refused` is told when there is room again, not before.
- Reasons for a cut are in the catalog; the helper is not told them.
- While an input is held or the disk is low, nothing is read or sent.

## Known limits

- **`taken` means stored, not done.** When the application's own step refuses a `line.in`, the line is still stored and folded, and the
  helper hears `taken` and drops it. But nothing that the application wanted to do with it happens, and only an `rt.step_refused` in the
  log tells of it. A refused `line.opened` stops no line either; only what the application wanted to do then is lost.
  What a caller does: watch `rt.step_refused` (`lib/mod/stepguard` in the same system reports it when it happens often), and let the
  application answer each line that must not be lost, so that the helper asks again when no answer comes.
- The wire has no word for `form`. When a second form comes, `say` must name it too.
- A crash writes no `line.closed`. After `rt.started` nobody is connected.
- When the application begins with an empty log, a helper with old numbers is cut off with reason 5 until it starts new too.
- The driver looks at the socket every 50 ms.
