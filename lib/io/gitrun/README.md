# lib/io/gitrun

Starts git with fixed words and takes back a limited answer. No shell; no word of the caller is read as an option.

| Function | What it does |
|---|---|
| `gitrun_open` | Sets up a `gitrun` handle with program path, repository folder, output buffer, and time limit |
| `gitrun_id_from` | Parses 40 lowercase hex digits into a `gitrun_id` (zeros allowed) |
| `gitrun_tree_of` | Reads the tree id of a commit (`rev-parse --verify --quiet --end-of-options ID^{commit}^{tree}`) |
| `gitrun_id_of` | Resolves a full `refs/` name to its id (`show-ref --verify --hash NAME`) |
| `gitrun_is_before` | Checks whether one commit is an ancestor of another (`merge-base --is-ancestor`); yes or no comes back in `before`, and both are `GITRUN_OK` |
| `gitrun_join` | Joins two commits into a tree without a working folder (`merge-tree --write-tree`), with optional common ancestor |
| `gitrun_next_path` | Iterates NUL-separated conflict paths returned by `gitrun_join` |
| `gitrun_lay` | Lays a tree into an empty folder (`read-tree` then `checkout-index -a`) and removes `FOLDER.index` |
| `gitrun_commit` | Creates a commit from a tree, one parent, person, address, timestamp, and message on stdin (`commit-tree`) |
| `gitrun_move` | Moves a ref only if it still has the expected old id (`update-ref --no-deref`) |
| `gitrun_code` | Returns the exit code (or `128 + signal`, or `0` when git did not run or was stopped before finishing) of the last call |
| `gitrun_said` | Returns the first 400 bytes of standard error from the last call |
| `gitrun_read_joined` | Parses the raw NUL-separated output of `merge-tree --write-tree -z --name-only --no-messages` |

| Result | When |
|---|---|
| `GITRUN_OK` | Exit code 0 and answer (if expected) has the required form, or `gitrun_is_before` exited 1, which is the answer no |
| `GITRUN_CONFLICT` | `gitrun_join` exited 1 with a valid conflict tree; the list of paths may be empty |
| `GITRUN_SAID_NO` | Any other non-zero exit (or signal death, code `128 + signal`), including `merge-tree` exit 1 with empty output |
| `GITRUN_STRANGE_ANSWER` | Exit code 0 (or conflict) whose output does not match the expected form, including empty output where a line is expected |
| `GITRUN_NOT_A_REPOSITORY` | Repository folder missing or not a directory (code 0), or error text starts with `fatal: not a git repository` |
| `GITRUN_TOO_LATE` | Call did not finish within `time_ms`; the process group is sent TERM then KILL and waited on for up to 2,000 ms |
| `GITRUN_TOO_MUCH_OUTPUT` | Standard output exceeded `output_bytes`; the process group is ended |
| `GITRUN_COULD_NOT_START` | Failed to open folder, start git, or confirm exec |
| `GITRUN_REFUSED` | An argument failed validation before git started, or `ready` is false (code 0) |

A git that is not gone 2,000 ms after its end was asked for keeps its handle: the call that waited for it says why it was
ended, `ready` becomes false, and every later call is `GITRUN_REFUSED` until `gitrun_open` is called again. The tools that use it do not open it again: they end with
their error, and the next run starts anew.

Limits: 60 s (`GITRUN_TIME_MS`) for each start of git (`gitrun_lay` starts it twice), 4 MiB output (`GITRUN_OUTPUT_BYTES`), 400 bytes of error text (`GITRUN_SAID_BYTES`), message up to 128 KiB (`GITRUN_MESSAGE_BYTES`).

- **Never use it for a repository whose folder an agent can write in.** Hooks, `core.fsmonitor` and what `.gitattributes` of a commit names do not run. But the file `info/attributes` inside of the repository together with a filter or merge driver in its settings would still start a program.
- A name is moved only when it still has the expected id. After `SAID_NO` ask `gitrun_id_of` who was faster.
- To take back landing L on latest: `gitrun_join` with ours = latest, theirs = the commit before L, ancestor = L.
- The list of paths can be empty: a conflict about a renamed folder that was split into two names no file. Go by the result `GITRUN_CONFLICT`, never by the number of paths.
- `lay` gives the bytes as they are stored: no change of line ends, whatever `.gitattributes` in the tree says. A submodule is an empty folder; which
  commit it names is not seen. After a failure the caller throws the folder away.
- A commit counts as before itself. Same order, same id: nothing comes from the clock.
- Paths and the text of git hold until the next call. One thread, one call at a time. Needs git 2.45 and Linux 5.9.
