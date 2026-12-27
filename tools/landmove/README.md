# tools/landmove

The only program that moves the line `latest` of a repository. It believes nobody: it reads one order, checks everything in it again on the
objects of the repository, and moves the line only when all of it is right. Any doubt means no.

```
landmove [--git PROGRAM] --protected PATH ORDER_FILE
```

- `ORDER_FILE` holds one `landorder move 1` (`lib/fmt/landorder`). It names the repository, so one program serves many projects, one in a call.
- `--protected PATH` is the list of protected files **in the repository**, in the form of `lib/ds/guardfiles`. It is read from the old commit, never
  from the change. There is no default. Without a list in the old commit, every change needs the yes of an owner, also the one that brings it.
- `--git PROGRAM` is an absolute path, `/usr/bin/git` when left out. git below 2.45 cannot read a home made by `tools/repohome` and is turned down.

Standard output gets one whole `landorder moved 1` or nothing. `order` is the SHA-256 of the bytes of the order, `commit` is where the line stood when
it was last read (zeros: not read), `landing` the highest number in the newest 64 messages with a line `Landing:` on it.

## Results

| `result` | Exit | Meaning | Send the same order again? |
|---|---|---|---|
| `moved` | 0 | the line holds the new commit, read back after the move | |
| `was-done` | 0 | the line held it before this call, at its end or further back. The rest of the order was not looked at | |
| `not-done` | 13 | nothing was moved, and nobody is to blame: git was silent, too old, or did not move the line | yes, when `why` is repaired |
| `moved-by-other` | 14 | the line stands at another commit that does not hold the new one | no |
| `refused` | 15 | something in the order is wrong; nothing was moved | no |
| `stop-the-line` | 16 | git said that it moved, and the line or its tree is not the right one. Nothing is repaired | no, a person looks |
| `not-here` | 17 | this copy lacks a commit that the order names | when it is here |
| no output | 1 | wrong words, an order that cannot be read, or git fell silent after the move. One line on standard error | yes: it says `moved` or `was-done` |

## What must be right

`why` of a refusal is a word, a colon and a sentence. The words are those of `LANDING_WONT_` in `lib/mod/landing/catalog`.

| Word | Refused when |
|---|---|
| `order-text` | the order cannot be read (with its line), the repository is no absolute path, or the line is not `latest` |
| `elsewhere` | the new commit does not follow the old one, or the commits of the landing do not begin at the old one |
| `no-proof` | question, build order or answer cannot be read; the question is not for `latest`, not about the tree of the new commit or not behind the tree of the old one; the order or the answer belongs to another question; the answer is not green |
| `cleared-reds` | the order brings cleared reds |
| `commit-lines` | a commit has not exactly one parent, its `Landing` lines are wrong, name another question, landing, place or more than one change, or the number of the landing is not above the newest on the line |
| `not-what-was-read` | an agreement is for a change, version or commit that does not land; the agreed commit, joined again, gives another tree; the message is not the agreed one with its `Landing` lines |
| `yes-missing` | a change has no reader; an agreement is by nobody, or of a kind that does not count here; a protected file lacks two different readers, or an owner |
| `not-that-undoing` | the landing or an agreement takes a landing back |
| `judge-alone` | a file of the judge changes |

- **Green is said by `lib/ds/landproof` and the judge of `lib/fmt/buildask`,** never by the claim in the answer. A rehearsal does not count.
- **The agreed commit is joined again** on the commit before it, as `tools/landfit` does it. A landing in which a made file was made anew gives another
  tree and is refused.
- **Two different readers** share neither person nor run, as in `lib/mod/landing/intake`. An owner's yes is a `protected-file` with the number of its settled question; a reader is needed
  besides. A protected file that is a link, a submodule, over 1 MiB or not readable needs an owner.
- **The move is one `git update-ref` with the old id,** so git itself compares and swaps. A program that is stopped leaves the old or the new place.

## What it does not do

- Moving `good`, cleared reds, folders that may break, taking back, changes of the judge: refused, not half done.
- **It takes from the order, and cannot check:** which rules, image, build program, targets and number of checks a question must name; that the answer
  comes from a real build; that a person or run exists, and is not the author. Who writes the order answers for these.
- **It trusts the writer of the order, too,** that each yes still holds at this moment (no later no, not taken back), that the person of a
  `protected-file` is an owner and its `settled` question ended with a yes, and who wrote a change. The author line of a landed commit is not compared, so
  nobody may take the author from there. A foreign commit with an `encoding` line can hide the number of its landing.
- The number of the writer is not compared. An old writer is stopped by the old place and by the number of the landing only.
- No search for secrets, no build, no copy to other places, no lock of its own.
- **A lock of git can stay** when the program is killed within the move itself: then each order says `not-done` with
  `git-lock: a lock of git is in the way` until somebody removes
  `reftable/tables.list.lock`, after making sure that no git works there. The line is untouched. This program never
  removes a lock: it cannot know whether somebody works behind it.
- Loss of power is not tested.

## Tests

- `landmove_move_test`: each result and each silence of git. `landmove_proof_test`, `landmove_commits_test`, `landmove_agreed_test`, `landmove_guarded_test`: one
  thing wrong at a time, and the line did not move. `landmove_parse_test`: what git prints.
- `landmove_fuzz`: an order with changed bytes: the line moved exactly when the answer says so.
- `tests/real_git.sh`: homes made by `tools/repohome`, commits made by `tools/landfit`; a kill before and after each call of git, and 50 at any time.
