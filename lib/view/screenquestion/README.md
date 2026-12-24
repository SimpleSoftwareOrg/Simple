# `screenquestion`: the page on which a person says yes

A pure module on top of `screenframe`: no clock, no random numbers, no files, no rights.

## The page that asks

`screenquestion_write(lines, asked, question, arena)` writes the page on which a person says *Yes*. `asked` tells the caller what to open in
`screenasks`: whether the page offers *Yes*, which part it is and of how many. `asked.why` holds the reasons; 0 is the only value with a *Yes*.

| Reason | When |
|---|---|
| `NO_RIGHT` | the caller did not say that this person may |
| `NO_PICTURE`, `NO_PROOF` | a picture cannot be shown, or nobody said there is none; its address is not `/screens/pictures/`, 32 hex digits, a plain path |
| `NO_TEXT` | a post without text |
| `NO_SIGNS` | hidden signs, or signs the page cannot show, in the text, a fact or a warning. The page names the place |
| `NO_LINE` | the page did not tell how many letters fit into a line |
| `NO_SAME_TEXT`, `NO_LAST_PART` | the lines do not give the text again; not the last part |
| `NO_BUNDLE` | the page draws with another bundle, or not sign for sign. Then the text is not shown at all |
| `NO_ROOM` | too many facts or warnings, a fact too long, or the page over the room. Then it is written once more without all of them |
| `NO_WHOLE` | the caller did not say that all is here, named something that is missing, or gave no hash of 64 digits |
| `NO_DEED` | nobody knows what *Yes* would do |
| `NO_FACT` | a fact could not be read. "Not in the calendar" is another state |

- **Who may only look is not told of a fault.** If the missing right is the only reason, the heading is "This post waits for a yes", below it stands
  "You can read it here." with the names the caller gave, and facts, pictures and the whole text are shown. With any other reason beside it the
  heading is "This post cannot be approved here", and nobody without the right is sent to Claude for it.
- Every forgotten field means no *Yes*: 0 is "failed", "unknown" or "not told" everywhere.
- *Yes* stands after the pictures and the whole text, in the part that scrolls. Below it stands only the empty list `/answers`, so a sentence
  that arrives moves nothing. Fixed at the bottom is only *Not now* or *Back*.
- The text and its hash go out in one message. *Yes* carries the number of the question and this hash.
- The ids of *Yes*, *Next* and *Not now* hold the number of the question. So a press can never land on the button of the next question.
- Nothing around the text has a weight or a height, because the renderer would end the text with "…".
- A fact has at most 21 lines at half the told width: the renderer draws 64 lines of one text and leaves out the rest.
