# editorial.notices

Decides which open alerts a message tells and when it goes. It writes `editorial.notice_wanted` with the finished text;
`channels/notice_send` sends that text to the staff chat and answers with `channels.notice_ended`. It is off by default. Only an
owner can switch it on (`notice_setup`).

## Which alerts

Exactly the rows the tool `alerts` shows. `notices_is_shown` asks the same functions of `posting_facts` and `posting_alerts`, so
an alert the tool hides, such as one of an event that is over, is neither told nor counted. The one difference: `desk_job` is
in the count but never told.

| When | Alerts |
| --- | --- |
| At once | stopped channel, failed key renewal, desk stop, refused after publishing, post that needs a person |
| At once | lost answer, missed or failed post, waiting post with an unclear result, vanished or never seen post while its event is ahead |
| At once if the deadline is near, else daily | draft, waiting post, manual pack (start of the event), lost approval (planned time) |
| Daily | incomplete week batch, a channel whose posts could not be looked at, a waiting post of a stopped channel, every kind this module does not know |
| Daily | posts not sent because the channel was switched off, and every alert whose event has begun: nothing is left to do |
| Never | desk job |

A deadline is near when it is ahead and before the next daily message plus 6 hours. An alert that closed and opened again within
6 hours after it was told waits for the daily message.

## When

- 120 s after the first new alert, so a storm is one message and what settles itself is not told.
- 900 s between two messages. At most 8 messages at once a day, then the daily one takes the rest.
- One daily message at `daily_min`, only when something is new, at least 12 hours after the last one.
- Quiet hours hold back everything, also over midnight. Equal times mean no quiet hours.
- Nothing without a time zone, without an approver or without a known time.
- Nothing without a valid staff chat, and nothing while that chat is a destination of a channel or a destination is written as a
  name, which cannot be compared (`staff_chat`). The settings refuse both; this is the second lock.
- One message at a time: nothing goes for 900 s after a message whose end is not known.
- The first message about alerts after switching on takes every open alert that is not told yet.

## The first message

After switching on, and after every change of the chat, one message goes out that says nothing about the club: `Simple will write
here from now on. If this is not your staff group, switch it off.` It keeps the quiet hours, needs no open alert and goes once.
Only when it arrived in a private group do the messages about alerts begin. With any other end but a key store that is locked or gives no
answer (`stopped` in `channels.notice_ended`) the messages are off, the alert `staff_bot` is open, and a person switches on again. Another chat has
been told nothing, so the book is empty for it.

## What was told

An alert is told when kind, subject, opening time and reason are in the book. A new reason is a new cause.
`editorial.notices_told` replaces the whole book in the same step as the message: new rows, rows still open, then closed rows
younger than 6 hours. There are 512 rows, as many as open alerts, so no open row is ever dropped. A restart tells nothing twice.

## How a message ended

| Result | What follows |
| --- | --- |
| Arrived | the alerts stay told |
| Not sent | nobody read it: its alerts are new again, and so is its place as daily or first message. The next try is 3,600 s later, at most 8 tries a day. A new setting ends the wait |
| Unsure, or no end after 900 s | the alerts stay told and are **not** sent again. The next daily message says `An earlier message (alerts: N) may not have arrived.`; this line alone makes a daily message due, never one at another time |

So a lost answer costs at most one line a day and never a second message at night. An end with the number of an older message
changes nothing.

## Waking

While on, the module asks for the clock 120 s after an event that can raise an alert, and otherwise for its next moment, at most
3,600 s ahead. While off it asks for nothing.

## The words

- One line per cause: channel, title, date, what happened, `Next:` and one step. At most 5 lines, then
  `And N more: ask for alerts.`; the end is always `Open in all: N.`. A text has at most 1,200 bytes.
- Alerts with the same kind, words, step and channel are one line with a count. Waiting drafts are one line over all
  channels. Posts not sent because their channel was switched off are one line for each channel, with the words of the tool, and
  count as one alert; each of them is in the book, so the line comes again only when another post joins. Posts that
  wait because their channel is stopped are counted in the line of that channel.
- The step is the text `alerts` renders for the same alert, so the chat never gives advice the tool does not give. A
  kind that has only an action name there gets one sentence with that name.
- For a post whose result is unclear the step says first: do nothing else with this post, look whether it is online, then
  settle it.
- The title is there only while the event is published or over. It is cut at 40 characters; control characters, line breaks
  and invisible characters become one space, an emoji stays whole. Other events have only their date.
- No text of a post, no id, no address and no words of a platform are in a message. A reason of `alerts` ends at its first field
  (`name=value`), so a number of a message that stands there never comes into the chat. Where a step of `alerts` names a number
  that was typed by hand, the chat says "the message that Simple knows". How often Simple looked at a waiting post is left out.

## Tests

`notice_words_step_test` compares the step with the rendered `alerts` row for every kind and reason.
`notices_shown_test` compares the choice and the count with the rows of `alerts`, for every kind, with the event ahead, begun
and over.
`notice_words_typed_test` goes over every kind and reason with a number typed by hand, and over the alerts of a look.
`notice_words_line_test` covers titles, grouping, counts and the length limit. `notices_choose_test` goes over every kind,
`notices_first_test` over the first message, `notices_send_test` over storms, limits and a restart, `notices_end_test` over every
end of a message, `notices_time_test` over quiet hours and both clock changes.

## When the key of the staff bot comes back

A message without a key ends as not sent and switches the messages off. If that was the only reason, `channels.store_seen` with the key there
again, or with a newer version of it, switches them on with the same settings (`editorial.notices_set`, person 0: nobody did it), and the
first message goes out again. A person who says `enabled`, true or false, or names another group ends the waiting; a change of the times
alone does not. An event that changes nothing while the messages wait is that person's off. Another reason stays off.

A store that is locked or gives no answer switches nothing off: the message, the first one too, goes when the store is open again.
