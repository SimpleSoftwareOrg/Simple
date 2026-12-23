# posting_picture_form

Pure shared rule for `systems/posting`: which address of a picture a service takes. The Viber request asks it before a call, and
`editorial/approval_words` asks it before an approval. It is one function, so nothing can be approved that the channel then refuses
because of the picture's address.

| Function | Answer |
|---|---|
| `posting_picture_form_is_jpeg(address)` | true: an `https://` address whose path, before `?` or `#`, ends in `.jpg` or `.jpeg` in any letter case |
| `posting_picture_form_check(rule, address)` | `OK`, `ENDING` (the address ends otherwise) or `SETTING` (`media_formats` leaves JPEG out) |
| `posting_picture_form_words(why)` | the cause in words, without what to do; `NULL` for `OK` |

Only Viber (`CHANNELS_SERVICE_BROADCAST`, 2) has such a rule. Its documentation asks for a JPEG with that extension on the resource
(developers.viber.com/docs/tools/channels-post-api) and says nothing about addresses with a query or with `=`. The other services
read the picture itself, so every address is `OK` for them. The package depends on no catalog; the Viber codec checks the number of
the service at build time, and `approval_words` the numbers of the formats.

Hand in the address as it goes out, with the channel's picture prefix. A prefix such as `as=jpeg/` changes what the host returns
and not the ending: `as=jpeg/poster.webp` still ends in `.webp`. The picture is never fetched, so its real type and size are not known here.
