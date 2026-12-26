# lib/view/shell

The frame of an application around `lib/view/panels`: the way to its parts, screens that a person arranges, the one action of the page, a
foot line that says how it stands, and the emergency line. Pure; all memory belongs to the caller.

| Part | Content |
|---|---|
| `shell_begin` | the screens of a person from the standard of the application: 1 to 8 rows of key, name and layout text. False: there is no screen |
| `shell_change` | one press: a line of `lib/view/layout`, `undo`, `standard`, or a line that begins with `screen` |
| `shell_follow` | the standard has changed. Call it with every standard that is loaded; the same one changes nothing |
| `shell_draw` | fills a surface with the frame and the panels of the open screen. When it fails the surface is empty |
| `shell_read` | the press in an action, or `SHELL_NO_PRESS`. The words stay in the room until its next use |
| `shell_sentence` | how it stands, in words |

## The page

```
root Column
  ShellAlarm: what broke, since when, Stop        (only when there is an alarm)
  ShellMiddle Row
    ShellSide: ShellRail (up to 8 entries), ShellRailFoot (up to 2, such as Add)
    ShellWork Column
      ShellHead: screens before, the open screen, screens after, Find or do, the main action
      ShellNews, ShellLook, ShellSaid             (one quiet line each, or nothing)
      Bar, Dock                                   (lib/view/panels)
  ShellFoot: the sentence, up to 6 figures, Stop
```

- **On a phone** (`phone`) there is no side. A bar at the bottom holds the first 4 entries and `More` with the others. The caller says which
  form; a change of form sends the whole page anew.
- **The emergency line and Stop stand outside the dock.** No layout names them, so nobody can close or move them.
- **An entry** has a sign, a word and one badge: `! 3` three broken, `? 2` two to look at, or its count. A screen reader hears all of it.
- **A line without words** has an empty list. Its list container stays drawn as one component while its child template renders zero rows:
  taking these components away would send the whole page anew. They keep 2 components for `ShellNews` and `ShellSaid`, 3 for `ShellLook`
  and `ShellStop`, and 8 for `ShellAlarm`.
- The open screen is a button. It opens the name, new, copy and close.
- The frame has at most 59 components; with rows it draws at most 83 (7 screens, on a phone), and 100 are kept free. They count
  against the 440 of `lib/view/panels`, so the panels of a page have 340.

## What it says

"Nothing is broken" needs an answer of every source. A source without news, a stuck one or an alarm is named instead, with its number.
Without any source it says "Not known yet".
The sentence never denies what the bar shows: when no source is broken, the entries with something broken are counted, and without such an
entry an alarm counts as one.

## Screens

| Line | Meaning |
|---|---|
| `screen open 2` | the second screen |
| `screen new` | a screen with the standard of the open one, called `Screen 2` or the next free number |
| `screen copy` | the layout of the open one, called `Runs 2` |
| `screen name` | the name from `name`: 1 to 32 bytes, readable, no space at an end, used once |
| `screen close` | the open one; the last one stays |

- Every other line goes to the layout of the open screen and its own 15 steps back. After a close the next `undo` brings the screen back;
  `screen open N`, `open PANEL`, and refused or old presses keep that pending, while any other accepted change ends it.
- Without a screen, after `shell_begin` said false, every press with the right revision is `SHELL_REFUSED`.
- `undo` says what it took back, `standard` says that `undo` helps.
- **One revision for all screens.** It is `/dock/revision` of the page. A press that was made on another screen, or before another change, is
  `SHELL_OLD`. After any refusal send `/dock/...` and `/shell/...` of the shown page again, as `tools/layoutpage` does.

## The standard

- **Nothing changed by the person:** screens, names, order and layouts follow the new standard. An open tab (`open PANEL`) is no change,
  nor is a layout change that was undone back to an untouched start. Any screen change (`new`, `copy`, `name`, `close`) marks the screens
  as arranged permanently, even after undoing a close or renaming back to the original name.
- **Something changed:** each screen of the standard stands for itself. An unchanged layout follows. A changed one stays, and one line says
  "The standard has changed: look"; a press takes the new standard, `undo` brings the own one back. A new screen of the standard comes
  once, at the end, if there is room and its name is free. One the person closed does not come back while the standard keeps it; when a
  standard without it was loaded in between, it counts as new. One the standard gave up stays and follows nothing from then on.
- **Screens made with `screen new` or `screen copy`** belong to the person. They never follow a new standard and never get that line;
  `standard` on them brings back the one they were made with.
- A standard with a bad row changes nothing and the answer is false.

## The caller

`shell_screens` has 113,068 bytes: keep it static or store it as it is, one for each person and application. Keep two surfaces and the
`known` of `lib/view/panels`, as its README says; `layout`, `standard`, `revision` and `frame` of the panels page are set here. Check the
surface of an action before `shell_read`. Show nothing in a count or a figure that the person may not see. Give the surface 512
components, 40 rows of data and room for 16 KB of text besides the panels.

## Tests

| Test | Covers |
|---|---|
| `shell_screens_test` | new, copy, name, close and back, limits, old presses, refused lines, no screens at all, the words of 15 steps |
| `shell_follow_test` | a new standard with and without own changes, new, closed, vanished and own screens, bad standards |
| `shell_page_test` | the sentence, the emergency line, sizes on desk and phone, the main action, quiet lines, wrong pages |
| `shell_session_test` | copying, naming, making and closing screens byte for byte; one changed count sends one entry |
| `shell_read_test` | every action, good and bad contexts |
| `shell_fuzz` | any order of presses and standards: valid screens, a refusal changes nothing, a page that can be sent, presses without a screen |
