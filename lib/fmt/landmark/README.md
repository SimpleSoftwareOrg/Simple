# lib/fmt/landmark

Writes and reads the `Landing` trailer block at the end of a commit message. Pure: no I/O, no allocation, no writable static data.

**Only the last tree of a landing is proven; the steps between are not.**

## Lines

```
Landing: 412 2/3
Landing-change: 57.2
Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
Landing-takes-back: 398
Landing-breaks: lib/fmt/example
```

- `Landing:` (exactly one): landing number, 1-based place in the landing, and total commits in the landing (`1 <= place <= total`).
- `Landing-change:` (1 to 16, each `(change, version)` pair once): change number and version in every landed commit so the workshop can see which changes landed.
- `Landing-question:` (exactly one): `sha256:` followed by 64 lowercase hex digits.
- `Landing-takes-back:` (optional, at most one): landing number that this landing undoes (`0` in the struct means absent).
- `Landing-breaks:` (optional, 0 to 32, each path once): relative folder path whose readers must follow. The one who offers a change writes these lines into the message of the newest commit; `landmark_read_offer` takes them out, and `landmark_write` puts them into the landed message.

## From offer to landed message

1. `landmark_read_offer(message, &mark, &author)` reads the exact `Landing-breaks: ` lines of the last paragraph into `mark.breaks`, in their order, and sets all other fields to zero. It appends the message without these lines, and without empty lines at its end, to `author`. The other lines of the paragraph stay.
2. The caller fills in the figures.
3. `landmark_write` with the text in `author` and the same mark gives the landed message.

- An offer without `Landing-breaks:` lines is fine: `break_count` is 0.
- Every other line that begins with `Landing` is refused by R15, also `Landing-breaks:` in another spelling or before the last paragraph. The first paragraph is the title, as in git: a `Landing-breaks:` line directly under it, without an empty line, is refused too.
- More than 32 paths, a path twice, a bad path, or an indented line after a `Landing-breaks:` line is refused with the 1-based number of its line.
- `author` needs room for the whole offered message and must not overlap it. The paths point into the offered message. On a refusal the buffer is unchanged and the mark is zero.

## Behaviour

- `landmark_write` takes the author message and a `landmark_mark`, checks **R15** (refuses any author line beginning with `Landing`, ASCII case-insensitive), checks all fields and limits, and writes the whole message into the caller's `core_buf_t` (at most 65,536 bytes).
- Git reads trailers only from the last paragraph. So when the last paragraph is not the first one and all its lines are trailers (`Word: value`, the word of letters, digits and `-`, or an indented line that continues one), the block follows directly, and empty lines after that paragraph are dropped. Git then finds the author's trailers and the `Landing` lines.
- After any other message there is an empty line before the block: `landmark_write` adds one unless the message already ends in one. Trailers in a last paragraph that also holds other lines, such as prose, stay in the text, but git no longer reads them as trailers.
- On any refusal, `landmark_write` leaves the caller's buffer unchanged without setting overflow.
- `landmark_read` finds the last non-blank paragraph, refuses any line beginning with `Landing` (ASCII case-insensitive) before that paragraph, ignores non-`Landing` lines inside that paragraph (such as `Signed-off-by:`), parses the `Landing*` lines, and validates all rules. Returned `core_str_t` fields point into the input message.
- On any refusal, `landmark_read` zeroes `*mark` and returns the refusal fault and 1-based line number (when tied to a line).
- For `landmark_write`, the returned `landmark_refusal.line` is the 1-based author line number for R15, and the 1-based entry index for a refused `changes[]` or `breaks[]` item.

## Limits

- `LANDMARK_MESSAGE_BYTES`: 65,536 bytes (64 KiB) for the whole message.
- `LANDMARK_CHANGES_MOST`: 16 `Landing-change:` lines.
- `LANDMARK_BREAKS_MOST`: 32 `Landing-breaks:` lines.
- `LANDMARK_QUESTION_HEX`: 64 lowercase hex digits.
- `LANDMARK_PATH_BYTES`: 4,096 bytes per `Landing-breaks:` path.
- `sizeof(landmark_mark)` exceeds 512 bytes; callers should place it in static storage or outside tight stack frames.

## Refusals

- R15 (`LANDMARK_MESSAGE_HAS_LANDING`): any line before the block (or in the author message on write, or any but an exact `Landing-breaks: ` line in an offer) starting with `Landing` in any case.
- Missing or repeated required lines, unknown `Landing*` lines (including spaces before the colon or wrong letter case), numbers that are `0`, have leading zeros, overflow `uint32_t`, or satisfy `place > total`.
- `Landing-question:` not matching `sha256:` plus 64 lowercase hex digits.
- More than 16 changes, duplicate `(change, version)`, more than 32 breaks, duplicate break path.
- Break path that is empty, longer than 4,096 bytes, contains control bytes (`<= 0x1f` or `0x7f`, including `\n`, `\r`, `\0`) or `\`, starts or ends with `/`, or has an empty, `.`, or `..` segment.
- Message over 65,536 bytes (`LANDMARK_TOO_LONG`) or buffer too small (`LANDMARK_NO_ROOM`).

## Not here

Making commits, reading a repository, hashing questions, or deciding whether a landing is proven.
