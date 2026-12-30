# tools/buildhand

One build order in, one honest answer out, both in the text form of `lib/fmt/buildask`. It runs on the machine that builds, beside a local mirror
of the repository, and puts Docker and the build tool of the project behind that form.

```
buildhand answer SETTINGS < ORDER > ANSWER
buildhand say SETTINGS PROJECT                 image, engine and look: what a question has to name; `look` is the engine of a look
buildhand digest FOLDER                        one digest for all that a folder holds
```

| Exit code | Meaning |
|---|---|
| 0 | green for a whole landing, and nothing else: the list was found again here, and each name on it was built |
| 1 | red |
| 2 | no answer: the call, the settings or the order cannot be read |
| 3 | not proven: something was not run, not compared or not covered, or nobody knows. The words are under `not covered` |
| 4 | machine fault, also whatever breaks in buildhand itself. When it cannot write or was stopped early, there is no whole answer |
| 5 | green, but it decides no landing: a look, a list, or one part of a landing |

**No landing is green yet.** An order that names a main line (`against`) gets the words "the tests were not compared with main's", also a look and
a part, unless it is a machine fault. So it is at best not proven: nobody has looked whether each test of the main line is still there. A later
piece will compare them. The kind `required` only makes a list, claims nothing and has no such words. Neither has an order without a main line, but
no programs judge it, so its landing is not proven too. Until then 0 is never given, and 5 only for a list and for a part without a main line.

**Any other code is no verdict**: buildhand itself was killed. Read code and answer together: 1 means red only with a whole answer that says red,
because Python itself can end with 1 before the program starts.

It only claims; `buildask_judge` decides. What is not known is 0. It needs Python 3, git and Docker, and writes no event.

## Landing and look

A **landing** (`use land`, kind `parents`) never uses what other code may have touched: it gets an empty folder and a new box, no stored result and
no kept output, and the box goes at the end. So its `stored` is always 0. Only downloads that the build checks by digest are shared, read-only.

Everything else is a **look**, also the kinds `folder` and `required`. It may use the warm box of an earlier look, and the stored green result of a
program with the same bytes. So the answer of a look has the class `quick`, an engine digest of its own and words under `not covered`, and never the
exit code 0; `buildask_judge` refuses it for a landing.

## Three kinds of boxes

No program of the tree runs where a result of another one can be changed. All boxes have no network, no rights, limits, and the tree read-only.

| Box | What runs there | What it can write |
|---|---|---|
| of the build, one | Buck2 and the compiler, no program of the tree | the build output, its own `/tmp` |
| of a program, one for each test, fuzz run and Python test file | this program, started by the script of the gate as Buck2 would start it | its own `/tmp`, which goes with the box |
| of a check, one for each | a house rule, by the programs of `against` | its own `/tmp`, which goes with the box |

- **The box of the build is for the build tool alone.** Package files may call only the listed rules, and have only the listed form (see below);
  other files with rules are refused (`never`). Else nothing is built, and the answer is not proven. Each action that Buck2 ran must be of a kind
  that the recipe lists (`--only`), else it is a machine fault.
- **A program speaks only about itself.** It could change each line that is said in its box. buildhand takes the exit code from Docker and the
  lines from that box alone, and puts the name of the program before each red. A program that lies about itself is a test that proves nothing;
  only a reader sees that.
- **The main line judges.** The programs of the checks come from `against`. When the tree changes a file of a check, the answer is not
  proven. When it changes a file by which all is built (`wide`), nothing is built either. So such a change never lands by this answer alone.

A program sees more than it needs: the whole tree and the build output, all read-only.

## The listed forms

What is not listed here is not known: never green, and never red. A **package file** is printable ASCII without a backslash. Each statement is a
`load` of listed rules from the file of the rules, a name that gets a value once, or a call of a loaded rule with its listed attributes, each by
name. A value is a text, a number, a list, a name from above, `glob` of one list, or a sum of these.

## What it does

1. It takes a free slot, and lays the tree of the order out from the mirror by its git id. The id stands on the left of the digest, the rest is
   zeros; no branch or commit has to name it, but the mirror must hold it. `against` may be a tree or a commit.
   Then each file must have the bytes of its id: git itself compares only times and sizes.
2. It finds the names that must be green: the packages that changed (`folder`), and those that name one of them directly (`parents`; a change of
   text alone reaches no parent). A look with targets gets exactly these. For `land` the list is always found here and must have the digest of
   the question. In one part it names no targets; a part names some of the list, and nothing beside it. The kind `required` builds nothing, and
   the list is its log. `whole` is refused.
3. It builds them in the box of the build, and then starts the programs, some at once, for one mode after the other. The checks of the project run
   beside the first build, each with a row: what it said, its time, and the digest of its own files as its version. The time limit is the lower one
   of order and recipe.
4. It reads the ids of the tree and of `against` again. Another id than before is a machine fault.

The box of a look stays warm for the next look with the same recipe. It goes after a fault, when it holds more than `keep`, or when a file changed
that no package file names (`declared`), because the build tool would not see that. `store none` starts with an empty folder and a new box, and
ends it.

**Machine fault**, never red and never green: killed, out of time, memory or disk, a box that does not start, output that ends in the middle, a
build tool that failed and gave no reason, a stop, a tree, a file of it or a recipe that is missing, another image, engine or list. Then the
answer has no counts and no reds, and says why under `not covered`. A program or check that ends with half an answer, or says too much, is one too.
So is each answer when the box of the build did not last until the end, because then a program may not find what it needs. A build that ends before
any target is red only when it says the same reason a second time.

**Not proven**: any order with a main line that builds (see above), a name without a result, a test that was skipped, a check that did not run or
has no version to compare with, a changed file that no package holds, a package with nothing for this platform, a form that is not listed, a changed
judge. One such word is enough, also when all names are green.

## Programs and checks that run again

- **Time limit.** A test, or a Python test file, that failed only by its time limit runs again, at most twice, when all others have ended, because
  the machine is shared. When it passes then, the answer is still not proven. It names the test, how often it ran and how each run ended: time
  limit, memory, red, not proven or good. A fuzz run is not repeated for its time.
- **Memory.** A program that uses up the memory of its box runs once more with that of all of them. When it is good then, it counts as green, and the
  answer names its runs. A check that uses up its memory runs once more, alone, after all programs, when the box of the build is gone; it gets the
  memory that `most` gives, or that of the whole answer, and the answer names the check and this limit. When that is not enough, it is a machine
  fault each time and never red, and it names the limit of a check.

**A rule for the caller**, because buildhand gives only the facts and remembers nothing: after an answer that is not proven only by such runs and
the words above, the caller may open one issue "passes only sometimes" and order the same landing once more. At most one second order by itself;
then a person decides.

A tree with a file that changes the build unseen (`never`) is a machine fault: Buck2 or git reads it by itself, and no list of changed packages
shows what it does. Each name was tried in a box with the pinned Buck2, on a tree that is red:

| Read by itself, by Buck2 when no other is named | What becomes of it |
|---|---|
| `.gitattributes`, in any folder: git reads it when it lays the tree out, and writes other bytes, also into packages below | `never` |
| `BUCK.v2`, in any folder; it is taken instead of `BUCK` | `never` |
| `PACKAGE` and `BUCK_TREE`, in the folder of a package and in all above it | `never` |
| `.buckconfig.local` and all files below `.buckconfig.d`, in the root; for a cell also in its own folder (read in its documentation) | `never`, in any folder |
| `.buckconfig.local` and `.buckconfig.d` in the home of the box, which only the build can write | a machine fault before the next call |
| `.buckconfig`, in the root | `wide`: nothing is built, and the answer is not proven |
| `/etc/buckconfig`, `/etc/buckconfig.d` (documentation), and variables `BUCK2_...` (in the program) | they come with the image, whose digest the question names |

Tried and not read: `TARGETS`, `TARGETS.v2`, `BUCK.test`, `MODE`, `.buckconfig.other`, `buckconfig`, `.buckversion`, and a `.buckconfig` or
`.buckroot` below the root. A newer Buck2 can have other names; look again when the pin changes.

Git can write other bytes than the tree has. What stops it here, besides the comparison of all bytes after it wrote them:

| Git would read | What stops it |
|---|---|
| `.gitattributes` in the tree | `never` |
| `info/attributes`, `config` and `hooks` of a repository | those of the mirror are never read, only its objects; the git folder of the slot is written by buildhand |
| settings of the user, `core.attributesFile`, `core.autocrlf`, filters | its home is that git folder, and no variable of the caller reaches it |
| settings and attributes of the machine, in `/etc` | `GIT_CONFIG_NOSYSTEM` and `GIT_ATTR_NOSYSTEM` |

A tree with a **link** is a machine fault too: a change of what it leads to would reach a package that is not on the list.

`ran` and `stored` count names times modes. Stored means: nothing was built and no program started for it. `peak` is that of the largest box.
`engine` is the digest of this program, its engines and the recipe, so an answer of older rules cannot pass for a new one. The box gets a copy of
these engines, so an update of the tool does not reach a build that runs. The logs lie in `logs`, named by digest.

## Settings of a machine

One rule on a line, `#` begins a comment. `home DIR` has the folders `mirrors`, `kept`, `boxes` and `logs`. `machine N` (1 to 255). May be missing:
`name` (of the boxes), `boxes` (at once, 1), `floor` and `spare` (GB of disk and memory to leave), `wait` (seconds for a free box, and again for
memory, 600), `door` (a file whose lock all orders of the machine share, `/run/lock/buildhand`), `docker`,
`recipes DIR`, and `other N COMMAND...`: gets an order that avoids this machine, for example over a login, and gives back the answer of machine N.

An order may take what is free, without `spare` and without the full limits of all other boxes with the label `buildhand` on the machine, whoever
started them, also when nobody waits for them any more. The box of a build counts with the memory of its whole answer. When one of these boxes has
no limit, or it cannot be read, nothing is free. An order looks and starts its box under one lock (`door`), so two cannot be promised the same. This
promises too little at times, and the order waits. A warm box counts like all others for those that do not use it.

**What stays when buildhand is killed** (SIGKILL; after any other stop nothing stays): the box of a program or a check ends with it. The box of a
landing ends by itself soon after its time limit, that of a look does not. The volume of either, with the build output in memory, stays until the
next order takes the same slot and removes both; the box counts as taken memory as long as it exists. A folder of a killed `required` in `boxes`,
and a temporary file in `logs`, are the caller's to delete.

## Recipe of a project: `recipes/PROJECT.conf`

| Rule | Meaning |
|---|---|
| `mirror`, `image`, `at` | folder below `mirrors`; image by digest; where the tree lies in the box |
| `kept PATH NAME` | another repository at PATH: its copy `kept/NAME/COMMIT` for the commit that the tree names. Beside it lies `COMMIT.digest`, what `buildhand digest` said when the copy was made; another content is a machine fault, before the build and after it |
| `store NAME PATH` | `kept/NAME`, read-only at PATH: downloads that the build checks by digest |
| `out DIR GB`, `keep GB` | build output, in memory; a box that holds more than `keep` goes |
| `memory GB`, `cpus N`, `wall SECONDS` | limits of an answer; it gets less memory when the machine has less to give |
| `alone N GB CPUS` | so many programs at once, and the limits of the box of each. Together they get at most a third of `memory`, the four checks at once share the same third, and the box of the build has the rest |
| `most CHECK GB` | the memory of this check when it runs again alone; a measured number, not a guess |
| `need GB` | a build waits until there is so much memory |
| `package FILE FORM` | a folder with this file is a package; FORM with the folder for `{}` is its name |
| `users FILE PATTERN` | how FILE names other packages |
| `wide`, `least`, `idle` | files by which all packages are built: a change is not proven, and nothing is built; names for a change outside of all packages; files that are only text, unless their package file names them |
| `never FILE...` | a tree that holds one of these files is a machine fault |
| `declared FILE ENDING...` | files with these endings are known to the build only when FILE names them |
| `build PREFIX COMMAND...` | what builds the names with this prefix; `{mode}` is the mode |
| `calls FILE SOURCE` | each FILE must have the listed form and may load only from SOURCE; else the answer is not proven and nothing is built |
| `rule FILE NAME ATTRIBUTE...` | a rule that FILE may load and call, with the attributes that it may give |
| `check NAME FILE... -- COMMAND...` | a house rule: 0 green, 1 red, else it did not run. FILEs are its programs and tables. `{judge}` is the folder of `against`, `{base}` its commit; the command starts in the tree |

`engines/` lies at `/hand` in each box; `check.py` there runs a check and gives its exit code as a line, because that of Docker proves nothing.
Another engine is any program that prints lines with tabs, and ends with 0:

| Line | Meaning |
|---|---|
| `hand ran NAME`, `hand stored NAME` | the name is built, now or before |
| `hand test NAME LABEL STAMP KIND WORDS...` | a program that belongs to the name; `program.py KIND WORDS...` runs it. Equal STAMPs are equal programs; an empty one is never stored |
| `hand red NAME WORDS`, `hand gap WORDS` | red; not proven |
| `hand peak BYTES`, `hand held BYTES` | the most memory; what the build output holds |
| `hand fault WORDS` or `hand end` | the last line |

`program.py` says `red`, `gap`, `peak` and the last line in the same way, only about its own program, and `hand count N` for the tests that it had.
`hand late` means that nothing failed but a time limit.

## What a reader still has to look at

An answer says that the tests of the change are green, not that they test anything, nor that none is missing. A test whose body is empty, a check
that the main line does not have yet, and what the change is for are not seen here. The answer rests on Docker, the kernel, the image, the kept
copies and the compiler: a source that breaks out of the compiler or of a box is not stopped here.

## Limits

- A new version of the rules can bring actions of a new kind. Then each build is a machine fault that names the kind, until somebody has read what it
  starts and has put it on the list.
- Each program costs the start of a box. A change of all packages needs thousands.
- `spare` is looked at when a build starts. On a machine with other work it must be all that this work may still take. Of other work it knows only
  what is in use at that moment.
- A target that is not for this platform, beside others of its package that are, is not named: it has nothing to do in that mode.
- The digest beside a kept copy lies on the same machine. It finds a copy that is half or was changed, not one that somebody forged.
- Less than the hosted checks: Python tests that name the files they read (`# reads:`) are only found by their folder. Rules that need the open pull
  requests, the frame limits of the gate, `known.py`, and the hosted checks checks-only-test, select-test and realgit are not here. The check of the
  debt uses the gate of the image, as the hosted one does, not the one that the tree pins.
- `policy` of the question is not read; the answer only carries the key of the whole question.
- Whoever lands must check that `against` is the main line at that moment. Old logs are the caller's to delete.

Tests, with a pretended box and a pretended Buck2: `python3 -B FILE` for each `tools/buildhand/tests/test_*.py`. They need Python 3 and git, no
Docker. The hosted checks run them in `.github/ci/tool-tests.sh`, when something below one of its folders changed.
