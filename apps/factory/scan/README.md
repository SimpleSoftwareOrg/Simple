# apps/factory/scan

`factory-scan KEY_FILE FILE...` says whether a file holds the model key. The agent can read its own key, issues are public text and a
run's patch becomes a public pull request, so `run.result` runs it on the harvested patch and report before the run can be
publishable. It is a trusted program of the factory's host: it reads files, runs no part of them and prints nothing. The factory's
own process does not read the key for it, and only paths are in its arguments.

Exit 0: no file holds the key. 1: one does. 2: it could not be checked (no readable key, not one key line, a file it cannot read or
of 1 MiB or more). Every exit but 0 refuses the run.

`KEY_FILE` holds the bare key or one `OPENCODE_API_KEY=KEY` line, 8 to 4096 printable bytes without spaces. It looks for the key as it
is, reversed, as hex in either case, and as base64 (standard or URL letters) at all three alignments.

## Known limits

- A key that is split (for example over two lines of a patch with their `+`), wrapped base64, compressed, encrypted or spread over
  files is not found. This stops a key that is copied, not an agent that sets out to hide it.
- The harvest's output is already in the factory's blob store when it is scanned.
- The agent's own event stream on stdout, tool output included, is stored as it is and `run.output` indexes it. No screen shows
  stdout today; a future stdout log view would show a key that the agent printed.

The follow-up for the last two is redaction in the process driver, before anything is stored.
