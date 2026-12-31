# tools/farcopy

Brings the copy that [`tools/eventcopy`](../eventcopy) keeps to a storage outside, once an hour, and brings it back on any machine that reaches the
storage, with a key typed from paper. [restic](https://restic.net) locks it and keeps the states, `rclone` knows the way to the storage. Both are used as they are.

```
farcopy key FILE                 in your own terminal: makes the key, shows it once, and has you type it from the paper
farcopy begin SETTINGS           makes the empty store
farcopy send SETTINGS            sends what is new
farcopy fetch SETTINGS FOLDER    asks for the key from the paper, brings the last state into the new FOLDER and proves it
```

`fetch` never removes what came back: when restic ends with an error, the files are in FOLDER, not proven.

Exit 0: good. Exit 1: not good, `state/STATUS` says why. Exit 2: a wrong call, or something is missing.

| Line of the settings | |
|---|---|
| `copy HOME` | the home of `eventcopy take`; only a copy that is proven again here is sent |
| `store PLACE` | what restic calls the repository, for example `rclone:remote:folder`; no login in it |
| `key FILE` | the machine's own copy of the key; nobody else may read it |
| `state FOLDER` | here: `STATUS`, `log`, what is sent, and restic's cache; on the same disk as `copy`, because the blobs are links |
| `check COMMAND` | proves what came back and prints `digest=`; `{folder}` stands for its place, for example `eventcopy check {folder} --prove PROGRAM` |
| `also FILE` | a settings file that goes with it, any number of them |
| `scan COMMAND` | reads such a file and ends with an error when a login is in it; without this line `also` is refused |
| `restic COMMAND` | another restic than the one in the path |

`STATUS` begins with `ok` or `FAIL`; `good=` is the time of the last copy that is outside, so `eventcopy age STATE --most 7200` gives the alarm when the
line was cut for two hours.

## What a person does, once

1. Set up the storage with an account of its own, and let `rclone config` know it. The best login may add and not delete.
2. Fetch restic, 0.17.1 or newer, and compare its digest.
3. `farcopy key`, then `farcopy begin`, then `farcopy send`, then `farcopy fetch` with the paper in the hand. The first copy counts after that.

The paper alone is not enough. Whoever fetches also needs the login of the storage, these settings and the program that proves, so none of them may
stand only on the machine that may burn.

## Not in it

Old states are never forgotten here: `restic forget` needs a login that may delete, and is a person's step. There is no limit of size or of the line.
The tests use a stand-in for restic; the real one is tried in step 3.

Tests: `bash tools/farcopy/tests/farcopy_test.sh`. It needs openssl and `script` of util-linux.
