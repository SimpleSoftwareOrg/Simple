# editorial.notice_setup

Handles the kind `notices` of `posting_rule_set`, for active owners only. It has no state.

- `{"kind":"notices"}` shows: on or off, the last four digits of the chat, the times, what is missing (time zone, approver), the last
  message and how it ended, why the messages switched themselves off and the new number of a moved group, whether the first message
  is still to come, and the text the next message about alerts would have now.
- `daily`, `quiet_from`, `quiet_to` (`HH:MM`, each one alone is fine) set the times with `editorial.notices_set`. `daily`
  must not lie in the quiet hours. Unchanged times write no setting.
- `chat` is the number of a private group as text (`staff_chat_read`): no name, no link,
  nothing is cut. An empty text takes it away, only while the messages are off. A chat in which posts go out is refused, and so is
  every chat while a channel destination is written as a name.
- `enabled` true needs a chat, a time zone and an approver. Simple cannot see who is in the chat; the answer says so.
  Switching on, and every other chat, first sends one message without any content (`notices`).
- Every other argument is refused.
- `channels.switch_asked`: `switch_look` says what would go out by itself on that channel. Nothing, or the code of the list fits: one
  `editorial.switch_agreed`. Otherwise one `call.reply` with the list and its code. When the states or the time cannot be read, the
  call is refused and nothing agrees. This handler stands here because `editorial` has no place for another module (20) and this one
  reads the same states.
- Each call of an owner or a refused person writes one `editorial.setup_audited` (setting kind 18) and one `call.reply`.
