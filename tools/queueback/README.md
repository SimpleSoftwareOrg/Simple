# tools/queueback

Saves who may write to a hosted main branch, gives the branch to one key alone, and puts everything back, also after a stop in the middle.

```
python3 -I -B tools/queueback/queueback [--service gh] OWNER/NAME FOLDER save
... ours KEYFILE | back [--over DIGEST] [--tell PROGRAM] | look
```

It needs Python, this folder of notes and a login that may change the rules, and nothing of our own system. One FOLDER for each repository, mode
0700; `save` makes it. The service is reached with the words of `gh api`; `--service` names another program that knows them.

| Command | Does |
|---|---|
| `save` | writes the rules of `main`, the keys that may write and the variable `CI_ROLE` into a new note. Changes nothing at the service |
| `ours` | only the key of KEYFILE (public, `ssh-ed25519`) may update the branch; the queue is off; `CI_ROLE` is `reports`. Let the queue become empty first |
| `back` | puts back what the note says and takes the key away |
| `look` | says of both states whether they hold, with each difference. Changes nothing, and may run beside the others |

## Never two writers

First take away, then give. Each step is written into the journal before it is done, and the next one begins only when the last one holds.

- `ours`: `shut` (queue off, nobody may update, no key goes round it), `switch`, `key` (added), `open` (keys may go round it).
- `back`: `shut`, `key` (removed), `switch`, `open` (the rules of the note), `tell`.

After a stop at any place the same command goes on from there, and `back` works from every half state. The service lets **every** key with the right
to write go round the rules, not one alone. So `ours` refuses when another such key is there, and `ours` and `back` stop when one appears.

## Notes

`note-0001.json` and so on, with date and digest; none is ever written over. `ours` takes the newest one: less than an hour old, and equal to what is
there now. `back` takes the one that `ours` took; when nothing was begun, the newest. `journal` has a line for each step. No value of another
variable is stored.

## When somebody else changed something

Rules, keys or a value that are neither in the note nor from our own steps stop `ours` and `back`: code 4, each one named. `back --over DIGEST` goes on, with the digest
from that message, so it is a yes to exactly this state. Our set of rules and `CI_ROLE` are then written over, and made anew when they were deleted; a key that is not
ours and rules of another set stay and are named again (code 4). A key is named by its fingerprint, as `ssh-keygen -l` prints it.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | wrong call |
| 2 | refused: no fresh note, another key, a state that this program does not know, the wrong order of commands |
| 3 | the folder, a note or the journal cannot be used |
| 4 | somebody else changed something; for `look`: neither state holds |
| 5 | the service answered with an error, not at all within 60 s, or did not do what it said. Run the same command again |
| 6 | the queue writes again, but PROGRAM did not answer with 0 |
| 7 | another run is at work |

`--tell PROGRAM` is started as `PROGRAM OWNER/NAME went-back landing` after everything was read again. Without it the line stands in the output. It can come twice after a stop.

## Limits

- One set of rules, of the repository itself, for the main branch only, that does not restrict updates yet. Everything else is refused by `save`.
- **Old protection of a branch (`branches/main/protection`) is not read.** Look by hand that there is none.
- At most 99 keys, 99 rules and 30 variables.
- An administrator can always change the rules by hand. This program can only see it afterwards.

Tests: `python3 -B tools/queueback/tests/test_queueback.py`, against a service that is made up (`tests/stand_in.py`). It was not tried against the real one.
