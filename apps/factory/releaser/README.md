# apps/factory/releaser

`factory-releaser` brings a new version of the factory in, and leaves the old one running when anything is wrong. A version is a start file of
`apps/factory/package`; `apps/factory/starter` starts it and goes back by itself; `apps/factory/keep` stands between them.

```
factory-releaser FOLDER release DIGEST --dir DIR [--hold FILE] [--past-unproven REASON] [--parts-read]
factory-releaser FOLDER go-on        after the releaser or the machine died: goes on where it was
factory-releaser FOLDER show         the order and its step
```

`FOLDER` is the folder of the starter, with the program `starter` in it; `DIR` is the folder of the factory with its events. Exit 0: the new version
stays. 1: it does not; the old one runs, or the one that a person took meanwhile. 2: nothing was begun, or the release has not ended (then the error
output says what to do, mostly `go-on`).

| Step | What happens | On to |
|---|---|---|
| `check` | writes the hold file; the conditions below; `look` of both versions; replay of a copy of the past, and the way back | `change`, `refused` |
| `change` | the conditions again; sum of the events so far; `starter take` | `watch`, `refused` |
| `watch` | until the starter calls the trial passed: every 5 s the old events must keep their sum, every 15 s the version must answer: `runs` until it has once, then `status`, and `runs` again at the end | `settle`, `back` |
| `back` | `starter back`, again and again, unless the starter did it already; waits for the old version | `left` |
| `settle` | asks once more whether the new version runs and has passed; `DIGEST settle` raises the lowest number that may run | `stays` |

**Conditions.** The starter runs a version whose trial has passed, nobody has closed the way (`freeze`), no container of a run exists, and the factory
tells its runs and none is at work. A run that waits for Publish refuses too, but for `--parts-read`: another version may cut its patch into other
parts, so all of them must be opened again. The factory shows its newest 20 runs; an older one that waits is not seen here.

**Old events that were changed.** The sum is also asked at the end of a release that did not stay. When it differs, the copy from before is kept in
`FOLDER/release/before-change`, the last line of the log says so, and no release begins until a person has moved that folder away.

**What a way back forgets.** When the old version runs and is ready again and the hold file is gone, the new version's `factory-handback` is asked on a copy
of the events whether the old one goes on in the same way. The question is ended hard after 61 s. What the old one does not know, such as a project that
a person holds, stands first behind `left` in the log; "not known", with the reason, stands last. No word about it: nothing is forgotten. It changes
neither the ending nor what runs, only the line `left` comes that much later. Killed meanwhile, `go-on` asks again.

**The past.** `factory-check replay` of the new version must answer "same". A past that several versions wrote seldom does. `--past-unproven REASON`
goes on all the same; the reason of the person stands in the log. The way back has no such word: `factory-handback` of the new version, with the
program of the old one, must say that the old one can go on.

**Killed at any place.** The step is on disk before it begins. Whether the version was taken is told by the starter and by the journal of its store, so a
version that was taken once is never taken again by `go-on`. A release that was not yet taken begins again with `check`. Nobody calls `go-on` by
itself yet.

**The hold file** keeps those away that begin runs, when they look for it. Only the own one is removed.

`FOLDER/release` holds `order`, `log` (one line for each step), and the answers of the last checks, `replay` and `way-back`.

`tests/releaser_trial.sh STARTER` needs the built starter: scripts as versions, the outcomes and refusals above, lost answers, a person in between,
and two releases killed before and after every step and every order to the starter. The tests of this folder run it in parts, each beside a starter
that is the test program itself; `rescue_test.c` and the `rescue_forgets` tests do the same for `apps/factory/rescue`.

Not here: building and putting a version into `FOLDER`, a run of an invented ticket, two versions side by side, orders from the factory's page.
