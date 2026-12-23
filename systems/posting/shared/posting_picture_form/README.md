# posting_picture_form

Pure shared rule for `systems/posting`: which picture a service takes, judged by its address. The Viber request asks it before a call,
and `editorial/approval_words` asks it before an approval, so a picture is not approved that the service then refuses.

| Function | Answer |
|---|---|
| `posting_picture_form_is_jpeg(address)` | true: an `https://` address whose path, before `?` or `#`, ends in `.jpg` or `.jpeg` in any letter case |
| `posting_picture_form_check(rule, address)` | `OK`; for Viber `ENDING` (the address ends otherwise) or `SETTING` (`media_formats` leaves JPEG out); for the others 16 x service + format when the service does not list the format, or `UNKNOWN` when the address has no known ending |
| `posting_picture_form_words(why)` | the cause in two parts, without what to do; `NULL` for `OK` and `UNKNOWN`, which are no refusal |

The formats are an allow list. Each adapter's README names the page and the day it was read, and its code states the same formats; the
compiler compares them.

| Service | Takes, without a picture prefix | With one |
|---|---|---|
| Telegram (1) | JPEG, PNG | not judged |
| Viber (2) | an address that ends in `.jpg` or `.jpeg` | the same |
| Google (3) | JPEG, PNG | not judged |
| Facebook (4) | JPEG, PNG, GIF, BMP, TIFF | not judged |
| Instagram (5) | JPEG | not judged |

Known endings: `.jpg`, `.jpeg`, `.png`, `.webp`, `.gif`, `.bmp`, `.tif`, `.tiff`, `.avif`, `.heic`, `.heif`, `.svg`. An address with another
ending or none is not refused, except for Viber; `show` then says that the format could not be judged.

Viber's documentation asks for a JPEG with that extension on the resource (developers.viber.com/docs/tools/channels-post-api) and says
nothing about addresses with a query or with `=`. A prefix such as `as=jpeg/` changes what the host returns and not the ending:
`as=jpeg/poster.webp` still ends in `.webp`. The form `jpeg/*.jpeg` does change it:
`jpeg/poster.webp.jpeg`. For the others `rule.converted` says that a prefix changed the address; what the host then
returns is not known here. Whoever sets the prefix looks at one picture first.

Hand in the address as it goes out. The picture is never fetched, so its real type and size are not known. The package depends on no
catalog: the adapters check the numbers of the services, and `approval_words` the numbers of `media_formats` that Viber's rule reads.
