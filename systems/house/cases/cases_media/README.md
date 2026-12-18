# cases.media

The folding module behind the uploaded files of the case files (house system 6, `cases` slot 2; feature plan R-10, F540). It
has no handler and emits nothing. The files themselves are in `lib/drv/media`'s store; here is which files exist, to what they
belong, and what is going on at the moment.

| Selector | Bytes | Holds |
|---|---|---|
| `cases.media` | 1,540,112 | up to 8,192 files (number, owner, size, type, time, erased) and up to 28,672 part hashes with an index by hash |
| `cases.desk` | 1,552 | the number of this start, up to 16 open uploads and up to 32 permits |

## The book

A file has an owner, a number and a kind of owner, so a know-how article can own files too (F535). `cases.media_set`
adds one; erasing its case marks it erased, and so does `cases.media_removed` for one file of an article.
`cases_media_article_room` says whether an article may get one more: 20 files each, 1,024 places for all of them, open uploads included. Nothing is overwritten: a full book refuses new uploads (`cases_media_room`, also
counting the open ones).

The same content can belong to several files. `cases_media_fate(book, hash)` says what may happen to a stored part: 0 unknown,
1 used by a file that is not erased, 2 only erased files have it. The media store removes a part only for 2.

## Its text side

`cases_media_show.h` writes the `Files:` part of `get_case`: number, picture or video, size, time and who added it, newest first, 20
at most and the count of the older ones. `cases_media_case_files` counts a case's files that are not erased, for `erase_case_data`.

## The desk

`rt.started` empties it: the handler's connections are gone as well. An open upload ends when its file is recorded or when its
own opener's request to finish it is refused; another person's refused request leaves it open. A permit lasts from an allowed
`cases.media_seen` until `upload.sent`; `upload.revoked` marks it `cut`, but it keeps its place until the handler says it ended.

Both also end by themselves, so a page closed in the middle or a lost `upload.sent` holds no place until the next start: an upload one
hour after its opening, a permit after 15 minutes, longer than the handler's 10. The age is taken from the events' own times, so a
replay gives the same desk. An ended row is reused only when no empty one is left, and until then a revoke still reaches its permit.

## Tests

`cases_media_book_test` pins the sizes, the fate rules (used by two, one erased; stored again after an erase), the full book
the desk and the limits of articles. `cases_media_fuzz` compares the fate index with a plain search over random files, erases and removals.
