# tools/lake/talk

What agents of Antigravity and OpenCode said, as things for the text index, cleaned before they are stored.

```
python3 -I -B tools/lake/talk/talk.py CONFIG
```

Python's standard library and `gitleaks`. It reads one source after the other. All texts of a source are cleaned in memory by `../text/clean.py` before a file with things of that source is opened.

## Configuration

Blank lines and lines starting with `#` are skipped. `FOLDER` and `DATABASE` may hold spaces.

| Line | Form |
|---|---|
| `out FOLDER` | once; created with mode 0700, any other mode is refused |
| `gitleaks PROGRAM` | once; path to gitleaks |
| `antigravity PROJECT FOLDER` | searched down to `SESSION/.system_generated/logs/transcript.jsonl` |
| `opencode PROJECT DATABASE` | path to `opencode.db` |

At least one source is required. `PROJECT` uses letters, digits, `_`, `-`, `.` (1 to 64, not starting with a dot). The same program and `PROJECT` cannot appear twice.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | wrong call |
| 2 | wrong configuration (with line number) |
| 3 | the `out` folder cannot be used |
| 4 | a source cannot be read, holds no line, is not in WAL mode, or has more than one line in ten unknown; other sources still run |
| 6 | gitleaks did not read the whole batch; nothing of this source is stored |
| 7 | another run holds `out/lock`; nothing is changed |

## Output

`out/lock` and one folder per source (`antigravity-PROJECT` or `opencode-PROJECT`) with `SESSION.things.jsonl` and `about.json` (`source` and `read_ms`).

| Field | Content |
|---|---|
| `id` | `PROGRAM-SESSION-NUMBER` (step line from 1, or database `seq`) |
| `kind`, `project`, `author` | `message`, `PROJECT`, `agent` |
| `title` | first 120 bytes of the first order after cleaning, control signs as one blank, never cut inside a character; `(no order)` when none |
| `time_ms` | message time, omitted when unreadable |
| `text` | cleaned text without leading or trailing blanks |

Messages over 1,048,576 bytes before cleaning or containing a zero byte are refused and counted. Empty messages are skipped.

## Types

| Source | Taken | Known and skipped |
|---|---|---|
| Antigravity | `USER_INPUT` (between `<USER_REQUEST>` and last `</USER_REQUEST>`), `PLANNER_RESPONSE` (`content`) | `GENERIC`, `SYSTEM_MESSAGE`, `CHECKPOINT`, `ERROR_MESSAGE` |
| OpenCode (`session_message`) | `user` (`text`), `assistant` (`text` parts of `content`) | `synthetic`, `system`, `compaction`, `idle`, `location-switched`, `model-switched`; parts `reasoning`, `tool` |

Any other type, damaged line, or missing expected field counts as unknown by type name. Cut Antigravity texts are read from `transcript_full.jsonl` beside `transcript.jsonl` when present.

## Rules

- **The tables of accounts and sign-ins are never read:** SQLite itself refuses every table but `session_message`.
- The database is read while its program works, without holding it up and without changing a byte. A database that is not in WAL mode is refused.
- **Every session of a folder or a database gets the one `PROJECT` of its line.** Do not name a source in which people's data or private work lies; gitleaks knows forms, not meanings.
- Not taken: thinking, tools and their output, what the program puts in, files, counted tokens.
- A session that its program deleted keeps its file. It was cleaned with the rules of its day; the index cleans it again.
- A source without any line (no step, no row) is a fault; one with lines but without a message is not.
- When a program changes its form: code 4 and the names of the new types; the old files stay.
- Each run reads everything; `about.json` is written on each good run, and thing files only when changed.

## Tests

```
python3 -I -B tools/lake/talk/tests/test_talk.py -v
```

They need no gitleaks. The job `checks` of the CI runs them when something below `tools/lake` changed.
