# cases.export

The export of one case as a text file for an authority (house system 6, `cases` slot 2; feature plan R-10). The module answers the
tool `export_case`, keeps the list of exports (selector `cases.exports`), and drops a file when it must go. The text itself is made by a pure
function over the folded books, which clubd's export driver (`lib/drv/exports`) calls. The text never enters the event log.

## Who may have it

Owners only: `house_access` `HOUSE_CASE_EXPORT`. It is asked three times: for the call, when the file is finished
(`export.written`), and by `cases.gate` for every download.

| Event | What happens |
|---|---|
| `call.asked` (`export_case`) | refused and audited, or `export.write`, the reply with the time the file goes, and `cases.viewed` |
| `export.written` | the owner who asked is still one and the case is there: `cases.exported` (who, bytes, SHA-256). Otherwise `export.drop` |
| `cases.rights_changed` | every file of somebody who is no longer an owner is dropped |
| `cases.erased` | the case's file is dropped; after the erasure of a profile every file |
| `clock.tick` (noon and midnight) | files whose time is over are dropped |
| `rt.started` | the list is empty: the driver empties its folder at every start |

A file lives 11 to 24 hours: until the first noon or midnight after 11 hours (`cases_export_until`). One per case, a new one replaces it.
At most 8 are made at once and 16 kept. A failed try is told by the next answer of the tool.

## The text

`cases_export_paper_begin(paper, bytes, capacity)` takes the room for the text, and `cases_export_paper_make(paper, books, ask)` writes it. The
answer is `EXPORT_OK`, `EXPORT_NO_CASE` (unknown or erased), `EXPORT_TOO_BIG` (over 1 MiB, never cut short) or `EXPORT_DISK` (a
fault in the text maker). A case with every entry, person and action of the books and 1,000 files fits; one with 8,192 files does not.

## What is in it

Plain UTF-8 text, made to be printed. It starts with the mark of UTF-8 (EF BB BF): a saved file has no `Content-Type`, and without the
mark an iPhone or an old Notepad may guess another encoding.

1. Head: case number, when it was made, by which person number, what to know before it is given to anybody, and a warning when the
   books could not keep every record.
2. The case: title, status, place, club night, reason for keeping, who opened and changed it and when, description.
3. People: profile number, alias, description, role, outcome with authority and reference, and whether contacts are kept.
4. Entries, the oldest first, with the time they were written down, by whom and the source.
5. Actions with their result.
6. Numbers of the related cases.
7. Files: number, type, size, when added and by whom, SHA-256 of the whole file. The files are not included.
8. The last line: `END OF CASE EXPORT`, the case number and the number of lines.

## What stays out

Contacts, the names and emails of staff (they appear as `person <number>`), who may see the case, the audit, the content of other
cases, erased cases and erased profiles (only their count).

Nothing can check typed text for real names. The head says so.

## Typed text

Text of more than one line is marked: every line begins with `| `, and `|+ ` continues a line longer than 88 signs, after a space
where there is one. A title, alias, authority or reference goes on behind `|+ ` after 64
signs. So no text can pass for a heading or for the last line, also on paper. Control signs, signs that change the direction of the
text, other line breaks and invisible signs are written as their number, such as `[U+202E]`; a broken byte as `[byte 00FF]`.

Times have the date, the local time and the offset from UTC.

## Tests

| Test | What |
|---|---|
| `cases_export_paper_test` | the whole text of an invented case line by line, what stays out, the limits |
| `cases_export_paper_fields_test` | one-line fields cannot start a line, letters are never cut, a case at its limits is whole or refused |
| `cases_export_paper_text_test`, `cases_export_paper_fuzz` | marks, hidden signs and long lines; any bytes stay on marked lines |
| `cases_export_ask_test`, `cases_export_drop_test` | who may ask, the room, every reason to drop a file, replay |
| `apps/club/app` `club_export_test` | the whole way: made, downloaded, refused; contacts and emails in no file and no new record; the owner lost meanwhile |
