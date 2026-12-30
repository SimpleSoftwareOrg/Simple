# tools/quietpush

Sends one web push without content to a phone when a file gets a new line that matters. The phone shows a fixed sentence of its own; what happened
is read at home, behind the usual sign-in. So whoever carries the message learns nothing but that it exists.

```
quietpush follow SETTINGS     looks for new lines; sends at most one message for all of them
quietpush send SETTINGS       sends one message now, to try the way
```

It needs Python 3 and `openssl`. A timer starts `follow`, for example every minute.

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

Exit code 0: done; 1: no phone was reached; 2: wrong call or settings; 3: another one is at work.

Not here: words in a message, a list of messages, other ways than web push.

Tests, with an invented push service: `python3 -I -B tools/quietpush/tests/test_quietpush.py`.
