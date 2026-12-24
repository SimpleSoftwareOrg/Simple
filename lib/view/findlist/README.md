# `findlist`: what a person can find or do

Gives the rows of a palette: a person types a few letters and gets actions, screens, panels and finds in a useful order. Pure; memory, lists
and rights come from the caller, and nothing is remembered or stored.

- `findlist_find(lists, typed, room, rows)` fills the rows. False and no rows when a list is longer than its limit.
- `findlist_key(row, key)` adds the key of a row to a buffer: `do stop_release`, `go machines`, `panel cost`, `found request214`. The same
  name may stand in two lists.
- `findlist_choose(lists, key)` turns a chosen key into what is to be done. The caller hands in the lists that were shown, finds too.

## Rows

| Typed | Rows |
|---|---|
| no letter yet | what was used last, at most 6 (group `FINDLIST_LAST`), then the panels that are closed |
| a letter or more | Do, Go to, Panels, Found, always in this order |

- **A fit.** Every typed word is the beginning of a word of the title or of the other names (`words`).
- **Order in a group.** The whole title; then titles whose first word begins with the first typed word; then the rest. Among equals first what
  was used last, then the order of the table.
- **Finds** are what the search of the application returned for this text. They stand as they came and are not compared again.
- **`used`** holds keys, the newest first. A key that is unknown, stands there again or is not allowed any more is passed over.
- **60 rows.** Each group has room for 15; room that is not needed goes to the first groups that need more. `left_out` counts what fits and is
  allowed but has no place.

## Letters

Capitals and marks make no difference: `uber` finds *Übersicht*, `strasse` finds *Straße*, `емк` finds *ёмкость*. This holds for Latin letters up to
U+017F, the Romanian ones with a comma, and Cyrillic U+0400 to U+045F, also when a mark is a character of its own. So `й` is found as `и`. `ß` is
`ss`, `æ` is `ae`, `œ` is `oe`, `þ` is `th`; but `ä` is `a`, never `ae`. Letters of other scripts are compared as they are. Signs and spaces
part words. A broken byte fits no letter.

## Rights

- `may` is asked for each action that fits, and again at the press. `FINDLIST_NO`, no `may` at all or an unknown answer: the action is not in
  the rows, not in `left_out`, and its key does nothing and says nothing.
- `FINDLIST_NOT_NOW`: the row is grey with the reason as its note, and its key gives only the reason.
- Panels, screens and finds are not asked for. The caller hands in only what the person may see.
- **An action runs only when its row says `can_be_undone`.** Any other opens its `page` and hands the arguments to it; without a page nothing
  happens. A row that forgets the mark is therefore on the safe side.
- A name that stands twice in one list, or is empty, does nothing.

`FINDLIST_RUN` is not the permission: the action goes the same way as every other request, where the rights are checked again.

## Limits

200 actions, 64 screens, 64 panels, 40 finds, 32 used, 60 rows. A typed text of more than 128 bytes or 16 words fits nothing; the finds stay.
`findlist_room` has 7,712 bytes and `findlist_rows` 4,808.

The typed words are laid out once as a tree of letters in `room.asked`. To see whether a row fits, its title and its other names are read once,
however many words are typed; `room.asked.read` counts these letters. So the time grows with the length of the titles and other names, which has
no limit here.

## Tests

| File | What |
|---|---|
| `findlist_typed_test` | 20 typed texts with their first rows; beginnings of words, words that begin alike, capitals, marks, signs, broken bytes |
| `findlist_order_test` | the order inside a group and of the groups, what was used last |
| `findlist_rights_test` | what is not allowed is not there, grey rows, the second question at the press |
| `findlist_choose_test` | keys, the dangerous action and its page |
| `findlist_before_test` | the rows before the first letter |
| `findlist_limits_test` | every limit and one more, how 60 rows are shared, more typed words read no letter twice |
| `findlist_fuzz` | lists and texts from bytes: the rows are those of a second, slow model; no key runs an action that cannot be undone |
