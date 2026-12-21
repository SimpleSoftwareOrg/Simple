# `ui` catalog

The three events of the UI stream (`docs/ui-stream.md`, #275). The driver `lib/drv/uistream` pushes all three;
the app's folds and handlers consume them.

| Entry | Fixed | Fields | Tail |
|---|---|---|---|
| `ui.opened` | 16 B | `conn` u64, `slot` u8 (0..3), 7 reserved bytes | none |
| `ui.action` | 16 B | `conn` u64, `bytes` u32 (1..16384, the tail length), 4 reserved bytes | the client line as received, without `\n` |
| `ui.closed` | 24 B | `conn` u64, `sent` u64, `drop_bytes` u32 (0..16385), `reason` u8 (1..9), `skipped` u8, 2 reserved bytes | none |

`conn` is `starts << 32 | counter`. Close reasons: 1 peer gone, 2 send failed, 3 line too long, 4 stalled write,
5 server stop, 6 unknown, 7 bad frame (empty line), 8 render overflow, 9 stale timeout. Reasons 5, 6 and 8 are
reserved and not written today.

`ui.lock` holds the hashes and ranges; regenerate it with
`python3 -I -B tools/evlock.py --root . write lib/mod/ui/catalog > lib/mod/ui/catalog/ui.lock` after any change,
and never change an entry that has shipped.
