# editorial.posting_sheets

The rows that the posts pages of the club show: the list of what waits, and one post. Values only: no state, no events, nothing sent.
`posting_view_visit_waiting` and `posting_view_visit_show` gather the same rows that Claude gets; this package writes fewer cells of them.

| Function | What it writes |
| --- | --- |
| `posting_sheets_fill_waiting` | the chosen rows of the waiting list, and how many follow |
| `posting_sheets_fill_planned` | the chosen rows of the posts that go out by themselves, and how many follow |
| `posting_sheets_fill_not_sent` | the chosen rows of the posts that were not sent, each with why and the way out, and how many follow |
| `posting_sheets_title_of` | nothing: gives the title of one post by its number, for the head of a page |
| `posting_sheets_fill_post` | one post with its labelled facts and times, its pictures, places, notes, and a sentence for each thing that could not be read |

## What is left out, and why

- The address of a place: in a private chat it holds the whole number of the chat. Where a post goes and who wrote it: a number of a person or a part
  of one. Notes may name the last four digits of a chat, as Claude does.
- Whether a post may be approved, what happens then, the number of the text, and the kind of the next step: nobody decides on these pages. The next step
  stands there in the words that Claude reads.
- What a service answered. The viewer of the page tells whether a sending, or a sending of a post, was refused with words (`is_refused`). The reason of
  that post, its state in detail, its place and the notes that repeat the reason then say "Refused by the channel. Ask Claude what the channel answered."
  (`posting_sheets_hide_row`, `posting_sheets_hide_post`). The record decides, never a comparison of words. Without a refusal our own reasons stand.
- In a note, every sentence from the first one on that names a step the asker may not take. The next step says how to get the right.
- Behind that stands a second net for every cell with words (`posting_sheets_told`): nine digits, also with blanks or signs between them, an "@" after
  another sign, or a word of 24 signs. Our own numbers of 32 hexadecimal signs, our dates ("2027-01-16 08:00") and plain web addresses pass. The text of
  a post itself is never touched.
- One exception to that net: on the page of a post for which `show` names finds (before a yes), the notes `text_look_NN` name the links, contacts and long dashes of the
  text as `show` does (`approval_look_line`). Only `posting_sheets_put_look` writes them, from the text of the revision on the page and nothing
  else, and not when the text is not shown whole. The render behind the page writes none of the look lines of `show`
  (`approval_words_show_apart`), so each find stands there once. They have nothing to press. Every other note stays behind the net.
- The address of a picture; its name is there.
- A state in one word of the program, as "draft" or "failed": the state stands above it in words (`posting_sheets_says`).
- A note that says again what stands above it: that a post has no event, its date, and a refusal that the state already tells.
- The note `content_hash`, which says that a post has no number of its text.
- `unread` is no number here. Each bit is a sentence in the list `unread`; a bit that this package does not know has a sentence too.

`facts` and `times` say again what stands in the cells of the post, each with its label, and only when there is something to say. What a place says
beside its state is a fact too, with the name of the channel, unless the post says the same. A page draws these two lists,
so no label stands there without words.

## What is so, and what is not known

A page is believed. So the state on it comes from the book of the publications (`posting_sheets_note_state`), not only from the columns that Claude reads.
The rules stand in `../shown_state`. A post that is held back says why under "Why it waits", in the words of `held_words`:

- **In the air.** A post whose call is out is "Being sent", also when its channel was stopped or switched off meanwhile: the page says that the channel has not
  answered yet and that it is not known whether the post is online. It says neither stopped nor by hand.
- **A lost answer** is "Not sure", with a warning that names what is not known: the post, its new text, or its deletion. The step is to look and tell Claude.
- **Taken back, but still online.** A withdrawn or rejected post whose message is still there and which nothing will delete by itself has a state of its own
  and appears in the waiting list through the same paging and "Show more" cursor (`POSTING_PAGE_ROW_LEFT`, ordered after `not_sure`/`needs_help` and before
  normal waiting rows; bounded by `POSTING_CONTENT_POSTS_CAP`). While the deletion runs, its page says that the message is still there. When a new text is
  written or approved while an older withdrawn message must still be deleted by a person (`posting_sheets_unwanted_online`), the row and the post's page show
  the `still_online` warning sentence from `posting_columns_state_long(POSTING_COLUMNS_STATE_STILL_ONLINE)` until the old message is gone or reported gone.
- **A pause that the channel asked for** is no stop: the post goes out after it, and the page says until when.
- **A refused correction** leaves the old text online, and the page says so.
- **Waits for the others of its week**: the page names the latest time, at which it goes out without them.

`posting_claims_test` (`systems/posting/system`) and `page_posts_truth_test` (`apps/club/clubd`) play stories against the real modules and compare each sentence with what then
happens. Both take the sentences from `tests/claims_words.c`: whoever changes a sentence changes it there.

## What a person reads

These cells and lists hold sentences for people. Claude has none of them, and none is a copy of a Claude cell.

| Where | What it says |
| --- | --- |
| `heading` | The name of the event. Without an event, or when the event has no name here, the first line of the text, cut at a word (90 bytes) |
| `title_short` | On list rows: `heading` shortened to at most 60 letters at a whole word boundary with `…`, matching `calendar_view_shorten` |
| `state_bad`, `state_asks`, `state_calm` | Exactly one filled per state: `error` (`not_sure`, `not_sent`, `stopped`, `too_late`, `needs_help`, `still_online`), `warning` (`needs_a_yes`, `by_hand`, `no_address`, `needs_a_new_yes`, `no_text`, `too_long`, `no_key`), or `quiet` (the rest). Carries `posting_columns_state_word` as `id` and `posting_columns_state_short` as `text` |
| `channels` | On list rows, filled only when the list shows more than one distinct channel name (bounded by `chosen_count` and at most five `left` rows) |
| `about` | Below it: the first words of the text when they are not the name; or "Without an event"; or what is wrong with the event |
| `where` | The service and the channel: "Telegram, Tg main". A service without a name here is left out |
| `reasons` | What is missing, in the list of what waits, unless it only says the state again |
| `way`, the fact `step` | What to tell Claude, with the title and the channel of this post |
| `hints` | What Claude does then |
| `unread`, row `signs` | Only when the text holds a sign outside the letters of the page: this device may not draw it |

- The sentence for a yes stands only at a post that needs one and can get it. The one for a post that was not sent stands when `failed_words_way_of` knows
  the way: the usual one, or an old message that is still online. Any other step keeps the words of Claude.
- In these sentences (`posting_sheets_call`) an event stands with its name. A post without one is called by its first words in apostrophes, at most 40
  signs, cut at a word, without a full stop. The day is added only when it tells two apart: another event of the same name, or another post without an event
  on the same channel that begins the same, in any state. Two posts for one event on one channel are not told apart; Claude asks.
- A quotation mark within a title or a channel becomes an apostrophe or goes away, so it cannot end the sentence. A name of such marks alone gives way
  to the day: "Send the post of Fri 15 Jan on Main after all."
- Sentences of Claude begin with a capital letter here (`posting_sheets_put_sentence`), up to 400 bytes. Nothing else in them changes.
- The note `not_sent` stays away when it only says the reason again, with or without "not sent: " before it.
- The notes `look_first` and `settle_first` stand above the next step, in words of this page: those of Claude name tools and a number.
- A planned post that will not go out as things stand says so: "Does not go out: Main is switched off." The time then stands as "Planned for". The answer
  comes from `goes_out`; a post that a person has to post and one that goes out later after a pause say that instead (`posting_sheets_held.c`).
- Every day and every time on the page follows the clock of the page (`base_offset_s` of the viewer), also when the rules of posting name no time zone.
  The day by which a post is called is the night it belongs to, as in the list: until 07:00 the one before. A day beside a time is the one of the calendar.
  The time of a post that is planned, or that is over, stands there as a time; only a proposed one keeps the words of Claude.
- Whoever may not do the next step reads which right is missing and how to ask for it (`posting_sheets_rights.c`).
- The calendar cuts a name at 56 bytes and does not say so. A name that fills them all counts as cut: it ends at its last whole word with "…". A
  name that happens to be exactly that long loses its last word here.
- The letters of the page are those of the fonts in the renderer (Latin, Greek, Cyrillic, common signs). A sign that is missing in `WHERE_LETTERS` only brings the
  sentence; whoever changes the fonts looks at that table.
- A post that has neither a reason nor a next step says "Ask Claude what to do with this post."; only a post that is planned with its time, is being sent,
  is online or was taken back says nothing (`posting_sheets_or_ask`).

A cell that is on a page holds the same as the cell of the same name in `posting_columns`, but for the capital letter; the tests compare every one and name the ones left out, so a new
column of Claude turns them red until somebody decides about it.
