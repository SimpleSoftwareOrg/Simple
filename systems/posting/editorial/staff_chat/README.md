# staff_chat

The number of the staff chat, and whether posts go out in it. Pure functions, no state.

- `staff_chat_read` takes the number of a group only: `-100` and ten digits (-1999999999999 to -1000000000001) or the shorter
  number of a basic group (-999999999999 to -1), without a leading zero. A channel has the same form as the first, so the number alone
  does not tell: the answer to the first message does (`channels/notice_send`).
  A name, a link, a sign, a space, a control character or one digit more is refused; nothing is cut or repaired.
- `staff_chat_check` compares one chat destination with the staff chat as a number, so leading zeros do not hide it. A destination that
  is no number of at most 18 digits is `STAFF_CHAT_NAMED`: it may be the same chat, and nobody can tell.
- `staff_chat_meets` asks this for every chat destination of every channel and route. `STAFF_CHAT_SAME` wins over `STAFF_CHAT_NAMED`.

Used by `notice_setup` (setting the chat), `posting_setup` (setting a destination) and `notices` (before each message).
