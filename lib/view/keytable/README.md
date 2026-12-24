# lib/view/keytable

Which key does what: the standard keys of an application and the changes of one person. Pure; the table is 1,040 bytes of plain data and
belongs to the caller, the actions stay in the application.

| Part | Content |
|---|---|
| `keytable_start` | checks the standard keys with the same rules as a change and fills the table; refused, the table is empty |
| `keytable_change` | one line of a person, or the reason of the refusal; the table is then as it was |
| `keytable_find` | what a pressed key does while a panel is in focus. `again`: only a second press of the same key acts |
| `keytable_list` | the rows of the page "Keys": every action, first those for everywhere, then panel by panel |
| `keytable_text` | the text beside an action in a menu: `Ctrl+Enter`, or `B twice` |
| `keytable_read`, `keytable_write` | a key from its words, and its one spelling |

## Changes

One line of at most 96 bytes, words parted by one space:

```
key approve Ctrl+Enter      key approve off      key approve standard      key standard
```

- `key approve standard` is refused like any other key when another action has taken the standard key meanwhile. `key standard` puts all
  keys back and is never refused, also after two actions have changed their keys with each other.
- The lines of a person, played again in the same order on the same standard keys, give the same table.

## Rules

| Reason | When |
|---|---|
| `KEYTABLE_LONG`, `_WORD` | the line is too long, or is not one of the four forms |
| `KEYTABLE_UNKNOWN` | no action has this name |
| `KEYTABLE_KEY` | no such key |
| `KEYTABLE_SIGN` | Shift with a digit or a sign: which sign comes out depends on the keyboard. Write the sign itself: `?` |
| `KEYTABLE_KEPT` | the browser keeps this key, see below |
| `KEYTABLE_LETTER` | the key types a sign (no Ctrl, no Alt) and the action cannot be undone |
| `KEYTABLE_TAKEN` | another action at the same place has it; `which` is that action |
| `KEYTABLE_FULL` | 32 actions at this place have a key already |
| `KEYTABLE_MANY`, `_NAME`, `_PLACE`, `_KIND`, `_TWICE` | only in standard keys: over 256 actions, a bad name, place or kind, a name used twice |

In every other case `which` is the action the line or the row is about, or `KEYTABLE_NONE`.

- **Kinds.** `KEYTABLE_MOVES` moves or opens: any key, at once. `KEYTABLE_ACTS` and `KEYTABLE_FINAL` act at once with Enter or Ctrl; every
  other key gives `again`. `KEYTABLE_FINAL` cannot be undone and is the kind of an action that names none. The caller counts the presses.
- **Places.** An action belongs everywhere (no place) or to one panel. The panel in focus comes first, so the same key may stand at both. In
  a menu an action has no text when its key does something else, or nothing, in that panel.
- **Names** of actions and panels: a-z, then a-z, 0-9 and `_`, 24 at most.

## Keys

Letters, digits, signs, `Plus` `Enter` `Escape` `Tab` `Space` `Backspace` `Delete` `Insert` `Home` `End` `PageUp` `PageDown` `Up` `Down`
`Left` `Right` `F1` to `F12`, with `Ctrl+` `Alt+` `Shift+` before them in any order. Large and small letters are the same. `Command`, `Cmd`
and `Control` are `Ctrl`, `Option` is `Alt`, `Return` is `Enter`, `Esc` is `Escape`.

## Keys that browsers keep

| Keys | Source, read on 24 December 2026 |
|---|---|
| Ctrl+W T N, Ctrl+Shift+W T N, Ctrl+Tab, Ctrl+Shift+Tab, Ctrl+PageUp, Ctrl+PageDown, Ctrl+F4, Alt+F4, F11 | Chromium: `kReservedCommandIds` in `chrome/browser/ui/accelerator_table.cc`, F11 in `browser_command_controller.cc` |
| Command+Q, Command+{ and }, Command+Option+Left and Right | Chromium on a Mac: `chrome/browser/global_keyboard_shortcuts_mac.mm` |
| Ctrl+W T N Q, Ctrl+Shift+W P Q F, Ctrl+Alt+W, F11 | Firefox: `reserved="true"` in `browser/base/content/browser-sets.inc.xhtml` |
| Tab, Shift+Tab | not kept by the browser, but the way out of a field: WCAG 2.2, 2.1.2 "No Keyboard Trap" |

A key that one browser on one system keeps is refused for all. Keys of the operating system, such as Alt+Tab, are not in the list.

## Tests

| Test | Covers |
|---|---|
| `keytable_key_test` | other words for the same key, what is no key, every key reads back |
| `keytable_kept_test` | every kept key, in standard keys and in a change, and the free keys beside them |
| `keytable_start_test` | each fault of standard keys, 32 keys at a place, 256 actions |
| `keytable_change_test` | each refusal of a line, off, standard |
| `keytable_letter_test` | every sign for an action that cannot be undone; who needs a second press |
| `keytable_show_test` | focus, the page, the text in a menu |
| `keytable_random_test` | 10,000 random changes against a second, simple model |
| `keytable_fuzz` | any line: a refused one changes nothing, an accepted one leaves a sound table |
