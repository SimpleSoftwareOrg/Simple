# keys_look: the look of the key page

A pure function turns facts about keys into the A2UI lines that JUI draws. No state, no events, no keys: the input
type has no field that can hold a value. `posting_key_screen` (in `posting/system`) joins the club's zone and calls it.

## Call

`keys_look_write(ask, room, text)` returns true when everything fitted. Nothing is appended when it returns false.
It returns false for more than 32 keys, an unknown account or form, or text that does not fit.

`ask`: e-mail, run, person of the reader, `again`, the club's zone (if set), and the keys. A key: number, change,
service, title, hint, account, form, source (person or server), set, removed, person, seconds, fingerprint, previous,
`used_by` with `used_stopped`.

## Output

Three lines: `createSurface` (surface `keys`, basic catalog), `updateDataModel` (the whole model), `updateComponents`.
With `again` the first line is left out. An empty list is left out of the data. The server's room for one screen is 40,960 bytes (`lib/drv/keyserve`). 32 keys of the longest names, hints and e-mail are
about 34,600 bytes; `apps/club/clubd`'s `keys_test` writes that list into the server's room, so a new word that does not fit is
red there.

- Order: test keys, live keys, other keys, the staff key; then by number.
- Title: service and title, then `, test`, `, live` or `, staff group only`. The spoken names of buttons hold it: `Remove: <title>`.
- Under the title: `Set by you on 23 Dec, 11:00. Check code 7c1e90ab (not the key)`, or `by another owner`, or
  `Set on the server`; a key that is not set shows its hint. Without a zone the time is UTC and says so.
- `Not set` and `Removed` stand under the title with a warning sign. A key that is set has no sign: its line starts
  with `Set`. A stopped channel has an error sign and `Channel stopped` over its `Used by` line.
- The one strong button is `Set key`, on a key that is not set. A key that works has `Replace key` and
  `Remove` in a row and `Use previous` under it (three do not fit one row on a phone).
  `Use previous` and `Remove` only open a second question; the page acts on its answer (`change`). The staff key stands
  in the list `staff` instead of `have`: its questions speak of the messages to the staff group, not of posts.
- The heading is the title of an empty `Descriptions` (table package): JUI has no heading variant of `Text`.
- `Used by: <text>` only when `used_by` is given. `posting_key_screen` gives
  none yet: channels do not say which key they use, and the page never guesses.
- Text from outside (e-mail, `used_by`) goes in as data, never into a `formatString` template. Control bytes and broken
  UTF-8 become `?`.

## Actions (names and context)

| action | context |
|---|---|
| `paste` | `run`, `number`, `change`, `title`, `form`, `note` |
| `show` | `at` (`/ask`), `run`, `number`, `change`, `deed` (`back` or `remove`), `title`, `text`, `yes`; "Keep the key" sends `at` and `open` false |
| `change` | `run`, `number`, `change`, `deed`, read from `/ask` |
| `reload`, `signin` | none |

`form` is `bot_token`, `number`, `long_key` or `short_secret`. `/answers` starts empty: the page fills it.

Every item of a list has a field `id`. A key, and each row of its buttons, has `change * 256 + number`: the key and the state
that is on the screen (L74). A press on a row that changed under the finger sends nothing. The order of the keys is by account,
then number, and never by state.

## Layout rules (from a trial in JUI)

The list is the last visible child of the page: nothing stands below it. Questions and warnings that are the same for
every key stand in the components. No component uses the variant `obscured`, and there is no text field.
