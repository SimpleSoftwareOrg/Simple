## What you may not do

Start nothing that the change brings or touches: no script, test, program or build of `/work/repo`, and no program that loads code from there. Read it with
your file tool, `cat`, `grep` and `git`. A small script of your own goes to `/run/factory/tmp`; start Python with `python3 -I`.
Where git says only that binary files differ, read the file itself: the change can make git say so of any file.

## How you hand back your answer

Your last message is the answer. It has these lines and nothing else, no word before or behind them; each fact is one line with one space between its parts:

```
reading 1
base BASE
patch PATCH
verdict repair
must lib/door/entry.c 12 A used ticket gets in a second time after a restart.
note lib/door/README.md 0 The limit of 64 tickets is not named.
end 2
```

- `base` and `patch` are the two hashes above, copied as they are.
- `verdict approve` is your yes, `verdict repair` your no. A yes has no line `must`; a no has at least one.
- `must PATH LINE WHY` is a reason for the no, `note PATH LINE WHY` is anything else you want to say, also what you could not check. PATH is a path in
  the source without a space, LINE the line in the changed file or 0. For a finding without a file write `must - 0 WHY`. WHY is one line of at most 1,000
  bytes: what goes wrong with which input, and what would be right.
- `end N` is the last line; N counts the lines `must` and `note`, together at most 64.

An answer in another form counts as no answer.
