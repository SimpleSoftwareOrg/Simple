# text_look

Pure helper that finds places a person should look at before approving a post text. It never refuses and never changes the text. A false alarm is cheaper than silence.

Forbidden words are the business of the rules of a channel: `approve` refuses them and `show` names them. Without rules `show` says nothing about words.

## Public API (`text_look.h`)

- `text_look_find(ask, out)`: scans `ask->text` left to right. Writes up to 16 non-overlapping finds into `out->finds`: links and contacts in the order of the text, then long dashes in the order of the text, so a dash never takes the room of a link or contact. `out->counts[1..3]` holds the true totals, `out->first_dash` the first long dash, `out->looks` the step count. `out->is_broken` is set for invalid UTF-8 (no find starts at or past the broken byte).
- `text_look_say(find, text, buf)`: one English line with a quote: `a link: "..."`, `a way to contact: "..."`, `a long dash: "..."`.
- `text_look_say_dashes(out, text, buf)`: nothing for no dash, `a long dash in "..."` for one, `5 long dashes, the first in "..."` for more.
- `text_look_say_sum(out, buf)`: `look at N place(s) before you say yes`, nothing for 0.

A quote has at most 40 visible code points; a cut quote ends with `...` inside the quotation marks. Unseen signs and control bytes are left out and `"` and `\` are escaped. When an unseen sign other than a tab or line end was left out, ` (an unseen sign in it)` follows the quote.

## Rules

- **Link**: `http://` or `https://` wherever it stands, up to space, line end or unseen sign, without trailing `. , ; : ! ? )`; `www.` with another dot in the host; a dotted name followed by `/` with any ending of two or more letters; a dotted name ending in `.com`, `.org`, `.net`, `.bg`, `.eu`, `.de`, `.me`, `.link`, `.club`, `.events`, `.info`, `.io`, `.app`, `.co.uk` or `.бг`. Host names may be Latin or Cyrillic and may hold `_`; in the ending a letter of the other script ends the host. Without a path, a capitalised ending after a small letter (`today.Me`) is two sentences, not a link.
- **Contact**: mail address; `@name` of 3 to 32 ASCII letters, digits, `_` or `.` with no ASCII letter, digit or `_` before it; a phone number of 8 to 14 digits starting with `+` or `0`, or with a first group of 11 or more digits, also in brackets and with letters around it. Between groups: one `.`, `-`, `/` or long dash, or one or two blanks; a spaced dash after a first group of three or more digits. Two numbers joined by a blank or `/` are two finds. Dates, time and date ranges (`20.30-23.15`, `24.12-31.12`), prices and numbers like `0.33333333` are not numbers to call.
- **Long dash**: `U+2013`, `U+2014` or `U+2015` with something before it on the line and a word or the line end after it, except between two digits. The quote takes in the neighbouring words.

## Search bounds

One pass validates UTF-8 and stops at the first invalid byte. A failed host name, `@` run, local part of a mail or over-long digit run is not scanned again from inside it. A phone attempt ends after 14 digits. The dash quote walks at most 18 code points left and 28 right and stops at line breaks. The hostile tests hold the step count at no more than 64 per byte.
