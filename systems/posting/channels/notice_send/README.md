# channels.notice_send

Sends the messages about open alerts to the staff chat, one plain Telegram message each. It never writes to a channel, never edits and
never deletes. What the message says and when it goes is decided in `editorial/notices`, also
that the first one after switching on is harmless.

## The way of one message

1. `editorial.notice_wanted` is kept (text, number, time) and wakes the clock of `channels`: a module may not call out directly on a
   record of another subsystem.
2. At the next tick: `outcall.want` with service 6, operation 16 and **one attempt**, or at once `channels.notice_ended` (not sent, off).
3. At `outcall.go` everything is checked again: on, the same chat, the same number, not older than 300 s. Then one
   `POST /bot<TELEGRAM_STAFF_BOT_TOKEN>/sendMessage` with `chat_id` as a number and `text`, no format, no link preview. The bot has a
   key of its own.
4. The answer becomes a result (below); `outcall.done` becomes `channels.notice_ended`.

## What an answer means

| Answer | Result | Why |
| --- | --- | --- |
| 200, `ok` true, a message number, the chat we asked for, a `group` or `supergroup` without a public name | arrived | - |
| 200 with our chat, but another type, no type or a public name | unsure | not a private group |
| 200 with another chat or none | unsure | other chat |
| 200 without a message number, or not readable | unsure | unreadable |
| 3xx, whatever it says | unsure | unreadable; it is not followed |
| 4xx with `ok` false and `migrate_to_chat_id` | not sent | moved; the new number is in the record |
| 4xx with `ok` false, else | not sent | 401, 404 key; 400, 403 chat; 429 too many; else refused |
| 4xx without `ok` false | unsure | unreadable: something in between may have answered |
| 5xx, no answer, cut off, restart | unsure | no answer |
| never left the machine | not sent | no key, not reached, busy |

Unsure is never sent again. A moved group is not followed either: the owner sets the new number.

## When it switches itself off

`channels.notice_ended` carries `stopped`. This module, `notices` and the alert `staff_bot` all go by that one byte.

- The first message ended in any way but arrived. A lost answer counts: a person switches on again. A key store that is locked or gives no
  answer does not count: the message waits.
- Any later message was answered from another chat, from a chat that is no private group, or with a new number, or the server gave no
  key: there is none, or it is the key of a bot that posts (`lib/drv/secrets` withholds it then).
- Not when the owner switched off or changed the chat meanwhile: then nothing is left to stop.

## Text

At most 1,200 bytes of UTF-8, else nothing is sent; a text is never cut here. Control characters other than the line break become a
space. Braces in a title cannot name a key (`cred_put_literal`).

## Tests

`notice_send_answer_test` is the table above. `notice_send_request_test`: the request, the text, wrong chats, late, changed or foreign
calls, one question per message over a restart.
`notice_send_stop_test`: which end switches off, for the first and for a later message. `notice_send_fuzz`: any answer and any text. The whole way is in
`systems/posting/system/tests/posting_notice_send_system_test.c`.
