# named_nights

Reads and judges the list of up to 8 calendar nights (`events`) a hand-written post names, and refuses a list whose
first off night is removed, over, unknown, without a seat in the posting event book, or hidden. A post about one event
of its own takes no list, a text blob carries no list, and a full book refuses only when at least one night is named, and says what helps:
write the post without `events`, or wait until the week and the named nights of a watched post are over. A place is not free as soon as a post is
online, because `week_watch` counts it until then. Withdrawing is named only for a post that is not out: it takes an online message down.
When the post lost its list because another one needed the room, and one of its nights was not over then or a night of the past changed since
(`POSTING_BOOK_NAMES_UNKNOWN`), an edit without `events` is refused until a new list or an empty one is given. When all were over
(`POSTING_BOOK_NAMES_OVER`), the edit is taken. A night without a seat is called one that has no room here, not one that is gone.
`named_nights_refused` also marks whether the list differs from both the content and week watch books.

## Bounds

Reading checks at most 8 ids of 32 lowercase hex digits each; the duplicate check compares each id with at most the
earlier 7 ids (28 comparisons). Refusal checks at most 8 named nights: each asks the 128-row event book once, the
512-row event time table for a row and the up-to-1024 gone ids, and the week watch state scans at most 32 posts for a
post and the full check visits 32 posts. The book room check scans at most 32 rows in each of the two books, and the
same-list check compares at most 8 ids in each. No search restarts from earlier input.

`named_nights_test` covers reading, limits, reasons, the full books, `is_new`, and the blob words; `named_nights_fuzz`
checks the invariants of every successful read.
