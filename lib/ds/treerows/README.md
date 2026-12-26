# lib/ds/treerows

Answers which file is at which path in one version of the software plus the changes of one workspace, without a copy of
the version. Pure: rows and names only, no contents, no memory of its own.

| Part | Content |
|---|---|
| `treerows_row` | 48 bytes: mode, size, SHA-256 of the content, and where its path lies |
| `treerows_base` | the rows of a version, sorted by path in byte order, and the bytes of their paths, both memory of the caller; at most 65,536 files |
| `treerows_overlay` | the changes, 155,656 bytes, plain data; all zero is empty; at most 512 paths |
| `treerows_view` | a base and an overlay; without an overlay it is the version itself |
| `treerows_set` | replaces or adds the row of one path; a row with the mode `TREEROWS_GONE` deletes it. A refusal changes nothing |
| `treerows_find` | the file or the folder at a path; a folder has no row |
| `treerows_list` | files and folders directly below a folder, one a call, in the byte order of their names; the empty text is the top |
| `treerows_next` | all files, one a call, in the byte order of their paths |
| `treerows_digest` | SHA-256 over all visible rows |
| `treerows_port` | find, list and the bytes of a file as three functions with a context, for those who read a tree and do not hold it |

- **Paths** are relative, at most 255 bytes, UTF-8 or not. An empty part, `.`, `..` and a zero byte are refused.
- **Folders** are not stored: a folder is there as long as a visible file lies below it.
- **Another repository** in the tree is one row. Its content is the id of the commit, filled up with zeros, its size is 0,
  and nothing may lie below it.
- **Sound.** The caller asks `treerows_base_sound` once for each version, before anything else, and `treerows_view_sound`
  after a whole set of changes: no file may lie below another file. In between a view may be unsound, so the order of the
  changes does not matter. An unsound view is safe to read, but a path can then be a file and a folder.
- **Cursor.** All zero begins. It keeps the last name and not a place, so a listing goes on when the overlay has changed.
  A cursor belongs to one folder.
- **Names and rows** in an answer point into the base or the overlay and hold until these change. When a function says
  false, the entry means nothing.
- **Digest.** For each visible row in order: mode (1 byte), length of the path (1), size (8, the low byte first), content
  (32), path. Deleted rows are not in it, so the same files give the same digest, from a base alone or with an overlay.
  Digests are stored for good: this form must not change.

A folder `a` stands before `a-b` in a listing, although `a-b` stands before `a/x` among the paths. `treerows_list` looks for
such folders by itself.

**Time and memory**, measured with the 13,174 files of this repository on a workstation in use, one core, `-O2`: 632 KB of
rows and 621 KB of paths. Over several runs: digest 6 to 12 ms, check of the base 2 to 9 ms, all files one by one 2 to 6 ms,
all folders listed 4 to 13 ms, one find below 0.2 µs, all also with 512 changes on top. The digest was the same as the one of a separate
program in another language.

| Test | Covers |
|---|---|
| `tests/treerows_test.c` | changed, deleted and new files, order of names, a listing over a change, another repository, the longest path, the port |
| `tests/treerows_change_test.c` | refused paths and rows, a full overlay, sound and unsound bases and views, 65,536 files |
| `tests/treerows_digest_test.c` | 1,000 random sets of changes as overlay and as new base, against a plain linear model; a digest made elsewhere |
| `tests/treerows_fuzz.c` | any changes: find, list, next, digest and the check for unsound views against the linear model; any bytes as a path |
