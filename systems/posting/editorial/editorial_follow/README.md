# posting.editorial follow types

The live-post follow event vocabulary of the `posting.editorial` catalog. It holds the constants and fixed
record layouts for `editorial.pub_follow_op`, `editorial.pub_follow_alert`, and `editorial.pub_follow_closed`.
The catalog package defines the matching entries and lock; this package exposes only their types and limits.

## Limits

- `editorial.pub_follow_op` is 64 B fixed with a remote id tail of at most 128 B.
- `editorial.pub_follow_alert` is 56 B fixed.
- `editorial.pub_follow_closed` is 40 B fixed.
- Ids are 16 B; follow operation 2 is edit and 3 is delete.
