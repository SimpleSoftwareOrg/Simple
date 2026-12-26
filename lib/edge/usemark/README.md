# lib/edge/usemark

"Five people used it today", without knowing who. From a person's number this package makes a **mark** for one day, and a small sealed
**ticket** that tells the page what may be measured. The page hands the ticket on; it cannot change it. Pure: the key comes in, nothing is kept.

| Call | What it does |
|---|---|
| `usemark_ticket(key, wish, text)` | makes a ticket of 80 signs, only when the word for this person is `on` |
| `usemark_open(key, text, fields)` | checks a ticket and gives its fields |
| `usemark_switch_of(settings, person_class)` | the word of a class from the settings, and why it is `off` |

After every refusal `text` or `fields` is all zero. Pointers are never `NULL`. `text` has no zero byte at its end.

| Answer | When |
|---|---|
| `USEMARK_NOT_ON` | the word is not `on` |
| `USEMARK_NO_KEY` | the key is all zeros: none was made yet. Anybody could seal with such a key |
| `USEMARK_BAD_FIELD` | person 0, or an unknown class or sort; in a sealed ticket also another version, or taps with a mark |
| `USEMARK_BAD_SHAPE` | not exactly 80 signs of `0` to `9` and `a` to `f`; capital letters are refused, so a ticket has one spelling |
| `USEMARK_BAD_SEAL` | something was changed, or it is the key of another day or application |

## The ticket

40 bytes, sent as 80 hexadecimal digits. Numbers have the smallest byte first.

| Place | Bytes | Field |
|---:|---:|---|
| 0 | 1 | version, 1 |
| 1 | 1 | class of the person: 1 staff, 2 guest |
| 2 | 1 | role, a number of the application |
| 3 | 1 | sort: 1 use, 2 taps |
| 4 | 4 | application |
| 8 | 4 | day, counted from 1 January 1970, UTC |
| 12 | 8 | mark; zeros for taps |
| 20 | 4 | build |
| 24 | 16 | seal: the first 16 bytes of HMAC-SHA256 over the 24 bytes before it, with the key of the day |

Use and taps have a ticket each. The one for taps has no mark, so the two records have no number of the person in common.

## The mark

The first 8 bytes of HMAC-SHA256, with the key of the day, over 17 bytes: the word `mark`, class (1 byte), application, day and number of the
person (4 bytes each). Class is in it because staff number 7 is not guest number 7.

- **R12** Nobody can follow a mark over two days or over two applications. Each day has a new random key; day and application are in the sum as
  well, so the marks differ even when a key stays by mistake.
- **After a restart one person counts twice that day.** The key lives in memory only. A restart makes a new one, and with it new marks.
- Whoever holds the key can try all numbers of persons and so find whose mark it is. This ends when the key is thrown away.

## The word

`off` 0, `ask` 1, `on` 2: the same numbers as in `lib/mod/consentbook`, also for class and sort. `usemark_ticket` wants the word **for this
person**, the switch together with the stored answer; `consentbook` gives it. `usemark_switch_of` knows only the settings, one line for each class,
and no answers. Its word is not enough for a ticket.

| Settings | Word | `why` |
|---|---|---|
| a line of zeros, that is no line | `off` | `USEMARK_AS_SET` |
| unknown class | `off` | `USEMARK_UNKNOWN_CLASS` |
| unknown word | `off` | `USEMARK_UNKNOWN_WORD` |
| `ask` or `on` for guests without day and reference of the legal check | `off` | `USEMARK_NO_LEGAL_CHECK` |

Usual settings: staff `on`, guests `off`. The day must be 1 to 2932896 (the end of the year 9999); the reference is a digest of 32 bytes, zeros are none.

## What the caller must do

- Compare day, application and sort of an opened ticket with what is expected. The package has no clock.
- Know that a ticket is good as long as its key is kept, for everybody who has it. A person's no stops new tickets, not one that was
  given before; so the page must be told.
- Make, keep and throw away the key. The key and the number of a person never go into a log or to the page.

## Tests

`usemark_mark_test` (R12), `usemark_ticket_test`, `usemark_open_test` (R14, each bit turned round), `usemark_switch_test`, `usemark_pinned_test`
(two vectors of RFC 4231; mark and tickets computed with a second program, not with this code), and `usemark_fuzz` for the reader of tickets.
