# `ui` catalog

The four events of a page. `docs/ui-stream.md` is the first design, with three events and the reasons 1 to 9; what stands here is newer. A driver pushes them (`lib/drv/uistream` for a window on the same machine), and the application's
folds and handlers consume them.

| Entry | Fixed | Fields | Tail |
|---|---|---|---|
| `ui.opened` | 16 B | `conn` u64, `slot` u8 (0..3), 7 reserved bytes | none |
| `ui.action` | 16 B | `conn` u64, `bytes` u32 (1..16384, the tail length), 4 reserved bytes | the client line as received, without `\n` |
| `ui.closed` | 24 B | `conn` u64, `sent` u64, `drop_bytes` u32 (0..16385), `reason` u8 (1..13), `skipped` u8, 2 reserved bytes | none |
| `ui.viewer` | 24 B | `conn` u64, `person` u32 (not 0), `session` u32 (0: none), `slot` u8 (0..15), `way` u8 (1..2), `how` u8 (1..3), `spare_byte` u8 (0), `spare_word` u32 (0) | none |

## Who looks

A connection has one first event: `ui.opened` when the program knows no person, `ui.viewer` in place of it when it does. `ui.action` and
`ui.closed` follow with the same `conn`.

- `person` is a number of the application and means nothing outside of it. No name, address or kind of browser is stored.
- `session` is the application's number of the sign-in, 0 where there is none.
- `slot` is the connection's place in the driver of its way. It is used again after a close.
- `way`: 1 a window on the same machine, 2 a browser.
- `how` the person is known: 1 the settings name them, 2 the signed word of an outside sign-in, 3 a session of our own. With 1 nobody signed in, so
  a press there is not proof of a person's yes.
- The spare fields are plain fields that hold 0, so a later range can give them a meaning. A field of the role `reserved` never could.

## The number of a connection

`conn` is `starts << 32 | low`. After `ui.opened`, `low` is a counter from 0. After `ui.viewer`, its top three bits are the way (`UI_WAY_SHIFT`) and
the rest is a counter from 1, so two ways never give the same number. Way 7 is kept for calls that come from no page. `starts` counts how
often the event file was opened and stays far below 2^31. The highest bit of `conn` is therefore never set here; a planned catalog
of presses (`press`) marks its own calls with it.

The stored line of a press is found by `conn` and its place among the `ui.action` of that `conn`. This is not the name of the press: a press that
may come twice is known by its person and the number that the page gave it (#1731).

## Why a connection ended

| Reason | Meaning | Written by |
|---:|---|---|
| 1 | the peer went away | `uistream` |
| 2 | sending failed | `uistream` |
| 3 | a line too long | `uistream` |
| 4 | no progress in writing | `uistream` |
| 5 | the server stopped, or the event file was opened again | `uistream`, only the second |
| 6 | not known | nobody yet |
| 7 | a bad frame (an empty line) | `uistream` |
| 8 | a page too large to draw | nobody yet |
| 9 | stale for too long | `uistream` |
| 10 | the sign-in ended | `uistream`, when the application names a person |
| 11 | the same person opened a newer page and has no more room | nobody yet |
| 12 | the same page came again | nobody yet |
| 13 | another person or sign-in is there now | `uistream`, when the application names a person |

## The order of release

First comes a release whose front system has `ui.viewer` as an input, reads the person from it and knows the reasons up to 13. Only a later release gives
`uistream` a person. An older program takes a reason above 9 from the file without checking it, so its folds meet a number they do
not know. It skips `ui.viewer`, whose kind it does not know, but still reads the presses after it, so it would see presses without a person.

## The lock

`ui.lock` holds the hashes and ranges; regenerate it with
`python3 -I -B tools/evlock.py --root . write lib/mod/ui/catalog > lib/mod/ui/catalog/ui.lock` after any change.
Never change an entry that has shipped. One thing may: a range can grow wider, never narrower. `ui.closed.reason` did, from 9 to 13; the bytes and the hash
of the entry are the same.
