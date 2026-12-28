# systems/factory_work/run/brief

The pure part of a run's brief (#300): the names and step ids of the brief steps, the reader of `gh api`'s issue
JSON, and the render of `brief.md`. No I/O, no allocation. The module `run.brief` (`../run_brief`) runs the steps;
`apps/factory/brief_rows` makes the process-driver rows.

## Steps

| Step | Field | Row | cwd under `<--dir>/work` |
|---|---|---|---|
| 0 issue | 9 | `gh-issue` | `gh` |
| 1 head | 10 | `git-head` | `mirror` |
| 2 rules | 11 | `git-rules` | `mirror` |
| 3 store | 12 | none: the blob driver | none |
| 4 put | 13 | `install-brief` | `briefs/<run_id>` |
| 5 scan | 14 | `factory-scan-text` of `apps/factory/scan_rows` | `mirror` |

A step's run id is `(1 << 62) | ((step + 9) << 56) | run_id`, for run ids 1 to 2^56 − 1. The fields never meet the
clone's (1 to 7), so the two modules never take each other's runs. Only a follow-up run has the scan; it comes between 3 and 4.

## The card

`brief_card_read` takes the root object's `title` (a string, needed), `body` (a string or null), `author_association`,
`pull_request`, and the `name` of each object in `labels`, joined with `, `. Other keys are skipped, however long.
`decisions` is the text of the comments that decide something, `decisions_more` says that they were longer than fits, `decisions_changed` that a comment
of one of the `people` was changed by somebody else or its list of changes did not come whole, and `comments_missing` that the issue has more comments than were read; all come ready from the row
`gh-issue`. Limits: title and labels 1,024 bytes, body 65,536, decisions 8,192 (cut at a whole character and marked), depth 4.

The issue text and the author relation come from one `gh api` answer. `brief_render` checks `author` first and returns
`BRIEF_OUTSIDER` when it is not `BRIEF_AUTHOR_INSIDE`. It checks `sort` next and returns `BRIEF_PULL` when it is not
`BRIEF_SORT_ISSUE`. On either refusal it writes nothing.

- In a project with `people`, only an issue passes that one of them wrote and nobody else changed (a changed title is not seen).
- In a project without them, only owner, member and collaborator pass.
- GitHub's own bots do not pass.
- The label is not looked at.
- Someone with write access can change another member's issue, that is inside the trust.

## Decisions in comments

A comment is taken when its writer is one of the `people` of the project (`apps/factory/projects`), nobody else has ever changed it, and its first
line holds `(decision)`, `(correction)` or `(conditions)`, or begins with one of these words, in any case. A first line that begins with `>`, `<` or a
bar, also behind the mark of a list, quotes somebody and does not count. A project without `people` has no such comments. The newest comes first, each with its writer and day, quoted
behind the issue with the rule that the newest wins over the issue. A run reads the issue once, at its start: what is changed later is seen only by a new run. When there are more than 8,192 bytes, a last line says that something is missing;
another one says when a comment of one of the people was left out because somebody else changed it, or because its list of changes did not come whole. When the issue has more comments than were read (100), a
decision could stand among the others, so there is no brief: `BRIEF_BAD_ISSUE`, and the run does not start. No decision and nothing left out: the brief is the same as without this. The Done-when list still has to stand in the issue itself.

## The brief

`brief_render` writes, in order: the task line, the clone and its commit, the issue quoted as data (title, labels,
body), the Done-when items, `AGENTS.md` and `.github/factory/brief.md` of the repository quoted, the follow-up note when present, how to work, the checks and the result
file. The checks come from `.github/factory/brief.md` alone; the brief itself names no project and no check.
`tests/data/brief_42.txt` is a whole brief and `tests/data/brief_42_follow.txt` is a follow-up brief.

"How to work" ends with the run's own step limit (no line for 0) and wall limit in whole minutes (no line under one minute; over 20 minutes the agent
is also asked to run `date` and to keep the last 10 for the checks and the result) and forbids stress and endurance
runs. The result file is asked for early, after the first check that passed, so that a run stopped at its limit still
has a report. The last line asks for `jq -e type` on it, because a word left behind the object once cost a finished run.

The result file has the keys that `../report` reads (`checks`, `open_questions`) and `done_when`, the agent's own answer to each
Done-when item: `met`, `not met` or `not checked`. `../report` counts the answers; the items and notes are only in the stored report. The brief asks
for every test that covers the change by name, because a run once ran its test and proved the fault, but its report named only the
two fixed checks.

Two of its rules answer to faults seen in real runs. An added test must have been red once on a broken line, because a test once
passed for the wrong reason. Code changes only for a cause that was seen, because a run once changed code for a guessed one.

- A quote line is `> ` and the line without its trailing blanks; an empty line is `>`. Control bytes but tab become
  spaces. In the title, the labels and every quoted line the characters that show as nothing or turn the reading
  direction are left out (`json_utf8_hidden`), but not the two signs inside an emoji (`json_utf8_in_emoji`).
- The Done-when list is the section under the line `## Done when`, up to the next line starting with `#`, or the
  list under a line of its own, `Done when:`, `**Done when**`, `**Done when:**` or `**Done when**:`, up to a blank line
  after it or a line starting with `#`. The first of these lines counts. Its items are the lines `- [ ] text` and `- text`; the brief writes both as `- [ ] text`. None: `BRIEF_NO_DONE`. Over 6,144 bytes: `BRIEF_BAD_ISSUE`.
- Rules over 16,384 bytes, both files together: `BRIEF_BAD_RULES`.
- `brief_rules_read` tells `AGENTS.md` and `.github/factory/brief.md` apart in the answer of `git show`. Between them the row asks for the empty tree
  (`brief_rules_tree`, git knows it in every repository) and git prints `tree <id>` and an empty line for it. The last such mark counts. A second file
  that is empty or blank is refused; each file starts on a line of its own. An answer without the mark, as in a log of before, is one file.
- A follow-up run sets `note` and `note_len` on `brief_input` (`note` NULL and `note_len` 0 means no follow-up run).
  The section `## What to do now` stands between the repository's rules and `## How to work`, with the note quoted
  through `brief_quote`. A note over 2,048 bytes (`BRIEF_NOTE_MAX`), a note that shows nothing (only blanks and hidden characters), or a length without a
  pointer returns `BRIEF_BAD_ISSUE` and writes nothing. A note is never cut. `brief_note_ok` answers the same question before a run is asked for.
- A brief over 49,152 bytes cuts the issue body (never inside a UTF-8 sequence) and says how many bytes were cut.
