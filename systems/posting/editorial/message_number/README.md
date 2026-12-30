# message_number

Pure helper: is what a person writes about a message its number, and does it belong to the place this post was sent to? It holds no
state and knows no channel; the caller gives the place and stores the result as the remote id of the publication.

| Service | `message` | `url` | Kept as |
|---|---|---|---|
| `BOT` | digits | `https://t.me/<name>/<n>`, `https://t.me/c/<id>/<n>`, with or without a topic before `<n>` | `<chat>:<n>` |
| `FEED` | `<page>_<post>` | not read | `<page>_<post>` |
| `BUSINESS` | the short id, or `accounts/<a>/locations/<l>/localPosts/<id>` | not read | `<id>` |
| `NONE` | not read | not read | nothing |

| Answer | Meaning |
|---|---|
| `OK` | the number is in `dest`; an empty one means it is not known |
| `BAD` | no number of this service, or one that is longer than `MESSAGE_NUMBER_MAX` |
| `TWO` | `message` and `url` name two messages |
| `ELSEWHERE` | the chat, page or location is another one |
| `ASK` | the place in it cannot be compared with the one that is known (a public name against a chat id): the plain number is needed |

The short id of `BUSINESS` has letters, digits, `-` and `_` only: a dot could turn the address of a deletion into that of its folder.

`c/<id>` is the chat `-100<id>`; public names are compared without regard to case. Only the form and the place are checked: nobody can
tell here whether that message exists. Without a known chat the number is kept bare. `is_unknown` says that the place of the post is no longer known, so no number is kept.

`MESSAGE_NUMBER_MAX` is the longest number a channel answers with. `message_number_keep` takes a known number whole; one that does not fit
leaves `dest` empty and the answer is `false`.

`message_number_same` compares two kept numbers. On one channel a number without its chat, or with a public name before it, equals the
same number in any chat; on two channels only numbers that name their place can be equal.

`tests/message_number_fuzz.c` pins that what is kept has the form of its service, fits `MESSAGE_NUMBER_MAX` and names the given place.
