# pageread: the driver that asks the guest about its page

`lib/drv/pageread` is a `drv` of `lib/drv/loop`. It takes a closed question (`pageread.wanted`), asks the page reader
in the guest over a Unix socket, judges the answer with `lib/fmt/pagetree` and pushes one small `pageread.done`.
What a page shows can hold members' names: the page list lives in this driver's memory only, is wiped after each
answer and is never put into an event, a blob or a log. Entries and layouts: `lib/mod/pageread/catalog`.

| File | Concern |
|---|---|
| `pageread.h` | public types, limits, `pageread_init`, `pageread_driver`, accessors |
| `src/pageread_driver.c` | configuration checks, `take`, the driver table |
| `src/pageread_line.c` | one question at a time: connect, send, receive, the time limit, wiping, `cancel` |
| `src/pageread_parse.c` | the question's tail and its checks |
| `src/pageread_compose.c` | the line sent to the reader |
| `src/pageread_judge.c` | the verdict from the page list |
| `src/pageread_emit.c` | `drv_inlet` push with hold and a ring of 32 answers |

## The line

`read N`, then ` ["name"]` for `READY` and `EQUAL` (only a named field's text is sent), ` links` for a `LOCATE` with a
link target, ` at X Y` for a `LOCATE` with a point. `N` is the driver's own 32-bit counter, started from the monotonic
clock, so that a restarted driver does not repeat a number it has just used. The reader answers `"ask":N`.

- Every question is a new connection, closed when it is answered. Nothing read earlier can be in the buffer.
- An answer whose first line has another number is skipped and counted (`late_answers`); only lines that start an
  answer are looked at until the right one comes.
- Every question is answered from a new reading. An earlier page list is never used again.
- The limit is 6 s from the moment the question is taken up, connecting included (`limit_ms`). A refused connection
  is tried again every 200 ms inside that limit.

## A question that is not in the event

An event may hold numbers only. The caller then gives `fill` in the configuration: it turns the event into a
`pageread.wanted` in the driver's memory, which is wiped as soon as the question is kept. A `fill` that cannot do it
leaves only the request number (`len` 8), and the answer is `bad request`.

## Every question gets one answer

| Case | Outcome |
|---|---|
| no answer in 6 s, half a line, the line closed or reset, no connection | `silent` |
| `pageread.cancel` (the console lock): the question on the line and every waiting one; the line is closed at once | `silent` |
| the question comes while 8 already wait behind the one on the line | `silent` |
| the request is delivered `again` after a restart: nothing is asked | `silent` |
| `{"cut":true}`, a line that is too long or not of the format | `unusable` |
| a request that does not parse, or a text that the blob store does not hold at the given place | `bad request` |

Limit: the host delivers `again` only what the last group of steps before the restart sent out. A question from an
earlier group that had no answer yet is not delivered again, and the driver cannot know of it. The module that asks
has to count its open questions as `silent` when it starts.

## The verdict, in this order

1. A password field on the page: `sign-in`. A robot check: `challenge`.
2. Host or path differ from the question: `wrong address`. A dialog or an alert on the screen: `unusable`.
3. `SCREEN`: the signed-in mark (missing: `unmarked`), then each named control (`none`, `several`). Any of them may be
   off the screen or disabled. A frame that is not in the question's list, or that touches one of them: `unusable`.
4. Other kinds: the control by role and name (`none`, `several`), and the frame rule around it.

| Kind | `yes` | `no` | Other |
|---|---|---|---|
| `LOCATE` without a point | the boxes show the control free | disabled; or something seems to lie over it (the point is given) | `above`, `below`, `unusable` (off to a side), `wrong address` (the link leads elsewhere or says nothing) |
| `LOCATE` with a point | the point is the control's centre and the reader says a click there reaches it | anything else | as above |
| `READY` | focused, editable, enabled and empty | otherwise | `unusable`: the field's text was not given |
| `EQUAL` | the text is the approved one | first differing position in `first_diff` | `unusable`: the field's text was not given. With the focus flag, judged before the text: `unfocused`, or `unusable` if the page does not say where the focus is |
| `CHECKED` | checked (`check`, `radio`) or selected (`option`) | not | `unusable`: the page does not say |

Only a `yes` to a `LOCATE` **with** a point says that a click reaches the control. `pagetree_find` calls many free
controls covered, so a `no` without a point is a reason to ask again with it, not to click.

With the flag "start page" a `LOCATE` of a link asks about the desk's own start page. The page's address has to be exactly
`file:///config/start.html`, and the link has to lead to the whole given address, never to one below it. Any other kind,
role or address with this flag is a `bad request`. No other `file:` page is ever judged: without the flag the answer is
`wrong address`.

`EQUAL` compares as `pagetree_text_equal` does: byte for byte, except that `\r\n` counts as `\n`, **one** trailing
`\n` is ignored and U+00A0 counts as a space. A letter missing, one too many or a repeated last letter is `no`.

## What an answer does not say

- A `yes` is worth something for a short time only. A module measures from the event of its own question, not from the
  answer: an answer can wait in the ring or in the inlet, and `done` does not say when the page was read. A `yes` that
  was answered before a `cancel` is worthless after it.
- `none`, `several`, `wrong address` and `unmarked` can also mean that the page is still loading. `sign-in` is
  only said for a password field.
  After the last button `none` is no proof that nothing was sent.
- A control higher than the screen answers `above` and then `below` for ever. Whoever scrolls needs a limit.

## Memory

`sizeof(pageread)` is about 1.9 MB, held by the caller: the page (`pagetree_doc`), the reader, two 64 KB line
buffers and nine questions. Nothing is allocated. After each answer the line buffers, the reader and the page are
set to zero; the approved text is read from the blob window and not copied.
