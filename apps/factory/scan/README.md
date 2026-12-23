# apps/factory/scan

`factory-scan KEY_FILE PATCH REPORT [PATCH]` says whether one of the files holds the model key. The agent can read its own key, issues are
public text and a run's patch becomes a public pull request, so `run.result` runs it on the harvested patch and report before the run can
be publishable. It is a trusted program of the factory's host: it reads files, runs no part of them and prints nothing. The factory's
own process does not read the key for it, and only paths are in its arguments.

Exit 0: no file holds the key. 1: one does, whatever the others say. 2: it could not be checked: no readable key, not one key line, a file it cannot read or
of 1 MiB or more, a report that is not one valid JSON document or is over 32,768 bytes. Every exit but 0 refuses the run.

The report is all that the harvest writes to stderr. So one stray line there, a warning of the container program for example, also
refuses the run.

`run.result` names the same file twice when there is only one. A file that begins with `diff --git ` is then the patch, any other the report.

`run.publish` runs it again on what it is about to send: the commit message, the request (JSON, so in the place of the report) and the
stored patch as the third file.

`KEY_FILE` holds the bare key or one `OPENCODE_API_KEY=KEY` line, 8 to 4096 printable bytes without spaces.

## Login of a second engine (`--agy-login`)

`factory-scan --agy-login FILE PATCH REPORT [PATCH]` scans with the tokens in a JSON login file instead of a key file.
`factory-scan --agy-login FILE` only checks `FILE`. It prints nothing and exits 0 when
`FILE` is valid and holds a refresh token, else with the number of what failed first:

| Exit | What failed |
|---|---|
| 10 | no such file, no regular file, or it cannot be read |
| 11 | longer than 65,536 bytes |
| 12 | not one JSON document, or nested too deep |
| 13 | no refresh token under a known name |
| 14 | a token shorter or longer than allowed, or with another character |
| 15 | more than 8 tokens |

When files are scanned, all of these are exit 2, as for a bad key file.

`FILE` must be a regular file of at most 65,536 bytes holding one valid JSON document parsed by `lib/fmt/jpull` with nesting at most 16.
At any depth, string members named `access_token`, `refresh_token`, `id_token`, `accessToken`, `refreshToken` or `idToken` are read with escapes decoded.
Each token is 16 to 4,096 bytes in `0x21..0x7E`. At most 8 distinct tokens are allowed. At least one refresh token is required.
For `id_token` and `idToken`, only the part after the first dot is searched (or the whole value if there is no dot).
No other string in `FILE` is searched.

With `--agy-login`, `factory-scan` also finds renewed tokens: `ya29.` followed by 16 or more of `A-Z a-z 0-9 - _ .`, and `1//0` followed by
24 or more of `A-Z a-z 0-9 - _`.
It looks for them in the raw bytes and in every decoded and joined string `scan_report` checks, including wrapped lines.

Measured time on a made-up patch of 1,000,000 bytes with three tokens of 1,200 bytes (release build): 12.456 s.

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
- The harvest's output is already in the factory's blob store when it is scanned.
- The agent's own event stream on stdout, tool output included, is stored as it is and `run.output` indexes it. No screen shows
  stdout today; a future stdout log view would show a key that the agent printed.

The follow-up for the last two is redaction in the process driver, before anything is stored.
