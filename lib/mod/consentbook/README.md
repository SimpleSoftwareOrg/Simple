# lib/mod/consentbook: `consentbook.keep`

May the use of this application be measured? One switch for each class of person, and the yes or no of each person. Every application asks in
the same way, and nobody who said no is measured. The events, the state and all readings are in [catalog](catalog/README.md); here is the module that keeps the answers.

| Part | Content |
|---|---|
| module name | `consentbook.keep`; descriptor `consentbook_module` |
| handles | `consentbook.wanted`: one `answered` or one `refused`. `rt.started`: one `switched` for each class whose switch or text changed since the last start |
| folds | `consentbook.answered`, `consentbook.refused`, `consentbook.switched` |
| selector | `consentbook.book`, the whole state, 7,340,216 bytes |
| reads | `consentbook.settings` of [consentgiven](consentgiven/README.md), and its own book |
| scratch | none |

The settings of the application are a small module of their own, `consentbook.given`. The book needs no `initial`. It fills from the front, so memory
without people in it is never written.

## Use

1. Link `consentbook_module` and `consentgiven_module` into the subsystem that draws the screens. Fill a `consentgiven_state` before the start
   and give it as `initial` of `consentbook.given`. Settings that say nothing are off. `text` is the digest of the texts in all languages; the
   [catalog](catalog/README.md) says what it is made of.
2. A module declares the reads `consentbook.settings` and `consentbook.book` and calls `consentbook_word` for each window and each page, for `USE`
   and for `TAPS`. `ask`: show the question, and send the language that was shown with the answer. `on`: measure. `off`: neither.
3. An answer comes in: `consentbook_wanted_of(signed_in, content, &event)`. **Number and class come from the sign-in**; what the content names is not
   read. False: the content is no answer, send nothing. Whoever sends a `consentbook.wanted` in another way must keep this rule himself: the
   module cannot see where a number comes from.
4. Exactly one event follows, and its `cause` is the request. From the next step on every reader of the book has the new word.
5. `consentbook_look` fills what a screen "my answers" shows. A no needs no text and no reason, so such a screen can offer it at any time.

It draws no screen, has no words for the question, makes no ticket, and knows no person without a number.

## Tests

| File | Proves |
|---|---|
| `tests/consentbook_word_test.c` | the table for both classes and sorts, a no at once, a no while the switch is off, nobody without a number |
| `tests/consentbook_text_test.c` | old and new texts, a no from an old window, no text at all, an event for each change of the text alone |
| `tests/consentbook_switch_test.c` | the legal check, unknown numbers, one event for each change and none without one |
| `tests/consentbook_answer_test.c` | nobody answers for somebody else, the reasons, the view, one yes for all languages of a version, a language that is none |
| `tests/consentbook_room_test.c` | a full book, a smaller and a larger number, 65,536 people, events out of range |
| `tests/consentbook_replay_test.c` | a restart after each request, and a replay with other settings |
| `tests/consentbook_fuzz.c` | requests and settings in any order against a second plain computation, and any bytes as events |
