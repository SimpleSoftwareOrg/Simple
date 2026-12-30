# crew.desk catalog

The subsystem catalog of the part `desk` of the system `crew` (scope 4, kinds from 16,384): what a person said to the factory and what it
answered. These events are kept for ever: a field never changes, a range only grows, a new entry comes at the end. The most
pictures (3) and the most entries of a wanted answer (20) can never grow without a new entry, because the hash of an entry contains them.

`lib/rt/evcat` wants the name of the part in front of each entry, so `chat.said` of the plan is `desk.chat_said` here. In C everything begins
with `crew_chat_`. The first 7 entries are consumed, and external but for `chat_packed`: a page concerns only the book of the talks.

| Index | Entry | Bytes | Behind it | Says |
|---|---|---|---|---|
| 0 | `desk.chat_opened` | 24 | | a person begins a talk; **its number is the talk** |
| 1 | `desk.chat_said` | 64 | up to 3 pictures of 32 | the person said something; **its number is the question** |
| 2 | `desk.chat_answer_wanted` | 32 | 1 to 20 entries of 40 | an answer is to be made from these; **its number is the step of the seat** |
| 3 | `desk.chat_answered` | 64 | | the answer |
| 4 | `desk.chat_unanswered` | 40 | | there is no answer, and why |
| 5 | `desk.chat_packed` | 88 | | older entries became a page |
| 6 | `desk.chat_closed` | 24 | | the talk is over, and why |
| 7 to 9 | `call.asked`, `call.reply`, `declare.row` | | | calls of tools, and the list of those tools |
| 10, 11 | `clock.tick`, `clock.wake` | | | time |
| 12 to 14 | `io.blob_part`, `io.blob_close`, `io.blob_stored` | | | storing a text |

## Fields

Each field with its place, type and range. "not 0" for a u64 is 1 to 2^63 - 1. Every other u64 and i64 begins at 0 and ends there too. `project`
and the digests take every value.

| Entry | Fields |
|---|---|
| `desk.chat_opened` | 0 `person` u64, not 0; 8 `item` u64; 16 `project` u32; 20 `reserved` u8[4] |
| `desk.chat_said` | 0 `talk` u64, not 0; 8 `person` u64, not 0; 16 `item` u64; 24 `words_digest` u8[32]; 56 `words_bytes` u32, 0 to 4,136; 60 `pictures` u8, 0 to 3; 61 `device` u8, 0 to 32; 62 `words_seal` u8, 0 to 255; 63 `reserved` u8 |
| `desk.chat_answer_wanted` | 0 `talk` u64, not 0; 8 `said` u64, not 0; 16 `item` u64; 24 `entries` u8, 1 to 20; 25 `attempt` u8, 1 to 32; 26 `reserved` u8[6] |
| `desk.chat_answered` | 0 `talk` u64, not 0; 8 `said` u64, not 0; 16 `run` u64, not 0; 24 `words_digest` u8[32]; 56 `words_bytes` u32, 1 to 16,424; 60 `cards` u8, 0 to 6; 61 `worst_origin` u8, 1 to 4; 62 `words_seal` u8, 0 to 255; 63 `reserved` u8 |
| `desk.chat_unanswered` | 0 `talk` u64, not 0; 8 `said` u64, not 0; 16 `run` u64; 24 `until_us` i64; 32 `reason` u8, 1 to 7; 33 `reserved` u8[7] |
| `desk.chat_packed` | 0 `talk` u64, not 0; 8 `first_entry` u64, not 0; 16 `last_entry` u64, not 0; 24 `page_digest` u8[32]; 56 `before_digest` u8[32] |
| `desk.chat_closed` | 0 `talk` u64, not 0; 8 `person` u64, not 0; 16 `why` u8, 1 to 3; 17 `reserved` u8[7] |
| each picture behind `chat_said` | 0 `digest` u8[32] |
| each entry behind `chat_answer_wanted` | 0 `words_digest` u8[32]; 32 `words_bytes` u32, 0 to 16,424; 36 `by_whom` u8, 1 to 2; 37 `words_seal` u8, 0 to 255; 38 `pictures` u8, 0 to 3; 39 `reserved` u8 |

## Meaning of the fields

- The time and the number of an event stand in its head and are not repeated. `until_us` counts like that time: microseconds since 1970.
- `talk`: the number of the `chat_opened`. `said`: the number of the `chat_said` that is answered; when several wait, the newest.
- `person`: a number, never a name or an address. A talk belongs to the person who opened it. In `chat_closed` it is that person too, whatever `why` says.
- `item`: the piece of work that the talk is about at this moment, 0: none. `project`: its number, 0: none.
- `run`: the number of the `work.seat_given` that started the run; 0 in `chat_unanswered`: no run was started.
- `attempt`: 1 for the first try to answer this question.
- `until_us`: when the account can be used again. 0 for every reason but 3, and there too when the time is not known.
- `first_entry`, `last_entry`: the numbers of the first and the last event whose words are in the page. `before_digest`: the page before it, 32 zero
  bytes for the first page. So the newest page leads to all of them.

### Words are never in an event of this part

The words, the answer with its cards, a page and a picture are stored outside. The event has the digest (SHA-256, the name of what is stored) and, for the
words and the answer, the length in bytes. Both are those of the text as it is stored. `chat_packed` has two digests, of its page and of the page before it,
and no length; a picture has a digest and no length. A question has at most 4,096 bytes and an answer at most 16,384, each with room of 40 for a seal.

**A picture alone is a message too.** Then `words_bytes` in `chat_said` is 0 and `words_digest` is 32 zero bytes. The same holds for its entry behind
`chat_answer_wanted`: `pictures` there says how many pictures that message had, and their digests stand in its `chat_said`. An answer always has words
and no picture.

`words_seal` says how the text is stored: 0 is plain; any other number is the version of the key of the person of the talk that sealed it, as in
`work.crew_asked`. It holds for the pictures of the same event too. The edge seals, no module opens anything. A page says that itself, inside.

This holds for entries 0 to 6 only. **`call.asked`, `call.reply` and `io.blob_part` are finished entries and carry what they are given, words too.**
Who writes the tools of this part has to seal the words first.

### Numbers of the choices

| Field | Numbers |
|---|---|
| `device` | 0 not known, 1 computer, 2 phone, 3 tablet; room up to 32 |
| `by_whom` | 1 the person, 2 the factory |
| `worst_origin` | 1 owner, 2 user, 3 the factory, 4 foreign, as in `work.seat_ended`. Not known is 4 |
| `reason` | 1 stopped by the person, 2 no account, 3 account empty, 4 needs a prepaid key, 5 too late, 6 fault, 7 the talk was closed |
| `why` | 1 by the person, 2 nobody said anything for a long time, 3 the person is gone |

`lib/rt/evcat` checks each range, that spare bytes are zero, and that the length fits `pictures` and `entries`. It cannot check one field against
another. A reader refuses an `until_us` with another reason than 3, a page whose `last_entry` is before its `first_entry`, and a `chat_said` or
an entry of `chat_answer_wanted` with `words_bytes` 0 that has no picture or a digest that is not all zero. It also refuses an entry of the factory
(`by_whom` 2) with a picture or without words.

## Files

`desk.lock` is the output of `python3 -I -B tools/evlock.py write systems/factory_crew/desk/catalog`; `crew_desk_lock_test` holds it to the catalog.
`crew_desk_rows_test` compares every field with a table of the plan, `crew_desk_codes_test` pins the numbers above, `crew_desk_payload_test` tries the
smallest and the largest record, each spare byte, each range at its edges, each count with a wrong length, a message with words, with
pictures and with both, and a planted sentence at every place; `crew_desk_fuzz` tries any bytes.
