# apps/factory/package: a factory version is one start file

A version of the factory is several programs, scripts and lists, an agent image and perhaps a window. This folder gives them one name: the
SHA-256 of a **start file** that lists every part by its own SHA-256. `apps/starter` takes such a file as a version of its app.

```
package --tree SIMPLE --programs DIR --gitleaks FILE --image NAME@sha256:HEX --folder FOLDER [--window DIR]
```

It prints the digest of the version. `SIMPLE` is a clean checkout with its whole history, and `package` is run from it. `DIR` holds the programs that
`tools/appbuild/build.sh DIR apps/factory/package/programs.txt` builds, and a file `sha` with the commit they were built from (whoever builds writes it);
another commit is refused. `--window` takes
the folder of a built window; its files become parts below `window/`.

| In `FOLDER` | Holds |
|---|---|
| `parts/DIGEST` | the parts of all versions, each once |
| `app/DIGEST` | the start files; `app/` is the store of the starter |
| `open/DIGEST/` | the parts of a version under their names, made anew at each start from links into `parts/` |
| `open/DIGEST.settings` | the settings of the last start |
| `lowest` | the lowest version number that may run here; made by `settle` |

`parts.txt` says which parts there are: the name in the version, then `tree` (a file of the checkout), `program` (a built one) or `given`. The way out
(`apps/factory/out`) is among them, and so are `factory-check`, `factory-handback` and `factory-call`, with which `apps/factory/releaser` judges it.
`loop/` holds the program that takes tickets and brings changes to main (`apps/factory/loop`) and `tools/guard`, which it asks. They come with the
version, but the version does not start them.
To copy a version to another machine, copy its parts first and its start file last.

## The start file

```
app/DIGEST --settings FILE WORDS...    checks all, then becomes `keep` of this version
app/DIGEST look                        checks all and the image, starts nothing, prints commit, number, lowest, image and parts
app/DIGEST settle                      from now on no version below this one's `lowest` runs in this folder
```

- It reads itself and every part at each start. When one is damaged or missing it names each of them, starts nothing and ends with 2.
- `keep` (`apps/factory/keep`) starts `launch` with these words, but keeps `--haproxy TREE` for itself, and tells the
  starter when the factory answers.
- `launch` gets the settings of `FILE`, but agent image and scan always come from the version, never from the file.
- The process stays the same one (`exec`), so its pipe and its signals are those of `keep`.
- The words for `launch` need `--no-window`, or a `--jui` of their own. A `--factory` among them is overruled by the version's.
- It expects to be the only start in `FOLDER`, as under the starter: a second one would lay out the same folder anew.
- A start file that is empty or cut off before its last lines ends with 0, as any such script; the starter's store refuses such a file.

## Number and lowest

The number of a version is the count of commits on the first-parent line up to its commit. `lowest.txt` holds the lowest number that may run after
this version has settled: raise it when an older version must never come back, for example because it had a hole. A start only reads the limit.
`settle` writes it and never lowers it; it is for whoever has watched the version and found it good. Before that a new version can still be left
for any older one.

## The same digest

Two packages of one commit have the same digest when the programs are the same byte for byte, and image, `gitleaks` and window are the same. No time,
path or machine is in the start file.

## Not here

Nothing is built or fetched, nothing old is deleted, and the image itself is not copied. The way out also needs an HAProxy tree of the machine
(`apps/factory/out/README.md`), which is not a part. Between the check of a part and its use somebody who can write
into `FOLDER` can still change it.

## Test

`tests/package_test.sh`: made-up programs and a made-up checkout with the real `git`; no network, no container. (`tests/test_package.py`: removed on 31 December 2026, last in 63113b7d2.)

`tests/parts_test.c` reads the list.
