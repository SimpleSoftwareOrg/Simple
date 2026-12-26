# lib/fmt/pagetree: reader for accessibility page trees

`pagetree` parses the page reader's UTF-8 JSON-lines output into caller storage and answers control lookup, blocker,
address, and approved-text checks. It does no allocation, no I/O, and keeps no writable static data.

## Format

Each line is one UTF-8 JSON object terminated by LF (`\n`). CR (`\r`) and LF inside a line are rejected. Lines are
at most `65536` bytes (excluding LF). Total input is at most `1048576` bytes (including LF in `pagetree_parse`, or
summed line bytes in `pagetree_feed_line`).

1. Header line (required, once): `{"page":2,"ask":7,"url":"https://form.test.example/new","items":3}`
   - `page`: unsigned integer, must equal `2`.
   - `ask`: unsigned integer `0..4294967295`.
   - `url`: non-empty valid UTF-8 string with no byte `<= 0x20` or `0x7F`.
   - `items`: unsigned integer `0..2000`.
2. Item lines (exact count `items`):
   `{"role":"entry","name":"Title","box":[94,121,655,30],"focused":true,"editable":true,"text":"..."}`
   - Required: `role`, `name`, `box`.
   - Optional booleans: `focused`, `editable`, `enabled`, `checked`, `selected`.
   - Optional string: `text`.
   - Optional string on `frame` only: `host` (stored only when valid lowercase DNS host `<= 253` bytes).
   - Optional string on `link` only: `to`, where the link says it leads (below).
   - Roles (15): `entry`, `password`, `button`, `link`, `check`, `radio`, `combo`, `option`, `heading`, `text`,
     `image`, `frame`, `alert`, `other`, `dialog`.
   - `box`: four strict `int32_t` integers `[left, top, width, height]`. Zero-size, negative-size, oversized, and
     off-screen boxes stay in the page and are never clickable.
3. End line: `{"end":3}` (count must equal `items` and the number of items seen), or `{"cut":true}` (makes the whole
   answer unusable with `PAGETREE_E_CUT`).

Unknown members, duplicate members, missing members, `host` on a non-`frame` item, a bad `to`, missing header, missing end,
trailing lines after end, second `page` object, malformed numbers (fraction, exponent, leading zero, `-0`), and
invalid UTF-8 make the whole answer unusable and clear parsed state.

## Limits

| Item | Limit |
|---|---|
| Format version (`page`) | `2` |
| Line length | `65536` bytes |
| Total answer length | `1048576` bytes |
| Items | `2000` |
| Item name stored | `256` bytes (longer: `PAGETREE_NAME_OVERLONG`, never matches in `find`, still scanned for blockers) |
| Host name | `253` bytes (labels `1..63`) |
| Frame allow-list hosts | `8` entries |
| Total field text and link addresses | `262144` bytes |
| Path of a link address | `2000` bytes |
| Screen | `1280` by `800` |
| JSON nesting depth | `2` |

## Links

`"to"` is `http://` or `https://`, a lowercase DNS host (as `host`), then nothing or a path: printable ASCII `0x21..0x7E`,
at most `2000` bytes, with no `?`, `#` or `\`. `@` may stand in the path, not before its first `/`, where it would hide
another host. A port, a user name, a space, another scheme, anything longer, or
`to` on another role makes the whole answer unusable (`PAGETREE_E_BAD_LINK`); nothing is cut off silently. An answer
without `to` means what it meant before.

`pagetree_link_leads(doc, index, hosts, path)` says whether a link may be followed: `YES`, `NO_ADDRESS`, `OTHER_HOST` or
`OTHER_PATH`. The host is compared exactly with the list (at most `8`), the path as in `pagetree_path_starts`.
`NO_ADDRESS` also covers an item without `to` and an address that is never followed: plain http outside `.test.example`,
or a path with `.`, `..`, `%2e`, `%2f`, `%5c`, `%00` or a malformed escape.

`pagetree_link_is(doc, index, host, path)` is stricter: one host, and the link's path is exactly this one, also when it ends
in `/`.

For the caller: no address means do not click. The address is where the link says it leads; a script or the site can
still send the browser elsewhere, so check the new page's address after the click.

No result, error or log holds the address: a path can hold a token.

## What a click would reach

Asked for a point, the guest sends `"at":[X,Y]` in the first line (two whole numbers, `0..1279` and `0..799`) when the
browser said which element takes a click there, and `"hit":true` on the row of the innermost element with an action of
its own at the point and of its parts there. What holds that element has no mark. While the browser shows a window of its
own, `"at"` stands and no row has `"hit"`.
`pagetree_reaches(doc, index, x, y)` answers for one item and one point:

| Answer | When |
|---|---|
| `YES` | `"at"` is this point, the point is the centre of the item's box, and the item has `"hit"` |
| `COVERED` | the same without `"hit"`: something else takes the click: a box above or around, a control inside, a window of the browser |
| `NOT_KNOWN` | everything else: no `"at"`, another point, not this item's centre, an empty box, an unusable answer |

**Only `YES` may be clicked.** The centre is `left + width / 2`, `top + height / 2`, rounded down. A `"hit"` that is not
`true` or stands without `"at"` makes the whole answer unusable (`PAGETREE_E_BAD_HIT`), and so does an `"at"` of another
form or together with `cut` (`PAGETREE_E_BAD_AT`); a member twice is `PAGETREE_E_DUP_MEMBER`. An answer without the two
members means what it meant before. The page can still move after the answer: ask twice, and check what the click did.

## Folding

The folding is the one of `lib/fmt/deskplan/names`, so a plan and a page are judged by the same rule. Its README lists the
letters. It serves two things here: the search for robot-check phrases (on the phrase and on the page) and the search for a
second control that a person cannot tell from the target. Path patterns are matched by `lib/fmt/deskplan/address`.

## Behaviour

- `pagetree_find(doc, role, name)` compares exact bytes after folding `U+00A0` to space and trimming spaces at both ends. An
  empty name matches nothing. Items marked `OVERLONG`, `HIDDEN` or `MIXED` never match. The first rule that applies answers:
  1. `NONE`: no item of the role has the name.
  2. `SEVERAL`: two items have it, or another item of the same role looks the same after folding, on the screen or outside.
     For a `button` or `link` every other `button` and `link` counts. An `OVERLONG` name with hidden characters counts too.
  3. `DISABLED`: `enabled` is missing or false.
  4. `OUTSIDE`: the box has no size (`OUTSIDE_NONE`) or lies wholly off the screen (`ABOVE`, `BELOW`, `SIDE`).
  5. `PARTLY_VISIBLE`: the box is cut by the edge of the screen or larger than it.
  6. `COVERED`: a later item takes the click, see below.
  7. `FOUND`: the centre of the box is given.
- A later item with a size covers the target when it overlaps it, with these exceptions:
  - It lies inside the target and is smaller, and its role is `text`, `image`, `heading` or `other`. In a `combo` also `entry`
    and `option`. Any other role covers the target only when it lies over the centre, because the click would go to it.
  - It has the same box, its role is `text`, `image` or `heading`, and its name is empty or looks the same as the target's.
    This is the label of a link without a margin.
- A link laid over a button with the same box covers the button: the click goes to the link. The plan has to name the link.
  When both have the same name the answer is `SEVERAL`, and a link without a name cannot be used. A person does that post.
- `pagetree_blocker(doc, allowed_hosts, target)`: returns `UNUSABLE` on unusable docs or when `allowed_hosts->count`
  exceeds `8`; else `SIGN_IN` when any `password` item exists; else `CHALLENGE` when any item's name (every role,
  including `image`, `alert`, `dialog`, `frame`, and past 256 bytes) contains any folded phrase (`captcha`,
  `verify you are human`, `are you a robot`, `security challenge`, `unusual activity`, `i'm not a robot`,
  `verify you're human`, `unusual traffic`, `security check`, `не съм робот`, `потвърдете, че сте човек`,
  `ich bin kein roboter`, `sicherheitsüberprüfung`, `bestätigen sie, dass sie ein mensch sind`, `не сте робот`,
  `sie kein roboter`, `checking your browser`); else
  `PAGETREE_BLOCK_DIALOG` when any visible `alert` or `dialog` item intersects `1280x800` with positive size; else
  `FRAME_UNREAD` when any `frame` lacks a valid `host` in `allowed_hosts` (empty or `NULL` list stops every frame),
  when `target` is missing or non-positive, when the frame has negative size, or when the frame box touches `target`
  (edge or corner included); else `NONE`. A page with a frame therefore needs a target: call `pagetree_find` first and give
  the box of the item it found.
- `pagetree_host_is` / `pagetree_path_starts` (and standalone `pagetree_url_host_is` / `pagetree_url_path_starts`):
  require clean ASCII `0x21..0x7E` with no `\`, exact lowercase `https://` or `http://` (plain http only for valid
  hosts ending in `.test.example`), exact lowercase DNS host (no userinfo, port, trailing dot, empty label, or `%`,
  max `253` bytes), and no `.`, `..`, `%2e`, `%2f`, `%5c`, `%00`, or malformed `%` escapes in the path. A path pattern
  ending in `/` matches prefixes below it; any other pattern matches only itself exactly.
- `pagetree_is_start_page(doc)`: the page is the desk's own start page, exactly `file:///config/start.html`. No function
  here accepts any other `file:` address.
- `pagetree_text_equal(doc, index, approved)`: compares byte for byte with three allowances only: `\r\n` counts as
  `\n`, one trailing `\n` is ignored, and U+00A0 (`0xC2 0xA0`) counts as `' '`. Returns status and `first_diff`
  offset in the normalized stream, never any text.

No result struct (`pagetree_item_info`, `pagetree_find_result`, `pagetree_blocker_result`, `pagetree_text_result`)
contains text or pointers.

## Status codes

Find status: `NONE` (0), `FOUND` (1), `SEVERAL` (2), `OUTSIDE` (3), `UNUSABLE` (4), `DISABLED` (5),
`PARTLY_VISIBLE` (6), `COVERED` (7).

Blocker status: `NONE` (0), `SIGN_IN` (1), `CHALLENGE` (2), `FRAME_UNREAD` (3), `UNUSABLE` (4),
`PAGETREE_BLOCK_DIALOG` (5).

Name flags: `OVERLONG` (1), `HIDDEN` (2: a character that shows as nothing or breaks the line), `NON_ASCII` (4), `MIXED` (8:
two alphabets in one word).

## Not recognised

- A sign-in without a `password`, `alert` or `dialog` item. The caller has to check the signed-in mark.
- A phrase that is split over two items, and a check that is only a picture without a name.
- Something that lies over the target and is not in the page tree.

## Failure codes

| Code | Number | Meaning |
|---|---|---|
| `PAGETREE_OK` | 0 | Accepted |
| `PAGETREE_E_ARG` | 1 | NULL pointer or bad call order |
| `PAGETREE_E_EMPTY` | 2 | Empty input or line |
| `PAGETREE_E_LINE_LIMIT` | 3 | Line exceeds `65536` bytes |
| `PAGETREE_E_TOTAL_LIMIT` | 4 | Total exceeds `1048576` bytes |
| `PAGETREE_E_UNTERMINATED_LINE` | 5 | Missing trailing `\n` |
| `PAGETREE_E_BAD_LINE_CHAR` | 6 | Raw `\r` or `\n` inside line |
| `PAGETREE_E_JSON_SYNTAX` | 7 | Invalid JSON syntax or trailing tokens |
| `PAGETREE_E_JSON_UTF8` | 8 | Invalid UTF-8 or lone surrogate |
| `PAGETREE_E_JSON_DEPTH` | 9 | Nesting deeper than `2` |
| `PAGETREE_E_JSON_NUMBER` | 10 | Fraction, exponent, leading zero, `-0`, or integer overflow |
| `PAGETREE_E_NOT_OBJECT` | 11 | Line value is not a JSON object |
| `PAGETREE_E_UNKNOWN_MEMBER` | 12 | Undeclared member key or `host` on non-`frame` |
| `PAGETREE_E_DUP_MEMBER` | 13 | Repeated member key |
| `PAGETREE_E_MISSING_MEMBER` | 14 | Required member missing |
| `PAGETREE_E_BAD_TYPE` | 15 | Wrong JSON value type |
| `PAGETREE_E_BAD_VERSION` | 16 | `page` is not `2` |
| `PAGETREE_E_SECOND_PAGE` | 17 | `page` appeared after the header |
| `PAGETREE_E_MISSING_HEADER` | 18 | Finish called before header |
| `PAGETREE_E_MISSING_END` | 19 | Finish called before `end` |
| `PAGETREE_E_AFTER_END` | 20 | Extra line after `end` |
| `PAGETREE_E_BAD_COUNT` | 21 | Item count does not match `items` or `end` |
| `PAGETREE_E_ITEM_LIMIT` | 22 | `items` exceeds `2000` |
| `PAGETREE_E_TEXT_LIMIT` | 23 | Total field text exceeds `262144` bytes |
| `PAGETREE_E_BAD_ROLE` | 24 | Role name not in the 15 allowed roles |
| `PAGETREE_E_BAD_BOX` | 25 | Box is not 4 strict `int32_t` integers |
| `PAGETREE_E_BAD_URL` | 26 | Header URL empty or holds control/space bytes |
| `PAGETREE_E_BAD_CUT` | 27 | `cut` value is not `true` |
| `PAGETREE_E_CUT` | 28 | Reader ended with `{"cut":true}` |
| `PAGETREE_E_BAD_LINK` | 29 | `to` is not a usable address, or stands on another role than `link` |
| `PAGETREE_E_BAD_AT` | 30 | `at` is not two whole numbers on the screen, or comes with `cut` |
| `PAGETREE_E_BAD_HIT` | 31 | `hit` is not `true`, or the first line has no `at` |
