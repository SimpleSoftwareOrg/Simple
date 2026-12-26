# tools/lake/ticketwords

Issues, pull requests, comments and reviews of a project as things for the text index, read through `gh`. Nothing is written to
the ticket system.

```
python3 -I -B tools/lake/ticketwords/ticketwords.py CONFIG [--all]
```

Python's standard library and the program `gh`, which brings its own sign-in; no key stands in the configuration. The first run reads
everything, later ones what was changed since the start of the last finished one, minus one hour because two clocks differ.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out. A wrong line stops the program
with its number before anything is made.

| Line | What |
|---|---|
| `out FOLDER` | once; made with mode 0700, another mode is refused. No other tool writes there |
| `gh PROGRAM` | once; a path, or a name that is found by `PATH` |
| `project NAME OWNER/REPOSITORY` | one or more. `NAME` has 1 to 64 letters, digits and `_.-`, does not begin with a dot, is not `lock` and stands there once |

## What lies in the folder

`NAME/000100.things.jsonl` has the tickets 1 to 100, `NAME/000200.things.jsonl` 101 to 200 and so on. A thing is one line of JSON that
ends with a line feed; its form is in issue #1179. Tickets stand by number, each with its comments and reviews behind it.

| Thing | `id` | `kind` | `title` | `state` | `text` |
|---|---|---|---|---|---|
| issue, pull request | `NAME-123` | `ticket` | its title | `open`, `closed`, `merged` | `labels: a, b` when there are any, then the body |
| comment | `NAME-123-c456` | `message` | that of its ticket | | the body, byte for byte |
| review | `NAME-123-c456` | `review` | that of its ticket | | the body, byte for byte |

- A title is cut to 200 bytes; then the text of the ticket begins with the whole one. Line ends and control signs in it become blanks.
- `time_ms` is when it was opened or written, not when it was changed.
- `author` is `program` for a bot, `agent` for the owner, a member or a collaborator, else `outside`. **It does not say whether a person
  or a program wrote**: agents use the accounts of people.
- `replaced_by` stands only on a closed ticket: the original of a duplicate, or the merged pull request that closed it, when the ticket
  system itself names exactly one in the same repository. Words such as `replaces #12` never set it.
- A comment or review without words gives nothing. A thing with a link above 300 bytes, a text above 1 MiB or signs that are no UTF-8 is
  refused and counted.

`NAME/about.json` has the source, `tickets-NAME`, and `read_ms`, the start of the last run that saw every page. `NAME/progress.json` is
there only while a run is not finished.

## Good to know

- **The texts are not cleaned.** A key that somebody wrote into a ticket stands here too, so the folder is private. The index
  takes keys and addresses out when it reads.
- **A comment that was only changed or deleted, and a deleted ticket, are right again after `--all`.** Run it once a week. When a run
  over everything was stopped, the next one goes on from there, also with `--all`; what it read before the stop it does not read again.
- After the limit of calls (code 5) start it again later; it goes on behind the last stored page. `about.json` keeps its old time until then.
- When a project gets another repository in the configuration, run once with `--all`.
- Not read: comments on a line of code in a review, reactions, attachments, changed files, who is assigned.
- "Files written" counts writes: a file that two pages touch counts twice. A file whose content stays the same is not written.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | the configuration cannot be read or has a wrong line |
| 3 | the folder cannot be used or has another mode; nothing more is read |
| 4 | `gh` is missing, needs more than 120 s for a call or gave no whole answer; the other projects are still read |
| 5 | the limit of calls is used up; nothing more is read |
| 6 | `gh` is not signed in, or its token is wrong; nothing more is read |
| 7 | another run is at work; nothing is changed |
| 8 | there is no such repository, or this sign-in may not see it; the other projects are still read |

Each fault gives one line on standard error. 3, 5 and 6 are the code also after an earlier 4 or 8.

## Tests

With a made-up `gh`, without network. The job `checks` of the CI runs them when something below
`tools/lake` changed. From the repository root:

```
python3 -I -B tools/lake/ticketwords/tests/test_ticketwords.py -v
```
