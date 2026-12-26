# How an agent builds and checks in Simple

You work in `/work/repo`, in a box without a network. The compiler, Buck2 and the gate's downloads are there. The commands run from the root of the
repository. A first build takes one to two minutes. Do not commit: the checks compare your files with `HEAD`.

## While you work

Build the package you changed and run its tests. `PACKAGE` stands for its folder, for example `lib/fmt/sha256` or `tools/guard`:

    bash .github/ci/test.sh release /cache/tmp/release simple//PACKAGE:
    bash .github/ci/test.sh san /cache/tmp/san simple//PACKAGE:

Building a target `NAME_results` runs the test `NAME`. A failed test makes the command fail and is printed. More packages go behind the first one.
What a package has, and which files name it (no line and exit 1: none):

    b2 targets simple//PACKAGE:
    git grep -l '//PACKAGE:' -- '*BUCK'

## Checks before you end

1. The two commands above for every package you changed, and for at most five that use it directly, the nearest first. Hundreds may use one of
   `lib/base`: name in `open_questions` what you did not build.
2. The rules of the house. It ends with `7 of 7 checks passed`:

       tools/wave5-check.sh HEAD

A green build is not enough. Comments, short names, long functions, macros and borders between modules are found only by the second.
Some old folders are exempt from a part of it; keep to the same rules there.
Do not build everything (`simple//...`): it does not fit your time. The hosted checks do that.

## What you may not loosen

`tools/guard/files.tsv` is the list of protected files: the gate, the limits, the lists of known findings, the locks of the events, the scripts and
workflows of the checks, and what judges your own work. Do not change them unless your task is about them. A change that lets more through than before waits
for a person, also when it is the only way to a green check. Say it in `open_questions` instead.

Two of them grow with ordinary work. Only this much of it is yours; more readers look at it:

- An event that exists never changes, not even by one field. New data is a new event at the end of its catalog, and the lock of the catalog gets its line.
  This prints the whole new lock and writes no file; put what it prints in the place of the old one, for example for `lib/mod/acts/catalog`. Only new lines
  and the last line, `head`, may differ:

      python3 -I -B tools/evlock.py write PACKAGE

- `tools/evscopes.toml`: a new folder may be added to the `systems` of its application or to `checked`. Everything else there waits for a person: `exempt`,
  `fragments`, `legacy`, `module_may_use` and its like, `limits.allow`. A module that may not use a library needs another design, not a row.

## What often goes wrong

- Two modules have the same name for something visible outside. Test helpers carry the module's name.
- A new package without a test. A test counts only when it was red without your change.
