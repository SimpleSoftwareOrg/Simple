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
| 5 | green, but it decides no landing: a look, or one part of a landing |

**Any other code is no verdict**: buildhand itself was killed. Read code and answer together: 1 means red only with a whole answer that says red,
because Python itself can end with 1 before the program starts.

It only claims; `buildask_judge` decides. What is not known is 0. It needs Python 3, git and Docker, and writes no event.

## Landing and look

A **landing** (`use land`, kind `parents`) never uses what other code may have touched: it gets an empty folder and a new box, no stored result and
no kept output, and the box goes at the end. So its `stored` is always 0. Only downloads that the build checks by digest are shared, read-only.

Everything else is a **look**, also the kinds `folder` and `required`. It may use the warm box of an earlier look. That is fast, but a test of the
earlier tree can have changed a stored result there, or left a process behind. So the answer of a look has the class `quick`, an engine digest of
its own, words under `not covered` and the exit code 5; `buildask_judge` refuses it for a landing.

In both, the tests of one tree share one box: a change can still falsify its own results there. See Limits.

## What it does

1. It takes a free slot, and lays the tree of the order out from the mirror by its git id. The id stands on the left of the digest, the rest is
   zeros; no branch or commit has to name it, but the mirror must hold it. `against` may be a tree or a commit.
   Then each file must have the bytes of its id: git itself compares only times and sizes.
2. It finds the names that must be green: the packages that changed (`folder`), and those that name one of them directly (`parents`; a change of
   text alone reaches no parent). A look with targets gets exactly these. For `land` the list is always found here and must have the digest of
   the question. In one part it names no targets; a part names some of the list, and nothing beside it. The kind `required` builds nothing, and
   the list is its log. `whole` is refused.
3. It builds them in a box: no network, no rights, the tree read-only, limits of memory, processors and time (the lower one of order and recipe).
   The checks of the project run beside it, each with a row: what it said, its time, and the digest of its own files as its version.
4. It reads the id of the tree again. Another id than before is a machine fault.

The box of a look stays warm for the next look with the same recipe. It goes after a fault, when it holds more than `keep`, or when a file changed
that no package file names (`declared`), because the build tool would not see that. `store none` starts with an empty folder and a new box, and
ends it.

**Machine fault**, never red and never green: killed, out of time, memory or disk, a box that does not start, output that ends in the middle, a
build tool that failed and gave no reason, a stop, a tree, a file of it or a recipe that is missing, another image, engine or list. Then the
answer has no counts and no reds, and says why under `not covered`. A build that ends before any target is red only when it says the
same reason a second time.

**Not proven**: a name without a result, a test that was skipped, a check that did not run or has no version to compare with, a changed file that no
package holds, a package with nothing for this platform, a result that could not be compared. One such word is enough, also when all names are
green. A test that ran out of its time runs again, because the machine is shared; when it passes then, that counts as not proven too.

Two things that look like green are a machine fault:

- **A result that is not the one its program wrote.** Buck2 writes the digest of each output into its log when the program ends. The engine
  compares it with the file that it reads. This finds accidents and simple tricks, not intent: the log lies in the same box.
- **A tree with a file that changes the build unseen** (`never`): Buck2 or git reads it by itself, and no list of changed packages shows what it does.

Each name was tried in a box with the pinned Buck2, on a tree that is red:

| Read by itself, by Buck2 when no other is named | What becomes of it |
|---|---|
| `.gitattributes`, in any folder: git reads it when it lays the tree out, and writes other bytes, also into packages below | `never` |
| `BUCK.v2`, in any folder; it is taken instead of `BUCK` | `never` |
| `PACKAGE` and `BUCK_TREE`, in the folder of a package and in all above it | `never` |
| `.buckconfig.local` and all files below `.buckconfig.d`, in the root; for a cell also in its own folder (read in its documentation) | `never`, in any folder |
| `.buckconfig.local` and `.buckconfig.d` in the home of the box, where a test could leave them | a machine fault before the next call |
| `.buckconfig`, in the root | `wide`: all packages are built |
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

`ran` and `stored` count names times modes. Stored means: no program ran for it in this warm box. `peak` is that of the whole box. `engine` is the
digest of this program, its engines and the recipe, so an answer of older rules cannot pass for a new one. The box gets a copy of these engines, so
an update of the tool does not reach a build that runs. The logs lie in `logs`, named by digest.

## Settings of a machine

One rule on a line, `#` begins a comment. `home DIR` has the folders `mirrors`, `kept`, `boxes` and `logs`. `machine N` (1 to 255). May be missing:
`name` (of the boxes), `boxes` (at once, 1), `floor` and `spare` (GB of disk and memory to leave), `wait` (seconds for a free box, 600), `docker`,
`recipes DIR`, and `other N COMMAND...`: gets an order that avoids this machine, for example over a login, and gives back the answer of machine N.

## Recipe of a project: `recipes/PROJECT.conf`

| Rule | Meaning |
|---|---|
| `mirror`, `image`, `at` | folder below `mirrors`; image by digest; where the tree lies in the box |
| `kept PATH NAME` | another repository at PATH: its copy `kept/NAME/COMMIT` for the commit that the tree names. Beside it lies `COMMIT.digest`, what `buildhand digest` said when the copy was made; another content is a machine fault, before the build and after it |
| `store NAME PATH` | `kept/NAME`, read-only at PATH: downloads that the build checks by digest |
| `out DIR GB`, `keep GB` | build output, in memory; a box that holds more than `keep` goes |
| `memory GB`, `cpus N`, `wall SECONDS` | limits; a box gets less memory when the machine has less to give |
| `need GB` | a build waits until there is so much memory |
| `package FILE FORM` | a folder with this file is a package; FORM with the folder for `{}` is its name |
| `users FILE PATTERN` | how FILE names other packages |
| `wide`, `least`, `idle` | files whose change means all packages; names for a change outside of all packages; files that are only text, unless their package file names them |
| `never FILE...` | a tree that holds one of these files is a machine fault |
| `declared FILE ENDING...` | files with these endings are known to the build only when FILE names them |
| `build PREFIX COMMAND...` | what builds the names with this prefix; `{mode}` is the mode |
| `check NAME FILE... -- COMMAND...` | a house rule: 0 green, 1 red, else it did not run. `{base}` is the commit of `against` |

`engines/` lies at `/hand` in the box; `check.py` there runs each check and gives its exit code as a line, because that of Docker proves nothing.
Another engine is any program that prints lines with tabs: `hand ran NAME`, `hand stored NAME`, `hand red NAME WORDS`, `hand gap WORDS`,
`hand peak BYTES`, `hand held BYTES`, `hand fault WORDS`, and `hand end` as its last. It ends with 0.

## Not yet

- **Each test program in a box of its own.** Now all tests, Buck2, the engine and the checks of one tree share one. So a hostile change can write
  the lines of an engine itself, or a test can pass because another one left a file in `/tmp`. A git that a check starts there reads the
  settings in the home of the box.
- **Checks from the programs of `against`.** Now they are those of the tree, so a change to a check is judged by itself.

Until both are there, a change lands only when a person or an agent has read it, and the hosted checks are green too.

## Limits

- A test that uses up the memory of the box is a machine fault each time, and never red.
- A target that is not for this platform, beside others of its package that are, is not named: it has nothing to do in that mode.
- The digest beside a kept copy lies on the same machine. It finds a copy that is half or was changed, not one that somebody forged.
- Python tests that name the files they read (`# reads:`) are only found by their folder. Rules that need the open pull requests, and the frame
  limits of the gate, are not here.
- Whoever lands must check that `against` is the main line at that moment. Old logs are the caller's to delete.

Tests, with a pretended box and a pretended Buck2: `python3 -I -B tools/buildhand/tests/test_buildhand.py` and `test_engines.py`. They need
Python 3 and git, no Docker. The hosted checks run them in `.github/ci/tool-tests.sh`, when something below one of its folders changed.
