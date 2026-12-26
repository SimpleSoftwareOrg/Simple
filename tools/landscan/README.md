# tools/landscan

Looks for keys in everything that a landing would add, before it lands, and never prints one.

```sh
LANDSCAN_GITLEAKS=FILE tools/landscan/landscan REPO OLD NEW [WORDS]
bash tools/landscan/gitleaks.sh FILE        # fetches the pinned gitleaks 8.30.1 into FILE
```

| Exit | Meaning |
|---|---|
| 0 | the look was complete and found nothing |
| 1 | something was found |
| 2 | it could not look: no gitleaks or another one, no answer of it, over 60 s, too large, a missing object, a shallow clone, nothing to look at |

**Treat every exit but 0 as a no.** Start the program from the state that already landed, never from the change that is looked at.

## What is looked at

Every commit that `NEW` has and `OLD` has not, each one for itself: a key that a later commit takes out again stays in the history.

- `file`: the lines that the commit adds. A merge counts with what stands in none of its parents. The text around a new line (4,000 bytes on
  both sides) is given to gitleaks too, but a find counts only when a new line belongs to it. No find reaches from one file into the next.
- `message`, `author` (committer too), `head` (all other lines of a commit but its tree and parents, looked at together, such as a signature
  or the signed tag that a merge keeps)
- `name`: the path of each file that the commit adds. A path that one of the parents has is no find.
- `branch`: the name of each branch or tag of `REPO` that points to one of these commits

Attributes such as `-diff` hide nothing. Zero bytes are taken out, so text in UTF-16 is read.

## What is said

One line for each find, with tabs: `landscan: found`, rule, kind, commit, path, line, digest; `-` stands for what there is not. Then a line with
the counts. Two keys of one rule in one line of text or in one name are one find. Two places can give the same line twice, because a path is
withheld or the name of a branch is not printed; both count. Only the first 200 finds are printed.

Paths are written in plain signs. A path is `(withheld)` when something was found in it, also in an old one, or when any 16 bytes of it stand
together in a line with a find. So up to 15 bytes of a key that is part of a path can be printed.

The rules are those of `apps/factory/leaks/leaks.toml`. `WORDS` is a file of own words, one on each line, 4 to 200 signs, in any letter size. It
may not lie in `REPO`. A find says only the number of the line: `own-word-3`.

Each look begins and ends with a made-up token. When one of them is not in the report of gitleaks, the exit is 2.

## A false alarm

One line in the file `.landscan` at the top of the repository: path, digest, reason, with tabs between them, path and digest as they were printed.
It is read from `OLD`, so it has to land before the change that needs it. The digest holds rule, path and the lines themselves: another file or
a changed line is a new find. For a path that is `(withheld)`, take the path from the commit, in plain signs. There are no exceptions for messages, authors, headers, names, branches and own words.

## Not found

- What the rules do not know: passwords without a form, `generic-api-key`, and a find in which gitleaks sees a harmless word such as `false`.
- What is packed, encrypted, or cut into short parts; a private key that several commits put together; a private key without its END line.
- A private key over about 40,000 bytes in the text for gitleaks (around 600 base64 lines, or 200 in UTF-16) that crosses a window boundary, or over 80,000 bytes in the text for gitleaks even alone.
- The second of two private keys that stand in base64 over several lines, when the END of the first is not near a changed line.
- The message of a tag, unless a merge keeps it in its head.

Limits: 2,000 commits, 32 MiB for one file, 128 MiB for the files of one commit, 64 MiB of text.

## Tests

`python3 -B tools/landscan/tests/test_landscan.py` uses a stand-in for gitleaks, or the real one when `LANDSCAN_GITLEAKS` names it.
`tests/real_git.sh` runs the same tests with the real one, which it fetches when `LANDSCAN_GITLEAKS` is unset; `tools/realgit` starts it in each CI.
