# knowhow_pieces

`knowhow_pieces` is a pure package in House's `knowhow` subsystem. It cuts an article's steps and light Markdown body into short pieces that fit one document
line. It holds no state of its own, allocates no memory, and decides nothing about who may read.

## Piece kinds

| Kind | Value | Source slice | `number` |
|---|---|---|---|
| `KNOWHOW_PIECE_STEP` | 1 | `steps` | 1, 2, 3, ... for non-empty step lines |
| `KNOWHOW_PIECE_HEADING` | 2 | `body` | 0 |
| `KNOWHOW_PIECE_POINT` | 3 | `body` | 0 for `-`/`*`/`+`, or parsed 1 to 4 digits |
| `KNOWHOW_PIECE_TEXT` | 4 | `body` | 0 |

`start` counts bytes inside `steps` for `KNOWHOW_PIECE_STEP` and inside `body` for all other kinds. `sizeof(knowhow_piece)` is 16 bytes.

## Limits

- Each piece is 1 to 800 bytes (`KNOWHOW_PIECE_BYTES_MAX`).
- At most 4,096 pieces are emitted (`KNOWHOW_PIECES_MAX`); `knowhow_pieces_cut` becomes true after `knowhow_pieces_next` stops because more pieces remained.
- If `steps` or `body` is longer than 1,048,576 bytes (`KNOWHOW_PIECES_TEXT_MAX`), the walk emits nothing and `knowhow_pieces_cut` is true from the start.
- `knowhow_pieces_plain` accepts sources up to 800 bytes; longer sources write nothing and return 0.

## Decisions for readers

- A numbered point keeps the number written in the article (`0012. a` produces `number = 12`).
- When a piece is split across multiple outputs, every part after the first has `continued = true`; a page must not draw the point's mark again.

## Files

- `knowhow_pieces.h`: public constants, types, and functions.
- `src/knowhow_pieces_internal.h`: shared byte-classification helpers.
- `src/knowhow_pieces_walk.c`: linear-time walk and line classification.
- `src/knowhow_pieces_plain.c`: inline mark stripping and UTF-8 truncation.
- `tests/`: unit tests and `knowhow_pieces_fuzz.c`.
