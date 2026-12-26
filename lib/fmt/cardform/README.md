# lib/fmt/cardform

The answer of an agent to a person: words, and at most six cards of six fixed kinds. The fields of a card are fixed too, so an
answer can never draw something of its own or do something by itself. Pure: no files, no memory of its own, no state.

- `cardform_read` reads a text into a `cardform` of the caller (about 10 KB, static memory). The texts in it keep pointing into
  the text that was read, so that must stay. A refusal says a fixed reason, the line and the column from 1 (the column counts
  bytes), and what is expected there, so that the agent can repair its answer. For a wrong size (`CARDFORM_BAD_SIZE`: empty or
  over 16,384 bytes) and a wrong argument (`CARDFORM_BAD_ARGUMENT`) no place is to blame: line and column are both 0. After a
  refusal the answer is all zeros.
- `cardform_write` puts an answer behind what the buffer holds. It reads what it wrote before it says yes, so what reading
  refuses is never written, and nothing that would read back as something else. After a no the buffer is as it was.
- `cardform_next` goes through the lines of one field of a card.

## The text

UTF-8, LF only, 1 to 16,384 bytes, a line feed at the end, no control character and no sign that shows as nothing.

1. The first line is `answer 1`.
2. Then the words, 1 to 4,096 bytes, as many lines as wanted. They neither begin nor end with a space or an empty line.
3. A line `card KIND` ends the words. Its fields follow, one a line, `WORD VALUE` with one space, in any order. At most 6 cards.

So no line of the words has `card` alone or as its first word before a space. An answer without cards is fine, one without words
is not.

| Kind | Fields (how many) |
|---|---|
| `request`: this is what we understood | `line` text (1 to 5), `ask` number (1) |
| `figure` | `name` text, `value` decimal, `unit` plain, `time`, `source` number (1 each), `point` decimal (0 to 24) |
| `list` | `title` text (1), `row` number and text (1 to 10) |
| `difference` | `before` text, `after` text (1 each), `paper` or `change` number (one of them), `same`, `minus`, `plus` raw (together 1 to 40) |
| `mockup` | `paper` number, `variant` small, `page` small (1 each) |
| `question` | one `ask` number and nothing else, or 2 to 4 `answer` plain |

| Value | Form |
|---|---|
| number | 1 to 9223372036854775807, no zero in front |
| small | 1 to 9999, no zero in front |
| decimal | an optional `-`, 1 to 15 digits without a needless zero in front, an optional dot with 1 to 6 digits; kept as text |
| time | `2026-12-23T23:00Z`, UTC; the length of the month is not judged |
| text | 1 to 256 bytes, no space at either end, or `quote NUMBER` in its place |
| plain | the same, but never a quote: an answer is sent as the person's own words |
| raw | as text, but it may begin or end with spaces, and it may be empty; then the word stands alone |

## Two rules

- **R17: words of strangers are never in a card.** A card names them by number, `quote 4711`, and the program that shows the
  card puts the words there. A text whose first word is `quote`, in small or capital letters, claims to be a quote: then it is
  exactly `quote`, one space and a number, or it is refused. `quotes are due` and `quote_count` are usual words.
- **R16: no card can act.** There is no field for an action, an address or the description of a page. What can be pressed is an
  ask that exists, by its number. A kind or a word that is not in the table is refused, never skipped.

## Example

```
answer 1
212 guests came last night, fewer than the week before.

Two pieces of work are open for the door.
card request
line The door makes a sound when a ticket is refused.
line quote 4711
ask 812
card figure
name Guests at the door
value 212
unit guests
time 2026-12-23T23:00Z
source 90
point 240
point 231.5
point 212
card list
title Open pieces of work
row 55 The door makes a sound
row 56 quote 4712
card difference
before Version 3
after Version 4
paper 91
same   if (ticket.used)
minus     return true;
plus     return false;
same
card mockup
paper 92
variant 2
page 1
card question
answer Yes, both doors
answer No
```

## Limits

- A line of a difference that begins with the word quote and a sign, such as `same quote = 5;`, is refused; with a space in
  front it is read.
- It cannot see that a text repeats the words of a stranger; it only keeps a named quote without words.
- Whether a number exists, and whether the ask goes to this person, the caller checks.
- An address inside a text is drawn as text; nobody may make a link of it.

## Tests

| Test | Covers |
|---|---|
| `cardform_kind_test` | the example above there and back, R16, R17, and what writing refuses |
| `cardform_refusal_test` | the refusals with line, column and what is expected; the forms of the values |
| `cardform_limit_test` | each limit and one more, with the refusal of what is too long or too many |
| `cardform_fuzz` | any bytes give a refusal, with a place unless the size is wrong, or an answer that writes back equal; a changed answer is refused or reads back the same |
