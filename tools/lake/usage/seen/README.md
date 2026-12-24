# tools/lake/usage/seen

"Was this answer counted before?" A fixed set of answer ids over memory of the caller. Pure: no files, no clock.

`usage_seen_add` tells for one `usage_answer`:

| Result | Meaning |
|---|---|
| `USAGE_SEEN_NEW` | count it |
| `USAGE_SEEN_REPEAT` | the same id with the same six token kinds was counted |
| `USAGE_SEEN_DIFFERENT` | the id was counted with other numbers, or another kind was unknown; the first numbers stay |
| `USAGE_SEEN_FULL` | a new id, but `capacity` ids are held; known ids are still found |
| `USAGE_SEEN_INVALID` | the answer has no id or no harness |

An id belongs to its harness: the same id of two harnesses is two ids. The set keeps no id: the key is the first 8 bytes
of SHA-256 of harness and id, beside it stand 4 bytes of SHA-256 of the token kinds. Among 6,000,000 ids the chance that
any two share a key is about 1 in a million.

The caller fills `keys`, `digests` (`slots` elements each, 12 bytes together), `slots` (a power of two) and `capacity`
(below `slots`), then calls `usage_seen_start`, which empties the set. Three quarters full is a good limit.

## Tests

`usage_seen_test`: new, repeat, different, two harnesses, a full set, and a table of 8 slots in which ids fall on the
same slot.
