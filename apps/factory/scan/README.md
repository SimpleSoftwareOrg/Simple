# apps/factory/scan

`factory-scan KEY_FILE PATCH REPORT [PATCH]` says whether one of the files holds the model key. The agent's box holds only a stand-in for it; still, issues are
public text and a run's patch becomes a public pull request, so `run.result` runs it on the harvested patch and report before the run can
be publishable. It is a trusted program of the factory's host: it reads files, runs no part of them and prints nothing. The factory's
own process does not read the key for it, and only paths are in its arguments.

It is not called by the factory itself: it lies as `factory-scan-key` beside the `factory-scan` of `apps/factory/leaks`, which runs it first with the
same arguments and then looks for all other tokens.

Exit 0: no file holds the key. 1: one does, whatever the others say. 2: it could not be checked: no readable key, not one key line, a file it cannot read or
of more than 1 MiB, a report that is not one valid JSON document or is over 32,768 bytes. Every exit but 0 refuses the run.

The report is all that the harvest writes to stderr. So one stray line there, a warning of the container program for example, also
refuses the run.

`run.result` names the same file twice when there is only one. A file that begins with `diff --git ` is then the patch, any other the report.

`run.publish` runs it again on what it is about to send: the commit message, the request (JSON, so in the place of the report) and the
stored patch as the third file.

`factory-scan KEY_FILE --plain FILE` looks at one text that is neither a patch nor a report, such as a brief. The file is taken as it is, also when it
begins like a patch or is JSON. Exit 0: nothing found. 1: found. 2: no such file, no plain file, an empty one, or 1 MiB or more. The word counts
only as the second one, and exactly one file follows it. One file without the word is exit 2: a row that loses an argument by mistake must stay
unchecked and must not become a weaker scan. `apps/factory/leaks/factory-scan` takes the same call and gives the same exits.

`KEY_FILE` holds the bare key or one `OPENCODE_API_KEY=KEY` line, 8 to 4096 printable bytes without spaces.

## What it finds

| Function | Finds |
|---|---|
| `scan_holds` (`:scan_key`) | the key as it is, reversed, as hex in either case, and as base64 (standard or URL letters) at all three alignments |
| `scan_report` (`:scan_report`) | the same in the raw bytes of a JSON document and in its decoded strings |

- **A part is enough:** 16 characters of the key in a row, in every form (32 hex digits, 20 base64 letters). A key under 16 characters is
  looked for as a whole. The known starts of keys, such as `sk-` or `sk-proj-`, are shorter than 16, so an example like `sk-proj-xxxx` is
  no hit; a provider whose keys all begin with the same 16 or more characters would need a longer part here.
- **Spaces do not hide it:** space, tab, CR and LF are left out, and in a second look also a `+` or `-` at the start of a line, the mark of a
  patch. So a wrapped key is found.
- **Spelling does not hide it:** the request to GitHub shows the decoded commands of the report. `scan_report` decodes with the parser
  that `run/report` uses and looks at every name and value, at all strings joined, at the values joined, at the strings of each of
  `command`, `item`, `answer` and `note` joined, and at the commands joined as the request shows them, 62 bytes each. The request shows only the
  first eight of them; the scan joins all, so what it shows is always the start of what was scanned. A test and the fuzz target
  hold that against `report_read`, which the request is made from.

## Known limits

- It finds a key that is copied, wrapped, spelled with JSON escapes or put in one of the forms above. An agent that changes the key in
  another way (its own alphabet, other separators, parts under 16 characters with anything else between them: two letters
  are enough) is not found.
- The factory does not compare this program with its own build. The launcher tries `--plain` with made-up files at every start. A factory that is started
  without the launcher and with a program from before `--plain` ends each follow-up run as "could not be checked".
- The harvest's output is already in the factory's blob store when it is scanned.
- The agent's own event stream on stdout, tool output included, is stored as it is and `run.output` indexes it. No screen shows
  stdout today; a future stdout log view would show a key that the agent printed.

The follow-up for the last two is redaction in the process driver, before anything is stored.
