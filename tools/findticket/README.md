# tools/findticket

Makes tickets of the finds that [nightfind](../nightfind/README.md) kept. A person or a reading agent only agrees.

```
findticket prepare SETTINGS              plays every find again and prepares tickets
findticket list SETTINGS                 the tickets that wait; exit code 1 when there is one
findticket yes SETTINGS CAUSE            opens the ticket
findticket no SETTINGS CAUSE REASON      this cause is none; it never comes back
findticket same SETTINGS CAUSE OTHER     another cause already stands for it
```

It takes only finds with a line `found RULE on THING ..., FILE.jsonl`, as the explorer of JUI writes them. A find without a scenario, such as a crash,
is counted and stays where it is: what it means is for a person, and it never becomes a ticket by itself.

## What happens to a find

- No longer red on the newest sources: it goes.
- Red, and its cause has a prepared or open ticket, or a no: it goes, and the cause counts it (`again`).
- Red, and the ticket of its cause is closed: a new ticket is prepared that names the old one.
- Red and new: `causes/CAUSE/` gets `title`, `body.md`, `like` (open tickets that may say the same) and `cause.json`.
- No clear answer, for example a damaged file or a command that fails: it stays for the next time. The other finds go on, and the exit code is 2.

A cause is the rule and the thing that broke it. Two causes can have one reason in the code, which only a reader sees; `same` is for that. The reader may
change `title` and `body.md` before the yes; `prepare` never writes them again while they wait.

`done` beside `causes` has a line with the name of every find that went, so that a copy elsewhere can be cleared too.

## Settings

Words on a line as in a shell; `#` begins a comment. Every line but `also` is needed. In a command `{word}` is filled in.

| Line | Meaning |
|---|---|
| `state DIR` | causes, `done` and the lock |
| `finds DIR` | the folder `finds` of nightfind, or a copy. Finds are deleted there |
| `play COMMAND... {file}` | plays a scenario on the newest sources. It is red when a line holds `: RULE: `, green when it ends with 0 without such a line |
| `version COMMAND...` | prints the version of these sources |
| `like COMMAND... {rule} {thing}` | prints open tickets that may say the same |
| `open COMMAND... {title} {body}` | opens a ticket from a title and a file, and prints its address in the last line |
| `closed COMMAND... {ticket}` | ends with 0 when the ticket is closed, with 1 when it is open |
| `also 'WORDS' COMMAND... {file}` | another check of a scenario, may stand more than once. 0 passes, 1 is red. The ticket gets WORDS, with `{name}` filled in, as the command to run, and that it passes today, or its last line when it is red |
| `never WORDS...` | patterns that no ticket may hold, such as names of machines; may stand more than once |

When `open` breaks off, the cause stays `asking` and nothing opens it again. Look whether the ticket exists, then change `cause.json` by hand: `"state": "open"`
and `"ticket": "ADDRESS"` when it does, `"state": "prepared"` when it does not.

Exit code: 0; 1: a ticket waits for a yes; 2: wrong settings, or a command failed; tickets may wait all the same; 3: another one is at work.

Tests: `python3 -I -B tools/findticket/tests/test_findticket.py`.
