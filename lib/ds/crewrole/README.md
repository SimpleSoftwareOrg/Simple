# lib/ds/crewrole

Which jobs for agents there are, what each may do, and what a result still needs. Pure, whole numbers only, no state. Which
model does a job is not in here.

## The table: `crewrole_at`

A `crewrole_row` for each job; `NULL` for a number that is no job.

| Job | Writes | Box | Is given | Result | Kind of paper | Tools | Steps | Minutes | Processes | GiB |
|---|---|---|---|---|---|---|--:|--:|--:|--:|
| analyst | drafts | reading | request | analysis | analysis | look, add a paper | 300 | 60 | 512 | 1 |
| designer | drafts | reading | request | design | design | look, add a paper | 300 | 60 | 1,024 | 2 |
| critic | nothing | reading | designs | findings | findings | look, add a paper | 150 | 30 | 512 | 1 |
| coder | its folders | building | its part | patch | none | look | 500 | 60 | 2,048 | 16 |
| reader | nothing | reading | finished modules | findings | findings | add a paper | 150 | 30 | 512 | 1 |
| investigator | its folders | building | one case | cause | report | look, propose, add a paper | 300 | 60 | 2,048 | 16 |
| clerk | nothing | closed | records | record | none | none | 40 | 10 | 256 | 1 |
| lead | nothing | reading | a decision to take | decision | none | look, propose, order the work | 150 | 30 | 512 | 1 |
| answerer | nothing | closed | a question | cards | none | look, propose, answer the talk | 20 | 5 | 256 | 1 |

- `closed` means no source tree. "Writes" is about the source and the drafts; how a result leaves the box is not decided here.
- The limits are first values, not measured. Only the 20 steps and 5 minutes of the answerer were given.
- `tools` is a set of `CREWROLE_TOOL_*`. Each tool is in one of the groups look, propose, change, hand in. The caller knows
  the names and addresses of the tools and what each may do for an agent.
- The reader cannot search: it would find the reasons of the author.
- `repeatable` is false for every job: a repeated run uses the account a second time.

## Class and rung

`crewrole_class`: a clerk's work is plain, a coder's only when the risk is `CREWROLE_RISK_USUAL`. All else is hard, also an
unknown risk.

`crewrole_rung` counts tries that failed because of the work. The caller does not count a try that was lost for another reason.

| Faults | 0 | 1 | 2 | 3 and more |
|---|---|---|---|---|
| plain | rung 0 | rung 0 | rung 1 | ask a person |
| hard | rung 1 | rung 1 | ask a person | ask a person |

An unknown class counts as hard, and so does `CREWROLE_PLAIN` for a job that has no plain work. What is no job is a question
to a person.

## Who may read: `crewrole_may_read` (rule agents-R8)

Yes only when both runs are known and differ in number and in session. A run that goes on from a session carries the number of
that session. 0 is not known and means no. When several runs wrote, the caller asks once for each.

## What is missing: `crewrole_lacks`

A set of `CREWROLE_LACKS_*`, all at once; 0 is a finished result.

| Bit | When |
|---|---|
| `JOB` | this is no job; the paper is not looked at then |
| `DONE` | the run did not say that it is done |
| `PAPER` | the job has a kind of paper, and none of this kind came from this run for this step. Run 0 and step 0 are not known and have none |

For a designer, unless the part has `CREWROLE_SCREEN_NONE` (an unknown screen counts as one):

| Bit | When |
|---|---|
| `PAGES` | no mockup paper of this run and step, no variant, or a variant without a page |
| `FEWER_VARIANTS` | more than 3 variants; only the first 3 are looked at |
| `INVENTED_DATA` | not every page of a variant has invented data |
| `CHECK` | `checked` is not pages x `sizes`, or `sizes` is 0. A page that was not checked is not a page without findings |
| `REPAIR` | a finding is open |

`checked` counts each page once for each size (window, dark or light, text size). The caller takes the figures from a check of
exactly the pages that were handed in.

A job without a kind of paper lacks nothing once it is done. Whether its patch, record, decision or answer arrived is for the
caller to see.

## Tests

| Test | Covers |
|---|---|
| `crewrole_rows_test` | every row by a loop: result, box, limits, and that rights, box, paper and tools agree |
| `crewrole_rules_test` | class, rung for faults 0 to 4, who may read |
| `crewrole_lacks_test` | each bit alone, all bits of a designer at once, and `JOB` with `DONE` |
| `crewrole_fuzz` | any numbers, compared with a second computation |
