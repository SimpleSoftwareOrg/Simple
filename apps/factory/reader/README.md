# apps/factory/reader

A reader looks at one finished change and says yes or no; nobody looks after it before the change is published. `rules.md` says how it reads,
`form.md` how it hands back its answer. Both are protected files: a change of them needs a person.

```
apps/factory/reader/factory-read --piece FOLDER --mirror REPOSITORY --image IMAGE --out FOLDER --login FILE --scan PROGRAM --verdict PROGRAM
                                 [--model claude-MODEL] [--seconds NUMBER]
```

| Word | What |
|---|---|
| `--piece` | `patch`, `request.json` (`digest`: SHA-256 of the patch, `base`: its commit), `issue.md`; if there, `report.md` (the author's words) and `note.txt` (the last findings) |
| `--mirror` | a local repository that has the base commit |
| `--image` | an image of `apps/factory/image` |
| `--out` | the folder `box` of a running `apps/factory/out/factory-out --program claude` |
| `--login` | the file with the token of Claude Code |
| `--scan` | `apps/factory/leaks/factory-scan` with its neighbours |
| `--verdict` | the program `factory-reading` of this folder |

It writes into the piece: `reading.txt` (the whole reading), `answer.txt` (`approved`; the words for the author, at most 2,048 bytes; or why there is no
answer) and `log.txt`. Those of an earlier reading are taken away before anything else is looked at. One piece is read by one caller at a time.

| Exit | Meaning |
|---|---|
| 0 | yes, for exactly this base and this patch |
| 10 | no; `answer.txt` goes back to the author |
| 11 | no answer in the known form: nothing was said |
| 12 | the answer speaks of another base or patch |
| 2 | the piece, the mirror or a word is wrong, or the piece is being read by another caller; nothing was read, or the verdict could not be taken |
| 3 | the reading or the log holds a key, or could not be looked at; it is thrown away |
| 66, 69, 70, 75 | as `factory-agent claude` says: login, way out, event stream, the hour's requests |
| 124 | the time was over (`--seconds`, 2,700) |
| 1 | the box or its program ended in another way. A yes that it said counts for nothing |

## The box

- No network but the way out; no privileges; 4 GiB of memory, 2 processors.
- The source, the brief and the login are mounted read-only. What the reader writes lies in memory and ends with the box.
- The answer is the whole last message of the agent's program: one event `result`, and nothing beside the form in it but a code fence around it. Two such
  events are no answer.
- The brief forbids to start anything of the change. That is a rule and not a wall: a program of the change would run as the same user as the reader and
  could speak in its place.
- A login that the reader writes is hidden on the way out (`apps/factory/image/factory-log`); what still looks like a key ends the reading with 3.
- The source is made new for each reading: the base commit alone, with the patch in it and in the index. The digest is taken from the same copy
  of the patch that the reader sees.
- `AGENTS.md`, `CLAUDE.md`, `CLAUDE.local.md`, `.mcp.json` and `.claude` stand there as they were before the change, because the agent's program follows them
  by itself. The change of them is in the patch.
- The submodules are empty, and there is no store of downloads: this reader reads and does not build.

## Tests

`tests/reading_test.c` holds the four answers. `tests/reader_test.sh IMAGE HAPROXY-TREE GITLEAKS SCAN-KEY VERDICT` runs the whole box with a stand-in for the
agent, without a network and a model, and ends with `reader_test: ok`. It tries to write in the source, the brief, the way out and the login.

What a reader cannot know: whether the hosted checks are green, and what a build would say.
