# worktree library catalog

The `worktree` library catalog (`EV_SCOPE_LIBRARY`): what happened to the source, written down for ever. Which versions were read, who worked in which
folder, each edit, each command, and what was handed over for landing. No module and no handler is here; they come after this catalog.
It defines no kind numbers; an application gives them. A field never changes, a range only grows, a new entry comes at the end.

| Index | Entry | Bytes | Behind it | Who writes it | Who reads it |
|---|---|---|---|---|---|
| 0 | `worktree.version_read` | 120 |  | `treestore` | `wsedit`, `editwatch`, `nightbook`, the driver that hands an offer to the landing order (`treeoffer`), another program together with `line_seen` |
| 1 | `worktree.opened` | 72 | folders, limit, at most 24,576 | `workctl` | `wsbook`, `wsedit`, `editwatch`, `buildbook`, `toolserve`, `treeoffer` |
| 2 | `worktree.scope_asked` | 64 | folders, at most 8,192 | the words of an agent (`wswords`), `workctl`, the link that brings the word of a person | `wsbook` |
| 3 | `worktree.scope_changed` | 56 | folders, at most 8,192 | `wsbook` | `wsbook`, `editwatch`, `wswords`, the box (`scriptbox`), `workctl` |
| 4 | `worktree.edited` | 184 | path, text, at most 61,735 | `treestore`, also for the pieces of `treemove` | `wsedit`, `editwatch`, `provebook`; `treestore` itself at a start |
| 5 | `worktree.row_said` | 80 | path, key, old, new, at most 8,742 | `treestore`, also for the pieces of `treemove` | `wsedit`, `treemove`, `treeoffer`; `treestore` itself at a start |
| 6 | `worktree.moved` | 96 |  | `treemove` | `wsedit`, `editwatch`, `tellbook` |
| 7 | `worktree.edit_judged` | 80 |  | `wsedit` | `wsedit`, `wsbook`, `editwatch`, `tellbook`, `provebook`, `wswords`, `treeoffer` |
| 8 | `worktree.fitted` | 80 | paths, at most 4,096 | `treemove` | `editwatch`, `tellbook` |
| 9 | `worktree.called` | 112 | text, at most 8,232 | `toolserve`, the door for commands | `wsbook`, `tellbook`, a count of the words agents use (`toolwords`) |
| 10 | `worktree.answered` | 88 |  | `toolserve` | `wsbook`, `toolwords` |
| 11 | `worktree.done_said` | 32 | message, folders, at most 12,328 | `wswords` | `editwatch`, `buildbook`, `wsedit`, `wsbook`, `treeoffer` |
| 12 | `worktree.offered` | 72 | reason, at most 512 | `treeoffer` | `wsedit`, `wswords`, `workctl`, the daemon that hears a landing |
| 13 | `worktree.line_seen` | 32 |  | `treestore` | `editwatch`, `nightbook`, another program |
| 14 | `worktree.closed` | 40 |  | `workctl`; the daemon with `how` 1 and 4; `wsbook` with `how` 3 | `wsbook`, `wsedit`, `editwatch`, `tellbook`, `buildbook`, `provebook` |
| 15 | `worktree.quiet` | 24 |  | `wsbook` | `workctl` |
| 16 | `worktree.stopped` | 56 |  | `treestore` | `wsedit`, `editwatch`, `provebook`, `wswords`, `workctl` |

Modules of this subsystem: `wsbook` holds the workspaces and who has which folder, `wsedit` judges the edits. Modules that ask for builds:
`editwatch`, `buildbook`, `tellbook`, `provebook`, `nightbook`. Drivers: `treestore` holds the rows and contents of the versions, `treemove` joins,
`treeoffer` makes the commit, `toolserve` takes the calls. `workctl` is the tool for people.

## Who computes the digest of a tree

Only the driver `treestore` holds the rows of the versions, so it alone can compute one, with `treerows_digest`, before it pushes the record. A module
takes the digest from the event and never computes it. Every digest of a tree has a writer that holds the rows:

| Digest of a tree | Computed by | Of what |
|---|---|---|
| `version_read.digest` | `treestore`, which has just read the version | all rows of the version |
| `edited.digest`, `row_said.digest`, of the last piece | `treestore`, before it pushes the piece | version, changed files and rows after the edit; before it, when something was taken out of the edit |
| `moved.digest` | `treestore`, for the pieces that `treemove` hands to it | new version, joined files and rows; the tree before the edit, when something was taken out of the edit |
| `fitted.digest` | `treestore`, for `treemove`, in the same way | "this change on that version" |
| `edit_judged.digest` | nobody: `wsedit` copies that of the record that closed the edit | the same tree |
| `stopped.digest` | `treestore` at a start | what it found instead |

All other digests are of one file, one command, one input or one answer, and whoever holds these bytes computes them.

## Rules for all entries

- A library catalog (`EV_SCOPE_LIBRARY`). Every entry is external and consumed, because the modules that ask for builds, in another subsystem, fold them. Time, number and cause stand in the head and are not repeated.
- **Three names.** A *workspace* is the number of its `opened`, a *version* that of its `version_read`, a *call* that of its `called`. They belong to this log. Another system in this program stores them with the number of the source system, another program as a whole key, or only to show them. "Version" here never means the number of the good line.
- **Numbers of other logs.** `item` is a whole key. `settled` is the number of `ask.settled` in the log of the items, for people to read, never compared: a folder is opened by the `scope_asked` in this log. `run` is a bare number with its `run_epoch`.
- **`answer_to`** is always the `conn` of the call: what the edge needs to send the answer. 0: nobody waits. The start of the service stands in its upper half, so after a new start an old value finds nobody.
- **`project`** is the number in the list of projects of the factory's settings, given once and never again. The workshop does not start without it.
- **Who.** `caller` 1 is a person, 2 a program or an agent. Not known counts as the least right, so 2. The `caller` of `call_ticket` is another list: `caller_as_asker` turns it, nobody copies it. A yes of a person here opens a folder and is never the yes of the owner.
- **No record is refused because of a time.** An `until_us` in the past ends at once.
- **How a driver learns such a number.** `evhost_push` gives none back. But a kind that is an input and also an outlet comes back to the driver after it is stored, with its head; `http.received` does it today. So `opened`, `version_read`, `called` and `done_said` are both.
- **(workspace, edit) names exactly one tree.** Edits count from 1; edit 0 is the version as opened. A move is an edit too.
- **A workspace holds only what its version does not have.** A file that is again as in the version leaves it (`edited.as_version`), and so does a row that the version has already (`row_said.state` 4).
- `wsbook` and `wsedit` lie in one subsystem, so each may read the state of the other, as `nodeplace` reads that of `nodebook`. A step is one input with everything that follows from it, so a judge sees all that stands before it in the log.
- **The record of a decision changes the state, not the wish.** Owners change by `scope_changed`, files by `edit_judged`. So a later program with other limits reads an old log the same way (`docs/architecture.md` 5: recovery folds, it does not decide again).
- **A list of paths** is each path followed by one zero byte, which counts in the length. A path in git can hold a line feed but never a zero byte. A path has 1 to 255 bytes, no leading `/`, no empty, `.` or `..` part.
- **Digests** are SHA-256, 32 bytes. All zero means "none". An empty file has the digest of the empty text, which is not zero. The one exception is another repository (mode 4): its content is the raw id of the commit, filled up with zeros, and its size 0, as in `treerows`.
- `max` in a range is 2^63 - 1 for u64 and i64, else the largest value of the type. "any" is a field without a range. `spare` and every field with the range 0 to 0 are **plain, never reserved**: a range may grow, a role may not.
- **What goes to another program:** `line_seen` and `version_read`, always both (#1754). Their codes have the range to 255; an unknown one is shown as not known, never as good. All other entries stay in this program and keep tight ranges.
- `lib/rt/evcat` checks each range alone. Rules over several fields stand under each entry. `worktree_read.h` checks those in the table under "Reading a record"; the others are for the modules, and the most important of them stand below that table.

## The fields

"Part" says that the field is the length of a text behind the record, in the order of the fields. "max" is 2^63 - 1 for u64 and i64, else the largest
value of the type.

### 0 `worktree.version_read`: 120 bytes

A version is in memory and can be used. Written once for each commit or tree of a project; a restart that reads it again writes nothing, or its number would change.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `bytes` u64 | 0 to max | all contents together | an empty tree; always known |
| 8 | `commit` u8[32] | any | id of the commit, left in the field, the rest 0 | no commit: read by the id of a tree |
| 40 | `tree` u8[32] | any | git's id of the tree, in the same way | never; a reader refuses it |
| 72 | `digest` u8[32] | any | our digest over all rows (`treerows_digest`) | never; a reader refuses it |
| 104 | `project` u32 | 1 to max | | refused |
| 108 | `files` u32 | 0 to 65,536 | rows of the version | an empty tree |
| 112 | `id_bytes` u8 | 20 to 32 | length of both ids: 20 or 32, nothing between | refused |
| 113 | `digest_form` u8 | 1 to 255 | how our digest is made: 1 as `treerows` does it. All digests of a tree on this version have this form. It is not `tree_form`: there `treerows` is 3. Unknown: the digest is not used | refused |
| 114 | `why` u8 | 0 to 255 | later: what it was read for. It goes to another program, so the range is wide from the start; today 0 is written, and an unknown one is shown as not known | not said |
| 115 | `spare` u8[5] | 0 to 0 | | |

### 1 `worktree.opened`: 72 bytes and a text of at most 24,576

A workspace begins. Its number is the workspace. Text: `folders`, `limit`, both lists of paths.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `version` u64 | 1 to max | it begins on this one | refused |
| 8 | `run` u64 | 0 to max | the run of an agent | no run, or not known |
| 16 | `before` u64 | 0 to max | the open workspace whose work goes on here (rules below) | it goes on from nothing |
| 24 | `item.seq` u64 | 0 to max | the piece of work, a key as `nodework_key` | all three 0: no piece of work |
| 32 | `item.cluster` u32 | 0 to max | | with `item.seq` |
| 36 | `item.epoch` u32 | 0 to max | | with `item.seq` |
| 40 | `answer_to` u64 | any | who waits for the answer | nobody waits |
| 48 | `project` u32 | 1 to max | that of the version; another one is refused | refused |
| 52 | `person` u32 | 0 to max | for whom the work is done | not known |
| 56 | `folders_bytes` u16 | 0 to 8,192, part | the folders it wants | no folders |
| 58 | `limit_bytes` u16 | 0 to 16,384, part | the folders of `limit_form` | none |
| 60 | `folders` u8 | 0 to 16 | how many | it only reads |
| 61 | `limits` u8 | 0 to 64 | how many | none |
| 62 | `limit_form` u8 | 0 to 2 | what the task allows later: 1 only below these, 2 everything but these | nobody said it: every further folder needs a person |
| 63 | `run_from` u8 | 0 to 2 | whose number `run` is: 1 `work.seat_given` of the crew, 2 the old runs of the factory | a script, or no run |
| 64 | `caller` u8 | 1 to 2 | 1 a person, 2 a program or an agent | refused |
| 65 | `landing_class` u8 | 0 to 2 | from the task, never from the agent: 1 repair of *latest*, 2 repair for production | usual, also when nobody said it |
| 66 | `may_wait` u8 | 0 to 1 | 1: wait for whoever has a folder | refuse at once |
| 67 | `secret_key` u8 | 0 to 0 | later: number of the key file for the secret | the only key file |
| 68 | `run_epoch` u32 | 0 to max | the `epoch` in the key of the run: after another machine took over the factory the same number can be another run | with `run_from` 0 and 2 |

`item` is all 0 or has no part 0. `limit_form` 0 goes with no limits. `run` is 0 exactly when `run_from` is 0; `run_epoch` is above 0 exactly with `run_from` 1. **A run has at most one open workspace:** the same `run`, `run_from` and `run_epoch` again is refused and names the first one, so an `open` that was sent twice makes one workspace. The limit is for later requests; the folders of `opened` itself come from the task and are not compared with it.

**Work that goes on (`before`).** Nothing of the old workspace is dropped in silence:

1. `before` is an open workspace of the same project, else reason 9. **Its own take-over is done, else reason 17**: before that its files are not all known, and a chain would lose them. The folders asked for hold **every file the old one has changed, deletions too**, else reason 16. In both cases the old workspace stands in `holder`; `workctl` names the files from the state. Rows of shared tables need no folder and always come along.
2. The new one gets its folders only after the old one is closed; until then it waits (reason 1), also when nobody has the folders. So `before` goes only with `may_wait` 1.
3. The old one can go on working while the new one waits. So whoever writes `closed` with `how` 4 compares again before, and does not write it when a file lies outside. **Nor while the waiting folder (see "Secrets and people") still holds a call of the old workspace:** an edit there is confirmed to the agent and not yet in the log.
4. **After `closed` the new workspace becomes what the old one was: the same version, files, rows and digest of the tree.** This is edit 1, all pieces with `made_by` 4. When it was opened on another version than the old one stands on now, `moved` closes this edit, from its own version to that of the old one; `before` in the pieces is then the file in its own version. Nothing is joined, so nothing can clash; `ws move` comes later as an edit of its own.
5. The take-over is done when edit 1 counts. If the old one held no file and no row and stands on the same version, there is no edit 1, and it is done at once. So it is when the old one ends in another way than with `how` 4 and `other` = this workspace: then there is nothing to take over.
6. Until it is done, no other edit is made there, and `wsedit` and `treestore` keep the files of the old one, also over a restart. If edit 1 is refused (reason 10 of `edit_judged`: a file came in between 3 and `closed`), the new one asks for the missing folder and the driver makes edit 1 again. If nobody gives the folder, a person decides: `workctl close` names the files that would be lost.

### 2 `worktree.scope_asked`: 64 bytes and a text of at most 8,192

Somebody wants something changed about folders. Text: `folders`.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `call` u64 | 0 to max | the call it came with | not by a call of the agent |
| 16 | `request` u64 | 0 to max | with `what` 3, 4, 5: the `opened` or `scope_asked` it is about | with 1 and 2 |
| 24 | `until_us` i64 | 0 to max | wait until then, microseconds since 1970 | no end: until it is given, withdrawn or closed |
| 32 | `answer_to` u64 | any | who waits for the answer | nobody waits |
| 40 | `settled` u64 | 0 to max | the number of `ask.settled` | none: said directly |
| 48 | `person` u32 | 0 to max | who said it | the agent of the workspace |
| 52 | `folders_bytes` u16 | 0 to 8,192, part | | with 3, 4, 5: the folders of the request |
| 54 | `folders` u8 | 0 to 16 | how many | the same |
| 55 | `what` u8 | 1 to 5 | 1 wants, 2 gives back, 3 withdraws a request, 4 a person says yes to it, 5 a person says no | refused |
| 56 | `may_wait` u8 | 0 to 1 | 1: wait, for whoever has a folder and also for the word of a person | refuse at once, with reason 1 or 2; no person is asked |
| 57 | `spare` u8[7] | 0 to 0 | | |

`what` 4 and 5 need `person`. Only a link or `workctl` writes them, never a word of an agent. 1, 2 and 3 come from `wswords` or from `workctl`.
**Only good paths are asked for.** Whoever writes a `scope_asked` or an `opened` calls `worktree_paths_hold` before; when it says no, the word fails and nothing is stored. If such a record is in the log all the same, `wsbook` refuses it with reason 7, so that nobody waits for ever, and no folder changes.
**A word about a request that no longer waits** (3, 4 or 5; it was given, refused, withdrawn, its time is over, or it never was one of this workspace) **changes nothing.** It is answered by `scope_changed` 2 with reason 15 and its own number in `request`, so the person hears it and the old request keeps its one end. A late yes opens no folder: the agent has to ask again. After a yes in time somebody else may still have the folder; then the request waits on, `scope_changed` 3 with reason 1.
**When the request of an `opened` ends without its folders** (withdrawn with 3, a no with 5, or refused), `wsbook` writes `closed` with `how` 3 in the same step: no workspace stays open without having begun.
**Only a folder that it owns by this name can be given back**, else reason 18. A wanted folder that lies in one it owns is given and changes nothing; a wider one takes the place of those below it.

### 3 `worktree.scope_changed`: 56 bytes and a text of at most 8,192

What became of a request. **Only this event changes who owns a folder**, besides `closed`, which frees all. Text: `folders`, those this record is about.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `request` u64 | 1 to max | the `opened` or `scope_asked` it answers; after a yes or no the request that waited, with reason 15 the late word itself | refused |
| 16 | `holder` u64 | 0 to max | the workspace in the way; its run and since when follow from it | nobody |
| 24 | `answer_to` u64 | any | from the request | nobody waits |
| 32 | `settled` u64 | 0 to max | from the word of a person | no question was asked |
| 40 | `person` u32 | 0 to max | who said yes or no | no person: a rule decided |
| 44 | `folders_bytes` u16 | 0 to 8,192, part | | no folder |
| 46 | `folders` u8 | 0 to 16 | how many | no folder |
| 47 | `owned` u8 | 0 to 16 | how many it owns after this | none |
| 48 | `what` u8 | 1 to 5 | 1 given, 2 refused, 3 waits, 4 given back, 5 withdrawn | refused |
| 49 | `reason` u8 | 0 to 18 | list below | nothing to explain |
| 50 | `hinders` u8 | 0 to 16 | which folder of the text is in the way, from 1; the first one | none, or not one folder alone; always with reason 7 |
| 51 | `spare` u8[5] | 0 to 0 | | |

`reason`: 1 somebody has it, 2 outside of what the task allows, a person must say, 3 a closed folder, 4 two wait for each other, 5 too many wait, 6 too many folders, 7 no good path, 8 a person said no, 9 workspace closed or not known, 10 its own changes lie there, 11 no room for a workspace, 12 the time is over, 13 this run has a workspace (`holder`), 14 the version is not known, 15 this request no longer waits, 16 work of `before` (`holder`) lies outside of these folders, 17 the take-over of `before` (`holder`) is not done yet, 18 it does not own this folder.
**Reason 7 names no folder:** the text is empty, `folders` and `hinders` are 0, and it goes only with `what` 2. A path that is not good is never repeated; it stands in the record that `request` names.
A request is given whole or not at all. `opened` with no folders is answered too. **Freed by `closed`:** no `scope_changed` for the old owner, one for each request that can go now, in the same step.

### 4 `worktree.edited`: 184 bytes and a text of at most 61,735

One file of one edit. Text: `path`, `text` (the new bytes). An edit is all pieces with one number; its last record closes it.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 1 to max | the last edit that counts, plus 1 | refused |
| 16 | `call` u64 | 0 to max | the call that made it | made while opening, no call |
| 24 | `place` u32 | 0 to 16,777,216 | where the change begins in the old file | at the beginning |
| 28 | `removed` u32 | 0 to 16,777,216 | old bytes taken out there | none |
| 32 | `added` u32 | 0 to 16,777,216 | new bytes put there, whole number | none |
| 36 | `size` u32 | 0 to 16,777,216 | size of the file afterwards | empty or gone: `mode` tells |
| 40 | `before` u8[32] | any | digest of the file before | it was not there |
| 72 | `after` u8[32] | any | digest of the file after | it is gone, or a secret was found (`taken_out`): `mode` tells |
| 104 | `blob` u8[32] | any | the new bytes as a blob, when `added` is above 61,440 | they stand in the text |
| 136 | `digest` u8[32] | any | the whole tree after the edit; the one before it, when something was taken out of the edit | not the last piece |
| 168 | `path_bytes` u16 | 1 to 255, part | | refused |
| 170 | `text_bytes` u16 | 0 to 61,440, part | `added`; 0 with a blob or with `taken_out` | |
| 172 | `piece` u16 | 1 to 4,096 | from 1, without a gap | refused |
| 174 | `last` u8 | 0 to 1 | 1: closes the edit | more comes |
| 175 | `mode` u8 | 0 to 4 | 1 plain, 2 executable, 3 link, 4 other repository | the file is gone |
| 176 | `mode_before` u8 | 0 to 4 | the same | it was not there |
| 177 | `made_by` u8 | 1 to 4 | 1 a word of ours, 2 a script in the box, 3 `ws move`, 4 taken over from `before`, only in edit 1 | refused |
| 178 | `seal` u8 | 0 to 0 | later: version of the key that sealed the text | plain |
| 179 | `as_version` u8 | 0 to 1 | 1: the file is now as in the version the workspace stands on after this edit, so it leaves the workspace | the version has another one |
| 180 | `taken_out` u8 | 0 to 1 | 1: a secret was found, so there is no text, no blob and no `after`; `place`, `removed`, `added` and `size` stay | nothing found |
| 181 | `spare` u8[3] | 0 to 0 | | |

- Write, delete and change of mode need no field: `mode` 0 is a delete, equal digests with other modes are a change of mode. A path stands in one piece of an edit at most.
- **A piece of an edit that `moved` closes never has `last`**, else the edit would count on the old version. One record shows it with `made_by` 3, and with `made_by` 4 when nothing changed in the file (`mode` = `mode_before` and `before` = `after`, or both 0): only a take-over on another version has such a piece.
- A file that was not there, and another repository, had no bytes: `place` and `removed` are 0.
- `digest` is there exactly when `last` is 1. `before` is 0 exactly when `mode_before` is 0, the same for `after` and `mode`, but `after` is also 0 with `taken_out` 1. For mode 4 the digest is made as `treerows` does it, and both READMEs must say the same.
- **Both are 0 in two cases only.** `made_by` 3 with `as_version` 1: deleted here, and now gone in the version too. `made_by` 4 with `as_version` 0, in a take-over that `moved` closes: the old workspace deleted a file that this one's own version never had. For the same reason a piece of such a take-over may have `before` = `after`: the old one had set a file back to what our own version says.
- **`taken_out` 1 leaves no digest of what was found:** a short content can be guessed from its hash. So `after` is 0, and the record that closes the edit, its last piece or `moved`, has the digest of the tree before the edit. That tree stays, because the edit is refused. Only a file that has bytes afterwards can have `taken_out`.
- **Equal digests mean that no byte changed:** `removed` and `added` are 0, whoever made the piece. A piece with `taken_out` tells no digest and is not compared.
- **`as_version`** compares content and mode, without the rows of shared tables. Only `treestore` can say it, because only it holds the version. Without it a change that was taken back would hold its folder for ever (`scope_changed` reason 10). `wsedit` can check one half: for a file it does not hold, outside of a move and of a take-over, `as_version` is 1 exactly when digest and mode stay the same (else reason 9).
- **In a move** each own file that equals the new version gets such a piece, also when its content did not change: `before` = `after`, nothing removed, nothing added, `place` 0.
- **Piece 1 throws away what an earlier, unfinished edit of this workspace left; `moved` with `pieces` 0 does the same,** since no piece 1 comes before it. The fold and `treestore` at the start both do so. Without `piece` a file of a cut-off call would slip into the next one.
- Pieces of one workspace never mix: the driver finishes one edit before it begins the next.

### 5 `worktree.row_said`: 80 bytes and a text of at most 8,742

One row in a shared table, a piece of an edit like `edited`. Text: `path`, `key`, `old`, `new`.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 1 to max | as in `edited` | refused |
| 16 | `call` u64 | 0 to max | as in `edited` | no call |
| 24 | `digest` u8[32] | any | as in `edited` | not the last piece |
| 56 | `row` u32 | 1 to max | number of the row in this workspace, from 1, never again | refused |
| 60 | `path_bytes` u16 | 1 to 255, part | the table | refused |
| 62 | `key_bytes` u16 | 0 to 255, part | the list in it | the kind has none |
| 64 | `old_bytes` u16 | 0 to 4,096, part | | the kind has none |
| 66 | `new_bytes` u16 | 0 to 4,096, part | | the kind has none |
| 68 | `piece` u16 | 1 to 4,096 | counted together with the files of the edit | refused |
| 70 | `last` u8 | 0 to 1 | 1: closes the edit | more comes |
| 71 | `kind` u8 | 1 to 4 | 1 end, 2 list, 3 swap, 4 drop: the numbers of `lib/fmt/rowedit` | refused |
| 72 | `state` u8 | 1 to 4 | 1 said, 2 taken back, 3 no longer fits after a move, 4 the table has it already | refused |
| 73 | `code` u8 | 0 to 8 | what `rowedit` answered, its numbers | it was not asked |
| 74 | `seal` u8 | 0 to 0 | as in `edited` | plain |
| 75 | `taken_out` u8 | 0 to 1 | 1: a secret was found; key, old and new are left out | nothing found |
| 76 | `spare` u8[4] | 0 to 0 | | |

The rows are laid on the files last, in the order of `row`. So `before`, `after` and `files` elsewhere are those **without** rows, and only `digest` of the tree is with them. An agent that says a row again gives it a new number.

**A move asks `rowedit` about every row that stands**, in their order, on the table of the new version. The answer decides (its codes). A `moved` that closes a take-over does not ask: the rows come as the old workspace had them, with `state` 1 and `code` 0.
**Rows that build on each other** (the `old` of one is the `new` of an earlier one of this workspace, in the same table) **are asked as one:** the first `old` and the last `new`. The answer holds for each of them. So rows get the same rule as files: what landed as we offered it is no clash. Asked one by one, a swap "a" to "b" and then "b" to "c" would lose the first row with code 6 after its own landing. If nothing is left of them together (a row said and dropped again), that is code 2.

| `code` | Record in the move | The row |
|---|---|---|
| 1 changed | none | stays |
| 2 is so already | `state` 4 | leaves the workspace: somebody landed the same, or it landed itself. Not counted in `rows_lost` |
| 3 to 7 | `state` 3 | leaves the workspace, counted in `rows_lost` |
| 8 no room | none | the move ends with an error, nothing is stored |

Without `state` 4 the row would stay. When somebody takes it out of the table later, the next move would put it in again without a word. A row that gets code 2 at the moment it is said is stored with `state` 4 too: it has a number and its texts, and `rows` stays. Any other code but 1 fails the word, and nothing is stored. With `state` 2 and 3, and with 4 in a move, only the path stands behind it; `row` says which one. `state` 3, and 4 without its texts, come only in a move, so they never have `last`; with `taken_out` the texts say nothing, and `last` may be there.

### 6 `worktree.moved`: 96 bytes

The workspace stands on another version. **It is always the last record of an edit**, also when no file changed on both sides; the files and rows that the move changed stand before it with the same `edit` and `made_by` 3 (4 when it closes a take-over), none of them with `last`.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `from_version` u64 | 1 to max | | refused |
| 16 | `to_version` u64 | 1 to max | may be older | refused |
| 24 | `edit` u64 | 1 to max | the last edit that counts, plus 1 | refused |
| 32 | `call` u64 | 0 to max | | not by a call |
| 40 | `digest` u8[32] | any | the whole tree after the move; the one before the edit, when something was taken out of the edit | never; a reader refuses it |
| 72 | `both_changed` u32 | 0 to 65,536 | files that both sides had changed | none |
| 76 | `clashes` u32 | 0 to 65,536 | of these, files with marks left in them | no marks left; `chosen` tells whether all were joined |
| 80 | `taken` u32 | 0 to 65,536 | files that only the others had changed. A shared table counts here when they changed it, also when rows of ours stand in it: our rows are not files. What came from our own landing does not count | none; always 0 in a take-over, where nothing is joined |
| 84 | `pieces` u16 | 0 to 4,096 | records of this edit before this one | only the version changed; what a cut-off edit left is thrown away |
| 86 | `rows_lost` u8 | 0 to 16 | rows that no longer fit (`state` 3) | none |
| 87 | `results` u8 | 0 to 2 | 1 the results before stay right, 2 they do not | not known: ask again |
| 88 | `chosen` u32 | 0 to 65,536 | of `both_changed`, files that could not be joined and where the agent said which side stays | none |
| 92 | `spare` u32 | 0 to 0 | | |

`clashes` and `chosen` together are at most `both_changed`. A move to the version it stands on is not stored.
**A file that the new version holds exactly as this workspace had offered it** was changed only by us: ours stays, and it is not in `both_changed`. Otherwise an agent that goes on after its offer landed would clash with itself.
**A file that cannot be joined and has no place for marks** (one side deleted it, a binary file, a link, another repository, a file on one side where the other has a folder; the last counts once, with the path of our file): **no `moved` is stored while such a file is undecided.** `ws move` changes nothing, names these files and ends with an error; the agent says for each one which side stays, in the next `ws move`. So nothing is open over a restart, `ws done` before it offers the work on the old version, and no side is dropped without a word. The decision stands in the text of `called`, its result in the pieces, its number in `chosen`.

### 7 `worktree.edit_judged`: 80 bytes

Whether an edit counts. Exactly one for each record that closes an edit, in the same step.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 1 to max | from the closing record | refused |
| 16 | `call` u64 | 0 to max | from the closing record | no call |
| 24 | `version` u64 | 0 to max | the workspace stands on this after it | the workspace is not known |
| 32 | `digest` u8[32] | any | the whole tree | refused, `result` 2 |
| 64 | `files` u32 | 0 to 65,536 | files the workspace holds on top of its version | none |
| 68 | `rows` u16 | 0 to 256 | rows that stand | none |
| 70 | `piece` u16 | 0 to 4,096 | the first piece at fault | none, or not one alone |
| 72 | `result` u8 | 1 to 2 | 1 counts, 2 refused: nothing changed | refused |
| 73 | `reason` u8 | 0 to 11 | list below | it counts |
| 74 | `same` u8 | 0 to 1 | 1: the tree is the one before, no build | another tree |
| 75 | `spare` u8[5] | 0 to 0 | | |

`reason`: 1 `before` is not what stands there, 2 too many files, 3 too many rows, 4 a piece is missing, 5 not the next edit, 6 workspace closed or not known, 7 version not known, 8 the workspace is stopped, 9 fields that contradict each other, 10 outside of its folders, 11 a secret was found (`taken_out`). When several fit, the smallest stands.
**Reason 10 is judged when the edit closes,** from the state of `wsbook` at that moment, for the path of every `edited`; rows of shared tables need no folder. The driver has asked before it pushed, but a folder can be given back by another call in between, and then it may already belong to somebody else.

### 8 `worktree.fitted`: 80 bytes and a text of at most 4,096

Would this change fit on that version? The answer to `buildwork.fit_wanted`. Text: `paths`, the first files in conflict; a shared table with a lost row is one of them.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 0 to max | | before the first edit |
| 16 | `version` u64 | 1 to max | | refused |
| 24 | `wanted` u64 | 1 to max | number of the `fit_wanted` | refused |
| 32 | `digest` u8[32] | any | the tree "this change on that version" | `result` is not 1 |
| 64 | `clashes` u32 | 0 to 65,536 | files in conflict, all of them, also those that cannot be joined (see `moved`) | none; with `result` 3 not known |
| 68 | `paths_bytes` u16 | 0 to 4,096, part | | none |
| 70 | `paths` u8 | 0 to 16 | how many stand here | none |
| 71 | `result` u8 | 1 to 3 | 1 fits, 2 clashes, 3 cannot say | refused |
| 72 | `rows_lost` u8 | 0 to 16 | rows that would no longer fit (code 3 to 7, as in a move); alone they make a clash too | none |
| 73 | `reason` u8 | 0 to 4 | for 3: 1 the version is not held, 2 there is a newer edit, 3 the joining program failed, 4 it took too long | not needed |
| 74 | `spare` u8[6] | 0 to 0 | | |

### 9 `worktree.called`: 112 bytes and a text of at most 8,232

A command of an agent. It is safe before it begins (see "Secrets and people"). Text: `text`, the first 8 KiB, never cut inside a character.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `number` u64 | 1 to max | the client's own number, counted up from a random place, so that a new container does not begin at an old one | refused |
| 16 | `edit` u64 | 0 to max | the last edit that counts before this record | before the first edit |
| 24 | `command_digest` u8[32] | any | of the whole command; names the blob when it is longer than the text | never; a reader refuses it |
| 56 | `input_digest` u8[32] | any | of what came on standard input; it is not stored | no input |
| 88 | `command_bytes` u32 | 1 to 65,536 | whole length | refused |
| 92 | `input_bytes` u32 | 0 to 8,388,608 | | no input |
| 96 | `hidden` u32 | 0 to 65,536 | bytes replaced by `*` because they were a secret, or stood in a line with one | nothing was hidden |
| 100 | `text_bytes` u16 | 1 to 8,192, part | | refused |
| 102 | `seal` u8 | 0 to 0 | as in `edited` | plain |
| 103 | `way` u8 | 0 to 0 | later: line, MCP | not said |
| 104 | `late` u8 | 0 to 1 | 1: its answer had left before this record was written, or the record was written only after a restart, when nobody waits any more. `tellbook` tells nothing with this call, the news go with the next one | the answer still waits for the news |
| 105 | `spare` u8[7] | 0 to 255 | bytes 0 to 2 stay 0. Bytes 3 to 6, the lowest first: milliseconds from the beginning of the command to this record | not said; not known is all ones in bytes 3 to 6 |

**When it began.** The record is written after the look for secrets, so its time can be an hour later than the command. `worktree_call_began` takes the time of the record and gives that of the beginning. It says "not known" for 0, for all ones, when one of the other three bytes is not 0, and when the beginning would lie before 1970. A writer that knows the time writes at least 1, and all ones for 2^32 - 1 ms or more.
**The same call** is the same `number` with the same two digests. A known number with other digests is refused, or a new command would hear "done" and never run. The stored `command_digest` is that after hiding, so before it refuses the door looks for secrets in the new command too.
Text, digest, length and blob are all those of the command **after** hiding. A command of up to 8,192 bytes stands whole in the text.

### 10 `worktree.answered`: 88 bytes

The end of a call. Every `called` gets exactly one.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `call` u64 | 1 to max | the `called` | refused |
| 16 | `edit` u64 | 0 to max | the last edit of this call that counts | none of its edits counts, or it made none |
| 24 | `digest` u8[32] | any | of the answer, both streams one after the other, **without the build news behind it** | none was made |
| 56 | `milliseconds` u32 | 0 to max | from the beginning to the end | under 1; not known is all ones |
| 60 | `waited_ms` u32 | 0 to max | of these, waiting for a build or a turn | none; not known is all ones |
| 64 | `bytes` u32 | 0 to max | whole length, also of what was left out | empty |
| 68 | `lines` u32 | 0 to max | the same | empty |
| 72 | `code` i32 | any | exit code; counts only with `end` 1 | success, when `end` is 1 |
| 76 | `end` u8 | 1 to 5 | 1 ended, 2 cut off by a stop of the service, 3 time over, 4 refused before it began, 5 the client went away | refused |
| 77 | `where` u8 | 0 to 2 | 1 our words, 2 the box | not known: cut off or refused |
| 78 | `cut` u8 | 0 to 1 | 1: more than 64 KiB, the middle was left out | whole |
| 79 | `changed` u8 | 0 to 31 | what it left, bits added up, list below | nothing: it only looked, or it was refused or cut off before |
| 80 | `kept` u8 | 0 to 1 | 1: the answer is a blob under `digest` | not stored |
| 81 | `spare_byte` u8[3] | 0 to 0 | | |
| 84 | `spare` u32 | 0 to 0 | | |

**`changed` says what is stored, not that the line ran to its end:** 1 an edit that counts, 2 a word about folders (`scope_asked`), 4 `done_said`, 8 something in another catalog, 16 one of its edits was a move (then 1 too). `edit` is not 0 exactly when bit 1 is there.
At the start the door writes the missing `answered` from **every** record that carries this `call`: `edit_judged` with `result` 1, `scope_asked`, `done_said`. `wsbook` folds them for its last 8 calls. Bit 8 cannot be seen from here; after a stop it is missing, and the question is asked once more. That costs nothing: the same question has the same key (R12).

### 11 `worktree.done_said`: 32 bytes and a text of at most 12,328

The agent says it is finished. Its number names the offer. **The time in the commit is the head time of the `edit_judged` of `edit`,** not that of this record: a second `ws done` with the same message then gives the same commit id, as #1413 wants. Text: `message`, `folders` (named as "will break"). `treeoffer` writes each of them as one line `Landing-breaks: PATH` into the newest commit of the offer, at most 32, in this order; they are no push options (#1310, #1413). So a path with a line feed cannot be named here: `ws done` refuses it.
**The commit holds the tree of `edit`,** also when a later edit counts already; after a stop `treestore` makes this tree again from the log. A newer `done_said`, or `closed`, ends an older one that has no end yet: at a start only the newest of an open workspace is offered.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 0 to max | finished with this edit | nothing changed: the offer says so |
| 16 | `call` u64 | 0 to max | | not by a call |
| 24 | `message_bytes` u16 | 0 to 4,096, part | | the agent gave no message |
| 26 | `folders_bytes` u16 | 0 to 8,192, part | | none |
| 28 | `folders` u8 | 0 to 32 | how many | nothing will break |
| 29 | `seal` u8 | 0 to 0 | as in `edited` | plain |
| 30 | `spare` u8[2] | 0 to 0 | | |

### 12 `worktree.offered`: 72 bytes and a text of at most 512

What became of a `done_said`. Text: `reason`, one line. With a find it is the path, `:` and the line, so 261 bytes and more; the landing order gives up to 200.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 0 to max | from `done_said` | the same |
| 16 | `done` u64 | 1 to max | the `done_said`: one edit can have two | refused |
| 24 | `change` u64 | 0 to max | the number the landing order gave | not known |
| 32 | `commit` u8[32] | any | as in `version_read` | no commit was made |
| 64 | `reason_bytes` u16 | 0 to 512, part | why not, never the text of a secret | nothing to explain |
| 66 | `id_bytes` u8 | 0 to 32 | 20 or 32 | no commit |
| 67 | `result` u8 | 1 to 7 | 1 taken, 2 refused by the landing order, 3 a secret was found, 4 nothing changed, 5 marks of a move are left, 6 not possible now, 7 pushed and no answer heard | refused |
| 68 | `change_version` u32 | 0 to max | the version of `change` that this offer became. Without it nobody could say which of two offers landed | with `change` |

1 to 5 end a `done_said`. After 6 and 7 the driver tries again; the same commit id makes a second push harmless.

### 13 `worktree.line_seen`: 32 bytes

The tree has read where a line stands. Nobody decides here.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `version` u64 | 1 to max | read before this record | refused |
| 8 | `landing` u64 | 0 to max | number of the landing, in the log of the landing order | not known: read from a branch, or moved from outside |
| 16 | `project` u32 | 1 to max | | refused |
| 20 | `line` u8 | 1 to 255 | 1 *latest*, 2 *good* | refused |
| 21 | `source` u8 | 1 to 255 | 1 the landing order, 2 a branch of the mirror | refused |
| 22 | `doubted` u8 | 0 to 255 | 1: its proof was withdrawn; the same version comes again with 0 when it is proven anew | not doubted, as far as `source` tells. A branch never tells. Unknown counts as doubted |
| 23 | `spare_byte` u8 | 0 to 0 | | |
| 24 | `spare` u32[2] | 0 to 0 | | |

### 14 `worktree.closed`: 40 bytes

A workspace ends. Exactly one for each `opened`; a second one changes nothing. It frees all folders and ends all waiting requests.
**Landed (`how` 1):** the daemon hears `landing.landed`, reads the lines `Landing-change:` of its commits in the mirror (`landmark`, #1309) and finds the `offered` with this change and version. It closes only when `offered.edit` is the last edit **and the waiting folder holds nothing for this workspace**; otherwise the workspace stays open, or a confirmed edit would be lost: edit 4 is offered, edit 5 is answered and still waits for the look, edit 4 lands. Then the log says that 4 is the last one. The daemon looks again when the folder is empty. Without our landing order `workctl` closes.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 0 to max | the last edit that counts | it never had one |
| 16 | `landing` u64 | 0 to max | with `how` 1: the landing | not known |
| 24 | `other` u64 | 0 to max | with 3 the workspace in the way, with 4 the one that goes on | none |
| 32 | `person` u32 | 0 to max | who closed it. Always 0 with `how` 3: `wsbook` closes by a rule, and a person who said no stands in `scope_changed` | no person |
| 36 | `how` u8 | 1 to 4 | 1 landed, 2 given up, 3 not opened, 4 goes on in another one | refused |
| 37 | `spare` u8[3] | 0 to 0 | | |

### 15 `worktree.quiet`: 24 bytes

No call for 24 hours (a setting). Nothing is closed by it.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `since_us` i64 | 1 to max | time of the last call, or of the opening. With the workspace it names this silence | refused |
| 16 | `state` u8 | 1 to 2 | 1 begins, 2 over: a call came or it was closed | refused |
| 17 | `spare` u8[7] | 0 to 0 | | |

### 16 `worktree.stopped`: 56 bytes

The driver cannot make the files of a workspace again, so nobody writes or builds there. Never a guess.

| At | Field | Range | Meaning | 0, and not known |
|---|---|---|---|---|
| 0 | `workspace` u64 | 1 to max | | refused |
| 8 | `edit` u64 | 0 to max | where it was found | in the version itself |
| 16 | `digest` u8[32] | any | what was computed instead | nothing could be computed |
| 48 | `piece` u16 | 0 to 4,096 | | not one piece |
| 50 | `what` u8 | 1 to 4 | 1 a content is missing, 2 a blob is missing, 3 the digest of a file is another one, 4 that of the tree | refused |
| 51 | `state` u8 | 1 to 2 | 1 stopped, 2 goes on again | refused |
| 52 | `spare` u32 | 0 to 0 | | |

Written when it changes, not at every start: the state remembers it.

### Silence and repeats

| Silence | Means |
|---|---|
| A request that waits | It waits until `until_us`; then `scope_changed` 5 with reason 12, and a later yes changes nothing (reason 15). Without an end: until `closed`. **Silence is never a yes**, also not of a person |
| No call for 24 hours | `quiet`. Never closed by itself, folders stay taken |
| No answer to a call | Perhaps not stored. The client asks again with the same `number` |
| No `offered` 1 to 5 after `done_said` | `treeoffer` does it at the next start, if it is the newest of an open workspace |
| No `fitted` | After its own time `editwatch` asks again |

| Repeat or restart | What holds |
|---|---|
| The same call while it runs | Nothing is stored; the client waits for the one answer |
| The same call after an end with `changed` 0 | It begins again as a new `called`: this time it may change something, and that needs its own call |
| The same after another `changed`, `end` 1 | "done", with what is stored; nothing is done twice |
| The same after another `changed`, `end` 2, 3 or 5 | Nothing runs. The answer names what is stored ("edit 2") and what of the own words is not (`ws done`, `ws move`, `ws scope`), and says that the rest has to be sent as a new command |
| A stop during a call | What the waiting folder has is written. When it also has the end of the call, the answer had been made: `answered` with `end` 1, its `code` and lengths. Else the door writes `end` 2. In both cases `edit` and `changed` are what the records show |
| A stop inside a move or a take-over | No closing record: nothing counts. The next piece 1, or a `moved` without pieces, throws the rest away. A take-over is made again from the files of the old workspace |
| A stop between closing record and `edit_judged` | Cannot happen: one step, stored whole |
| `opened` twice | One run, one workspace (reason 13). Without a run: two workspaces, and `answer_to` finds the right one |
| A yes, a no or a withdrawal for a request that has ended | `scope_changed` 2, reason 15; no folder changes |
| `line_seen`, `version_read`, `closed`, `scope_changed` twice | The second one changes nothing |

**Several writers.** Each event has one writer, but for two. `scope_asked`: `wswords` writes `what` 1, 2 and 3 for the agent, `workctl` all five for a person, the link that brings the word of a person only 4 and 5. `closed`: `wsbook` writes only `how` 3, the others never do. `edited` and `row_said` have one too: `treestore` alone pushes, `treemove` hands its pieces to it. Two callers in one workspace: the driver takes one edit after the other; if it fails to, `edit_judged` says 5. One gives a folder back while the other writes there: the order in the log decides, and the edit that closes later gets reason 10. Two requests for one folder: the order in the log decides. Two machines: one log has one writer (`rt.writer`, resilience-1). A call of a run of an older term is refused at the door, by the sign-in of the run (#1529).

### Secrets and people

No secret is in an event or a blob (`docs/architecture.md` 9.6). A finished tool looks before anything is stored, and no agent waits for the look:

1. The door writes the whole call into the **waiting folder** on the disk, outside of the log: the command before it begins, its edits and how it ended
   before the answer leaves. "Stored" for an agent means: in the waiting folder or in the log.
2. Behind the answer comes the look, then the records, one call after the other for each workspace. Then the file of the call is deleted. After a stop
   the daemon first reads the waiting folder and writes what the log does not have.
3. `ws done`, `ws scope` and `ws move` do wait, until everything before them and their own record are in the log.

| Find in | What happens |
|---|---|
| `edited`, `row_said` | `taken_out` is 1, and there is no text and no blob. `edited` keeps the lengths and the digest `before`, `row_said` only the path; the record that closes the edit (its last piece or `moved`) has the digest of the tree before it. The edit is refused with reason 11 |
| `called` | each line with a find becomes `*`, counted in `hidden`; length and digest are those of the text as it is stored |
| message of `done_said` | `ws done` ends with an error, and nothing is stored |
| an answer | `kept` stays 0. `bytes` and `digest` are still those of the whole answer |

**Not settled yet:** these can still come from bytes with the secret, and a short secret can be guessed from them:

1. `input_digest` of the call;
2. `digest` of the answer: a reader refuses an answer with bytes and no digest;
3. `before` of a later edit of the same file;
4. the digest of the tree of an edit that was made on top before the look was done;
5. `commit` of `offered` with `result` 3, when the commit was already made: its id is a hash over the files.

- **People are numbers.** `person` stands in `opened`, `scope_asked`, `scope_changed` and `closed`; the name lies elsewhere under its own key, so nothing
  has to change here when somebody is erased. A message and a reason never hold a name or an address.
- `seal` in four entries is 0 today. The longest texts of these four have 40 bytes of room for a seal.
- Nothing is deleted.

## What is written on what

The tree and the builds run as one system, and `lib/rt/evplan` refuses an application in which a kind can lead back to itself through handlers. So one
table is the promise of both, and it stands once: in the README of `lib/mod/buildwork/catalog`, under the same heading. For the tree it says:
`opened` and `scope_asked` lead to `closed`, `closed` to `scope_changed`, and on `scope_changed`, `quiet` and `edit_judged` nobody writes a kind of
`worktree`.

## Reading a record (`worktree_read.h`, target `:read`)

| Function | Answer |
|---|---|
| `worktree_texts_read` | the texts behind a record of this catalog, in the order of its fields: `parts[WORKTREE_EDITED_PATH]`. False and nothing when the lengths do not fit. It says yes to exactly the lengths that `evcat_layout` accepts |
| `worktree_path_holds` | whether a path is a good one; it asks `treerows_path_ok` |
| `worktree_path_next` | cuts the next path off a list; false at the end, or when the zero byte is missing. What is then left in the list is what does not belong to it |
| `worktree_paths_hold` | whether a list has exactly so many paths, all good, each with its zero byte |
| `worktree_call_began` | the time at which a command began, from the time of its record; false and nothing when it is not known |
| `worktree_command_is_cut` | whether a command is longer than 8,192 bytes, so that only its beginning stands in the text and the whole lies in the blob `command_digest` |
| `worktree_record_holds` | whether the fields of a record fit together; false also for wrong lengths and for an entry of another catalog |

`worktree_record_holds` reads no range (`evcat_values` does) and no state. These rules it knows:

| Entry | It holds when |
|---|---|
| `version_read` | both ids are 20 or 32 bytes, the rest of their field is 0; there is a tree and a digest |
| `opened` | the key of the item is whole or empty; `run` with `run_from`, `run_epoch` exactly with `run_from` 1; `before` only with `may_wait`; no limits with `limit_form` 0; both lists as counted |
| `scope_asked` | `what` 1 and 2 have folders and no `request`, 3 to 5 a `request` and no folders; 4 and 5 have a person; the list as counted |
| `scope_changed` | 2 and 3 have a reason; reasons 7 and 15 only with 2, and 7 without folders; `hinders` is one of the folders; the list as counted |
| `edited` | `digest` exactly on the last piece; no `last` with `made_by` 3, nor with 4 when the file did not change; `before` with `mode_before`, `after` with `mode`, and no `after` with `taken_out`; both modes 0 only in the two cases above; no size when it is gone or another repository, no `place` and no `removed` when it was so before; no `removed` and no `added` when `before` = `after`, with `made_by` 3 no `place` either; the new bytes end inside of the file; they stand in the text up to 61,440, above in a blob, and nowhere with `taken_out`, which only a file with bytes has; a take-over is edit 1; a good path |
| `row_said` | `digest` exactly on the last piece; no `last` with `state` 3, nor with 4 without texts, but for `taken_out`; the texts that its kind has, but none with `state` 2 and 3 or with `taken_out`, and with `state` 4 these texts or none; `code` 0 or 1 with `state` 1, 3 to 7 with 3, 2 with 4; a good path |
| `moved` | another version; a digest; `clashes` and `chosen` together at most `both_changed` |
| `edit_judged` | counts: a digest, a version, no reason, no piece at fault. Refused: a reason, no digest, not `same` |
| `fitted` | fits: a digest, nothing in conflict. Clashes: a file or a row. Cannot say: a reason, and no other has one. The list as counted |
| `called` | a digest; the input has length and digest or neither; not more hidden than there is; the text is the whole command, or of a longer one 8,189 to 8,192 bytes (a character is never cut); the first three bytes of `spare` are 0 |
| `answered` | `edit` exactly with bit 1 of `changed`; bit 16 only with bit 1; refused before it began: nothing left; bytes or `kept` only with a digest |
| `done_said` | the list as counted, no path with a line feed |
| `offered` | the commit has 20 or 32 bytes, or there is none; `change` with `change_version`; taken only with a commit; a reason of one line |
| `closed` | `landing` only with `how` 1; `other` only with 3 and 4, and always with 4 |
| `line_seen`, `quiet`, `stopped` | always |

A rule that is not in the table is not checked here. What needs the state or another record is for the modules, above all: the next edit, a missing
piece, a path that stands twice in an edit, `pieces` of `moved`, `project` of `opened` against that of its version, a folder that belongs to somebody,
`as_version` of a file that is not in the workspace, a request that no longer waits. A `state` 2 of a row may have any code. Two breaches of "none of them with `last`" are left to `wsedit`,
because one record does not show them: a `row_said` with `last` behind the pieces of a move, and a changed file or a row that closes a take-over on
another version. Both get reason 9 of `edit_judged`.

## The two books (targets `:wsbook_book`, `:wsedit_book`)

A driver and a module of another subsystem may use only this folder, not a module. So the form of the states of `wsbook` and `wsedit`, and the pure
functions over them, will lie here, as `nodebook_book.h` does in `lib/mod/nodework/catalog`. Both are empty now but for the header; the module's own
issue fills them.

## What differs from the issue

Issue #1139 counted its sizes from the first fields. The layout decided later wins, and with it the table below.

| Entry | In the issue | Here |
|---|---|---|
| `version_read` | 80 | 120 |
| `opened` | 40 and folders | 72, folders and the limit |
| `scope_changed` | 24 and folders | 56 and folders |
| `edited` | 168, with path and bytes at most 60 KiB | 184; the new bytes alone have up to 61,440 |
| `row_said` | 56, texts at most 4 KiB | 80, each of the two texts at most 4,096 |
| `moved` | 72 | 96 |
| `fitted` | 64 | 80 and paths |
| `called` | 96 | 112 |
| `answered` | 64 | 88 |
| `done_said` | 24 | 32 |
| `offered` | 56 | 72 and a reason |
| `line_seen` | 24 | 32 |
| `closed` | 16 | 40 |
| `scope_asked`, `edit_judged`, `quiet`, `stopped` | not there | new |

The issue wants the test of the largest edit red "with a tail that is one byte longer". There is room for that byte, so such a change shows nothing. The
proof is a change of `WORKTREE_EDITED_TAIL_MOST` in `worktree_catalog.h`: the largest edit is then no longer a valid record.

## Later

Fields that can grow without a new entry: `why`, `digest_form`, `secret_key`, `way`, `seal`, one more bit of `changed`, new choices at the end of a list, and
the `spare` bytes in 15 of the 17 entries. A new entry comes at the end when somebody writes it: another run in the same workspace, a new secret, a
version that could not be read, a file that was only renamed.

## Files

`worktree.lock` is made by `python3 -I -B tools/evlock.py --root . write lib/mod/worktree/catalog`. In `tests/`:

| File | Holds |
|---|---|
| `worktree_lock_test.c` | the lock against the catalog |
| `worktree_rows_test.c` | every field and size against a table, and the key of an item against that of `nodework` |
| `worktree_codes_test.c` | every number; kinds and codes of a row against `lib/fmt/rowedit`, modes against `lib/ds/treerows` |
| `worktree_payload_test.c` | the smallest and largest record, each range at both edges and one beyond, each `spare` byte, each text one byte too long and too short |
| `worktree_read_test.c`, `worktree_read_fuzz.c` | texts, paths and lists; the second with any bytes: nothing is read outside of the record |
| `worktree_rules_test.c`, `worktree_edit_rules_test.c`, `worktree_pieces_test.c` | the rules of the table under "Reading a record", right and wrong |
| `worktree_stories.txt`, `worktree_stories_test.c` | 19 invented stories, 298 records of one log: each passes layout, ranges and rules, and four keep their bytes |

**The stories.** `NUMBER ENTRY FIELD=VALUE ... | TEXT ; TEXT`. Fields that are 0 are left out. `d:x` is a digest, `1/2/3` the single bytes of a field, `<n>` a text of n bytes, `,` stands between two
paths. A line with `=` says what the folds hold then, for the tests of `wsbook` and `wsedit`; one with `~` says what a version holds in a file or a shared
table; `#` begins a remark. The target `:worktree_stories` gives the file to other tests.
