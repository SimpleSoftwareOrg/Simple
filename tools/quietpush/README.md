# tools/quietpush

Sends one web push without content to a phone when a file gets a new line that matters. The phone shows a fixed sentence of its own; what happened
is read at home, behind the usual sign-in. So whoever carries the message learns nothing but that it exists.

```
quietpush follow SETTINGS     looks for new lines; sends at most one message for all of them
quietpush send SETTINGS       sends one message now, to try the way
```

It is a C17 program built with `buck2 build //tools/quietpush:quietpush`. It needs only `openssl` and `curl` on `PATH` (or in `/usr/bin`).
`curl` runs with `-q`, `--noproxy '*'`, `--proto '=https'` (`'=http'` only for `127.0.0.1`), `-g`, no redirects, and receives the address and token on
stdin through `--config -`. A timer starts `follow`, for example every minute.

## Settings

Two words on a line, as in a shell; `#` begins a comment.

| Line | Meaning |
|---|---|
| `home DIR` | the folder with the key, the phones and its memory |
| `file FILE` | the file to follow, for example the log of `tools/machinewatch` |
| `line PATTERN` | a new line matters when a pattern is found in it; at least one, may stand several times |
| `contact URL` | an address of the sender, `https:` or `mailto:`; the push services ask for one and see it |
| `least SECONDS` | time between two messages (600). Lines in between are not lost: they give one message afterwards |
| `host PATTERN` | names of allowed push services, instead of those of Chrome, Firefox, Safari and Edge |

## The folder `home`

| Name | What |
|---|---|
| `key.pem` | the P-256 key that signs (RFC 8292). A page asks the phone with its public half |
| `phones/NAME.json` | what the browser gave when its owner allowed messages; only `endpoint` is used. At most eight |
| `STATUS` | the last message: `ok`, `FAIL` with the reason, or `nobody` when no phone is there. Never an address |
| `place`, `last` | how far the file was read; when the last message went |

This tool makes neither the key nor the phone's file. A page does it when the owner of the phone presses a button there.

When no phone took a message, the next start tries again; one phone is enough. Each phone has 30 seconds. A phone that does not listen any more is renamed to `.gone`. Without a phone, lines are passed over.

## Patterns (`linematch`, extended syntax)

`line` searches anywhere in a line; `host` matches the whole host name. At most 16 patterns of each kind are kept.

- Supported: literals, `.` (any byte except `\n`), `^` and `$` (line anchors), `[...]` and `[^...]` (ASCII sets, ranges, and classes `alpha`, `digit`, `upper`, `lower`, `alnum`, `blank`, `space`, `xdigit`, `cntrl`, `print`, `graph`, `punct`), `\w`, `\W`, `\s`, `\S`, `\d`, `\D`, word anchors `\b`, `\B`, `\<`, `\>`, punctuation escapes with `\`, groups `(...)`, alternation `|`, and quantifiers `*`, `+`, `?`, `{n}`, `{n,}`, `{n,m}` (counts up to 255).
- Refused at start: `(?...)` groups (non-capturing or lookaround), backreferences (`\1`..`\9`), unknown escapes (including `\t`, `\n`, `\r`), counts above 255, non-ASCII literals inside sets or ranges, and patterns exceeding `linematch` limits (2048 steps, 128 sets, depth 16).

## Limits and edge cases

- **Line size:** Log lines up to 1048576 bytes (1 MiB), excluding `\n` or `\r\n`, are judged by pattern. Any longer line is reported on stderr and counted as a match.
- **NUL bytes:** A NUL byte in the settings file is refused as invalid UTF-8. In a phone's JSON file, `\u0000` inside `endpoint` is refused as a control byte. In the log file, a NUL byte stays in the line bytes and is judged normally.
- **Phone's file (`phones/NAME.json`):** Valid UTF-8 JSON (RFC 8259), at most 8191 bytes. Repeated object keys are refused. Only the top-level string `endpoint` is used (at most 2048 bytes, no control bytes or userinfo; `https:` without port for allowed hosts, `http:` only for `127.0.0.1`). `follow` looks at the phone files once at start (the first 8 names that end in `.json`), reports each invalid or unreadable file on stderr, and continues with the others. Missing or unreadable `phones/` is a failure; an empty `phones/` writes `nobody`.
- **State and lock files:** `place` and `last` hold 20 digits. A whole file is written over in place and synced, so that a full disk holds back no message about the full disk. A missing file, or one of another size, is written via `<name>.next`, `fsync` and `rename` (removing `.next` on failure). An unwritable `place` or `last` fails before a message is sent. Missing `place` starts at the end of the log; non-numeric or unreadable `place` fails without changing it. Non-numeric `last` is treated as `0` with a stderr message. `lock` is opened read-only (`O_RDONLY | O_CREAT`); `flock` works on a read-only descriptor, so a `0400` lock file still holds the lock.

Exit code 0: done; 1: no phone was reached; 2: wrong call, settings, or I/O failure; 3: another one is at work.

Not here: words in a message, a list of messages, other ways than web push.

Tests: the C tests run in the build image with a stand-in that plays `openssl` and `curl` (it is written by the kit into each
test room, so no `curl` or `openssl` binary is needed): `buck2 test //tools/quietpush/...`. The one proof that needs the real
programs is `tests/real_git.sh` (message, headers, a real `openssl dgst -verify`, a 307 not followed, 404 and 410, and a second
`follow` within `least` sending nothing): `bash tools/realgit/run.sh`.
