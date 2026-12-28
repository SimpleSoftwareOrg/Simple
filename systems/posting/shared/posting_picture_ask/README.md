# posting_picture_ask

Pure shared rule for `systems/posting`: how to ask a picture store whether a file was replaced since a given time.

- `posting_picture_ask_date(utc_s, out)` writes the 29 bytes of an HTTP date, without a closing zero byte, for a time
  from 1970 to the end of 2099.
- `posting_picture_ask_place(url, once, out)` takes an `https://HOST/PATH` address apart and ends the path with
  `once=N`, so that a cache cannot answer in the store's place.
- `posting_picture_ask_judge(is_answered, status)` reads the answer to `If-Modified-Since`: 304 is the same file,
  200 and 206 a newer one, 404 and 410 a missing one, everything else is silence.

What stays open: a store that gives a new file an old date is not found out.
