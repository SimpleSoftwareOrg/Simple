# lib/fmt/talkform

The five things agents tell each other, as short text that is checked. Pure: no memory of its own, no state.

- `talkform_read` reads a text into a `talkform` of the caller. Its views point into the text, so the text must stay. A
  refusal has a reason, the field that was expected, line and column. Both count from 1, the column counts bytes. After a
  refusal the form is empty.
- `talkform_write` appends the message to a buffer and reads it back. What would not come back equal is not written: it
  says false and the buffer is as before. A message that was read is written with the same bytes.
- `talkform_field_word` gives the word of a field, for example for a refusal.

Pointers must not be `NULL`; an empty text may have one.

## The text

At most 4,096 bytes, UTF-8. The only control character is the line feed; characters that nobody sees are refused, except
where an emoji needs them. First lines `name: value` in exactly this order, each with a line feed. Then nothing, or one
empty line and free text of at least one byte. A value is not empty and has no space at its ends.

| Kind | Lines behind `kind: KIND` |
|---|---|
| `interface` | `where` `name` `old` `new` |
| `finding` | `what` `where` `how` |
| `question` | `what`, 2 to 4 times `choice`, `default` (the words of one choice), `minutes` (5 to 10080), `undo` (`yes` or `no`) |
| `answer` | `question` (a number, 1 to 9223372036854775807), `choice` (may be left out when there is free text) |
| `handover` | `done` `open` `failed` |

- **A message never names a receiver** (agents-R5): the kind and the place decide who gets it. A line such as `to:`, `Cc:`
  or `send-to:` is refused. Words in the free text decide nothing.
- **A question that cannot be undone has the default `no`** (agents-R7). No two choices are the same.
- `where` is a path in the repository: parts of letters, digits, `.`, `_` and `-` with one `/` between them, never `.` or
  `..`. Nobody looks whether it is there.
- `none` is the usual word when a line has nothing to say, for example `old: none` for a new function.
- The caller makes the end time from `minutes` and its clock. Only the caller can check whether the choice of an answer is
  one of the question's.

## One example of each kind

```
kind: interface
where: lib/ds/bell
name: bell_ring
old: void bell_ring(void);
new: void bell_ring(uint32_t times);
```

```
kind: finding
what: The bell rings twice.
where: lib/ds/bell/src/bell.c
how: buck2 test //lib/ds/bell/...
```

```
kind: question
what: May the old table go?
choice: yes
choice: no
default: no
minutes: 60
undo: no

Nobody reads it since May.
```

```
kind: answer
question: 4711
choice: no
```

```
kind: handover
done: The bell rings once.
open: The test for silence.
failed: A lock in bell_ring, it stops the caller.
```

## Tests

- `talkform_read_test`: the five examples there and back, and the limits of size, choices, minutes and numbers.
- `talkform_refusal_test`: each refusal with its reason, the expected field, line and column.
- `talkform_write_test`: small buffers, and forms that must not be written.
- `talkform_fuzz`: any bytes give a refusal with a place in the text, or a message that is written with the same bytes.
