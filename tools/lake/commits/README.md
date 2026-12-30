# tools/lake/commits

Every commit of a branch with its reason as a thing for the text index, and with its size and folders as a row for tables.

```
python3 -I -B tools/lake/commits/commits.py CONFIG
```

Python's standard library and `git`, tried with 2.53.0. CONFIG is a private text file outside the repository; blank lines and lines
that begin with `#` are left out.

| Line | What |
|---|---|
| `out FOLDER` | once; made with mode 0700, another mode is refused. A folder of its own, for this program only |
| `project NAME REPOSITORY BRANCH` | one or more. NAME has letters, digits and `_.-`, and is not `lock`. REPOSITORY may hold spaces. BRANCH is the one that was fetched, such as `origin/main` |

**Nothing is fetched and nothing is changed in the repository.** Hooks, external diffs, text filters and signature programs that its
configuration names are not started. For each project and month (UTC) there are two files, `NAME/2026-01.things.jsonl` and
`NAME/2026-01.commits.tsv`, written whole and only when they differ. A later run reads what is new behind `NAME/last.json`. When that
commit is no longer in the branch, everything is read again and the run says so. To force that, delete `last.json`.

## A thing

| Field | Content |
|---|---|
| `id`, `kind`, `project` | `NAME@` and the first 12 digits; `commit`; NAME |
| `title` | the first line, at most 200 bytes; `(no message)` when it is empty |
| `time_ms` | the time of the committer: for a branch that is the day of landing. Left out after the year 9999 and when there is none; the month is then `unknown` |
| `state`, `replaced_by` | `replaced` and the commit that took it back with `reverts commit DIGEST`; else left out. A revert that was reverted itself takes nothing back |
| `link` | the pull request, when the title names one and the branch comes from github.com |
| `author` | `program` for `[bot]` accounts, else `agent` |
| `text` | the message without trailers (`...-by:`, `Cc:`, `Change-Id:`, `...-Session:`). A mail address becomes `[address]`, and so does a word such as `tool@1.2` |

## A row

| Column | Content |
|---|---|
| `project`, `digest`, `time_ms` | NAME, all digits, as above. An empty field means unknown or none |
| `pull` | from `Merge pull request #5 from`, or from `(#9)` at the end of the title when GitHub made the commit. Made elsewhere, `(#9)` is often a ticket, so it does not count |
| `tickets` | at most 8 numbers right behind `Closes`, `Fixes` or `Part of`, such as `12,7` |
| `files`, `added`, `removed` | as `git log --numstat -M`. A file that is not text has no lines. A merge has 0, 0, 0: the commits it brings are counted |
| `folders` | the first two levels, sorted, with commas; `.` is the top. A renamed file gives both folders. Rare signs are written as `%0A` |
| `merge` | 1 or 0 |

## How old it is

`NAME/about.json` says when the branch was last brought here, not when this program ran. That is the later of two times: its last
change in the reflog, and git's last fetch, when that one asked the branch's own address and found the very commit the branch has here
now. With neither, it is the time of the newest commit. So a fetch that found something newer and did not move the branch here does not
count: one that git refused, or `git fetch ADDRESS main` with the address in place of `origin`.

Two addresses are the same when their last two parts, owner and repository, are. Git keeps the time of a fetch for each work tree, so
name the folder in which you fetch. Do not use `git fetch --append`: it keeps the line of an older fetch under a new time, and the
branch looks fresher than it is.

## Limits

- Author and committer are never written. **A name inside a sentence of a message stays**, and keys are taken out only by the index.
- A shallow copy (`git clone --depth`) is refused: older commits are missing, and its oldest ones show wrong sizes. Fetch it whole with
  `git fetch --unshallow`.
- A message above 1 MiB gives a row but no thing, and is counted as refused.
- A revert that names only a pull request, or fewer than 12 digits, marks nothing.
- Branches that did not land and the content of changes are not read.

| Exit | Meaning |
|---|---|
| 0, 1 | done; wrong call |
| 2 | wrong configuration, with the number of the line; nothing is written |
| 3 | the folder cannot be used |
| 4 | a repository or its branch cannot be read, or the repository is a shallow copy; the other projects are still read |
| 7 | another run is at work |

Tests, from the repository root: `python3 -I -B tools/lake/commits/tests/test_commits.py`. They make their own repositories.
