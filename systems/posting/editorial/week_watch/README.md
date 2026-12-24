# week_watch

A hand-written post names no event, so nothing about an event can end its approval. This library keeps, for each such
post, the public events its week held when its text was written, and says what differs now.

- The week is seven local days from the post's start.
- The mark is taken from a new text only; approval and an unchanged edit keep it.
- A row is measured from what people read when the post is online, else from the text as written.
- An event that is hidden now is never named. An event pushed out of the 64 places is "not watched", never "removed".
- An event that has begun by both its old and its new time gives nothing.
- It never holds a post back and never changes one.

The rows are raised by `posting_alerts`, the words are written by `posting_facts`, and the chat is told of the changes of
the post's own brand by `notices`.
