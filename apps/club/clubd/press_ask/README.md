# press_ask

In-memory store and posting-approval checks for presses that ask a question before writing `press.asked`.
Currently handles `posting.approve` only; `posting.schedule` and `notifications.mark_done` stay refused by `press`.
No page draws the button for it yet and no switch turns it on by itself.

## The desk: whose memory it is

Everything a question needs lies in one `press_ask_desk` (`press_ask_desk.h`, about 414 KB). The program that holds the press hands it in;
this package allocates nothing and `src/press_ask.c` has no memory of its own.

| Part of the desk | Content is valid |
|---|---|
| `book` (the open questions), `mono`, `random` | from `press_ask_desk_ports` until the next `press_ask_desk_clear` |
| `sheet`, `view_room`, `pending` | during one `press_ask_desk_tap` only |

One desk serves one press, one call at a time. Two desks never see each other's questions.
The calls without `_desk` below are the same ones on a desk in `src/press_ask_held.c` (target `:held`, for the test only).
The program uses the desk in `clubd_press_desk`, see `../press/README.md`.

- `press_ask_reset()` clears the open questions, ports and scratch storage. `clubd_press_desk_told` does the same for its desk on start and restart, so no question survives a restart.
- `press_ask_ports(mono, random)` stores the injected monotonic clock and random source (from `world->mono` and `world->random`). Tests may swap either port directly.
- `press_ask_open_one(opened)` is the only place that draws the number of a question, for a post and for a form (`press_form`). It draws 16 random
  bytes, writes their hex form and says whether it worked. It says no, and hands back nothing, when drawing fails or when the bytes are those of the
  draw before, whoever asked for that one: the questions of a post and of a form stand in two books that do not see each other.
- `press_ask_tap(host, press, result)` reads the venue owners/people and posting states now, checks visibility (active owner and `POSTING_ROLE_READER`), reads the post once through `posting_view_question_of` (the door of `editorial.posting_view`; its sheet is the one of `posting show`), runs the checks below, takes a number from `press_ask_open_one`, writes the `ask` JSON with `lib/fmt/jw`, and opens the question in `screenasks`. Nothing is written to the event log.
- `press_ask_yes(press, result)` calls `screenasks_yes` with the request's person and `mono` time, returning the held action, arguments and `shown` hash only on `SCREENASKS_DONE`.
- `press_ask_no(press)` calls `screenasks_no` with the request's person and `mono` time.

The sheet, the post text and the hash of one question come from that one read. The stored `arguments` hold `{"post_id":"<32 hex>","content_hash":"<64 hex>"}` (128 bytes) built from the sheet's hash, never from `press->seen`. `posting_approve` checks the hash again.

## Checks at a tap, in this order

The first that fails answers; nothing is written.

| Needed | Words when it is not so |
|---|---|
| the person may see it and the post exists | This post is not here. |
| the sheet says it can be approved | This post cannot be approved as it is now. Load the page again. When the sheet says that it is online: An earlier text of this post is online, or may still be. Look at the post. |
| no channel refused it before (`face_posts_refused`) | A channel refused this post before. Look at it with Claude first. |
| the sheet was read whole (unread day and prices aside) | This post could not be read whole here. Look at it with Claude. |
| the channel is not worked by hand and marked for the test bot at once | This channel is worked by hand and still marked for the TEST bot. Settle that with Claude first. |
| the text is at most 8,192 bytes | This post is longer than the page shows whole. |
| no `unseen:` row, and cleaning changes neither the text nor any row that is not left out | This post holds signs nobody can see. Look at it with Claude first. |
| no `choose:` row | There are two texts for this post. Choose one with Claude first. |
| a post that is online changes with this yes, and no other row about it is there | An earlier text of this post is online, or may still be. Look at the post. |
| the format of every picture is known | Look at the picture with Claude first. |
| no row names a step the question does not offer (see "No other step") | Something about this post has to be settled first. Look at the post. |
| the hash is 64 signs and equals `seen` | This page was drawn from an older text. Load it again. |
| the answer fits | This post is longer than the page shows whole. |

The writer is a second wall: when cleaning changed a piece of a line, nothing is opened and the words are those of the hidden signs.

## The question

`{"outcome":"ask","number":...,"title":"Approve this post for Tg main with the REAL bot?","lines":[...],"text":{"title":"The whole text of the post","words":"..."},"more":[...],"yes":"Approve for Tg main with the REAL bot","no":"Not now","wait_ms":1500}`

Title and button name the channel and the bot: `with the TEST bot`, `with the REAL bot`, or for a channel that is not posted through its API
`, to be put up by hand?` and `, by hand`; how the channel is posted is asked first, before the bot. They never say "test channel" or "real
channel": Simple knows the bot and the place, not who reads there. A test bot can stand in a public channel, a real bot in a private one.

`lines` holds what stands before the text, `more` what stands after it. Neither holds a byte of the text. A post without a text has no field `text`, and the first row of `more` is `Text: none`.

`lines`, in order:

1. `Channel:`, `Event:`, `After your yes:`, `Online now:` (rows `channel_name:`, `title:`, `after approve:`, `online:`). `online:` speaks of "the text
   below", so it stands above the text.
2. `Goes to: NAME, ROW (mark XXXX)` (row `place:`); `Bot: none, a person posts it by hand` when the channel is not posted through its API, else `Bot: the TEST bot` or `Bot: the REAL bot`; and, when the place is known, a `Destination:` line that compares it with every post of the channel that has a remembered place (every post approved before, this one too).

`more`: every other row of the sheet, in the sheet's order, up to `text:`. Labels: `Button`, `Starts`, `Ends`, `Event date`, `Language`, `Version`, `State`, `Needs`, `Proposed`, `Picture`; a row without a label is shown as it is, but a row this package does not know opens no question. A picture is `Picture: NAME (mark XXXX)`, and a post without one says `Picture: none`.

### No other step

The question offers yes and "Not now", so no sentence in it may name another step (`src/press_ask_steps.c`). Posting writes its rows for Claude too, and
some name a tool. A post a yes would act on must still get its question, so the step is cut and what is so stays:

- Rows with facts (names, times, button, pictures, `week:`) stand as they are. They hold names of events, so they are never searched for step words.
- `PRESS_ASK_CUTS` holds the exact sentences that name a step, each with its row. They are left out, or "refuse this one" becomes "do not approve this one".
- `PRESS_ASK_SAID` holds the starts of the rows with posting's own sentences that may be shown. What is left of such a row must hold none of the step
  words, as whole words: "withdrawn" and "refused" say what was, "withdraw" and "refuse" say what to do.
- Everything else opens no question, a new row of posting too.

What stays closed on purpose, although posting would take the approval:

| Row | Why |
|---|---|
| `refused:` | a channel refused this post; a person has to look at that first |
| `online:` about a post that stays as it is | the yes changes nothing there |
| `online:` about a post that was withdrawn and is still there | posting would take a new text, but that takes the withdrawal back; a person settles it with Claude |
| `picture: the format of a picture could not be judged` | somebody has to open the picture first |

`tests/page_press_ask_rows_test.c` holds one row of every kind that posting's walks wrote on a sheet with a yes that acts. "It still has to be
scheduled" stays: it says what the yes does not do.

### What the page has to do

Show `text.words` in a box of its own under `text.title`. Never join it with rows. Keep its line breaks. Speak it as a named group. A page that does not know the field `text` must not offer Yes.

A mark is the first two bytes, in hex, of the SHA-256 of a picture's address, or of the destination. Addresses and chat numbers are not shown.

## What the hash covers and where it shows

| Changed value | Line that changes |
|---|---|
| text | the text |
| button address | `Button` |
| picture name, order, address | `Picture` |
| event title | `Event` |
| start, end, time zone | `Starts`, `Ends`, `Event date` |
| channel name | `Channel` |
| destination | `Goes to` mark, `Destination` |
| test or live bot | `Bot` |
| channel switched off | `After your yes` |
| planned day | `Proposed` |

An approval that ended because the button changed leaves the post stale: no question opens until it is edited.

## Rows left out

| Row | Why |
|---|---|
| `post:`, `event:`, `channel:`, `text_blob:`, `written:` | numbers, no words for a person |
| `content_hash:` | the hash itself |
| `do:` | says to approve |
| `images:` with names | each picture has its own row (`images: none` is shown) |
| `publications:`, `publications: `, `pub `, `more_publications=` | earlier sendings; posting's README lists them as free to differ |
| `cut: none` | nothing was cut |

## Loop bounds

No allocation. The sheet is at most `POSTING_VIEW_SHOW_MAX` bytes.

- Each of the 3 fixed rows is one pass over the sheet; all other rows are one more pass. A row is compared with at most 13 left-out starts, 3 fixed rows and 13 labels.
- `press_ask_count_places`: one pass over `POSTING_CONTENT_POSTS_CAP` posts.
- `press_ask_clean_text`: one forward pass over its input; `place` advances by at least 1 byte on every step and stops at the input's end or at `capacity`.
- `press_ask_is_owner`: scans at most `PEOPLE_OWNERS_MAX` entries.
- `screenasks` operations: single passes bounded by `SCREENASKS_OPEN_MAX` (64) and `SCREENASKS_NUMBER_BYTES` (16).

Tests live in `apps/club/clubd/tests/page_press_ask_*`.
