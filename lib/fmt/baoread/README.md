# baoread: the four answers of OpenBao that Simple reads

A pure reader over `lib/fmt/jpull`. It takes the body of one answer in pieces of any size and keeps the one thing asked for; everything
else is checked as JSON and passed over, at any length. No I/O, no allocation.

| Wanted | Path in the answer | `baoread_end` gives `OK` and then |
|---|---|---|
| `BAOREAD_SEAL` | `sealed`, `initialized` (both must be there, true or false) | `baoread_locked`: sealed, or never set up |
| `BAOREAD_TOKEN` | `auth.client_token` | `baoread_text` |
| `BAOREAD_VALUE` | `data.data.value` | `baoread_text` |
| `BAOREAD_VERSION` | `data.current_version`, `data.versions.<number>` | `baoread_number`: the version that counts now |

Other results: `LACKS` (the text is missing, null or empty; the current version was deleted or destroyed, or there is none),
`OTHER_KIND` (a number, a list or anything but a text), `TOO_LONG` (a text over `BAOREAD_TEXT_MAX`, 1,024 bytes), `BAD` (not JSON,
cut, deeper than 16, the same field twice, a version list without the current version, no fields where a value should be).

- A version with any deletion time counts as deleted, also one that lies in the future.
- Custom metadata, which a person may have typed, is passed over and never kept.
- `baoread_locked` is true and the other two are empty until an `OK`.
- The reader holds the text in `text`, and parts of any text in `scratch` and `pull`. The caller wipes the whole object.

Tests: `baoread_test`, `baoread_version_test`, and `baoread_fuzz` (any bytes: the result does not depend on how the body was cut, and is held
against `lib/fmt/jdom` where a value is given).
