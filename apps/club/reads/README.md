# apps/club/reads

Compares who sees what in `cases`, `knowhow` and `inbox` before and after a change (F503). The `inbox` family is
covered: the log feeds two invented threads through the inbox input, one with a reply draft and one granted to
the viewer. The deploy rehearsal cannot ask these reads, because they need a person who has signed in and the
rehearsal has no such person. So CI asks them on an invented log instead.

**Not covered: the real binary and the real log.** `club_reads_test` runs the club's systems in `lib/sim/hostsim`, not
the `clubd` that is deployed, and on a small invented log. A fault that needs the real log's size, history or
contents does not show here.

## How it works

1. `apps/club/app/tests/club_reads_log.c` makes the log: two cases, three profiles (one of them erased), bans, entries
   and three articles. Everything in it is invented. It also names the six who ask: an owner, a person with view access to one
   case, a person of the staff without a case, a first sign-in, the reader connection, and a person an owner removed. The first sign-in is an email the
   people list has never held. `caller.ask` adds it as active staff on its first call, so it sees what staff without a
   case see, the ban list and the staff articles included. The removed person was staff and signs in again with the same email:
   every read is refused.
2. `club_reads_calls.c` lists the reads; each person asks all of them. `club_reads_test` fails when a read-only action
   of either family is not in the list.
3. The answers are kept in `apps/club/app/tests/reads`, one file a person. `club_reads_test` holds the build to them, so
   an answer can change only together with its file.
4. `.github/ci/reads.sh` (job `checks`) compares the files with the **base commit's**, which the pull request cannot
   change. It uses `club_reads_compare` of this package, built with `cc`.

To write the files again, build `//apps/club/app:club_reads_test` with `--show-full-output` and run the program it names
with `CLUB_READS_OUT="$PWD/apps/club/app/tests/reads"`; it fails that once, as it still holds the old files.

## What the comparison says

| Difference | Result |
|---|---|
| An answer shows less, or `knowhow` shows more | shown |
| Somebody sees more in `cases`, or gets an answer to a new read there | needs the label `access:ok` |
| A person or a read is no longer compared | needs `access:ok` |
| `club_reads_test`, its sources, its rules in `apps/club/app/BUCK`, the judge or the script changed ("comparison changed") | needs `access:ok` |
| An answer turned into a refusal of access ("Not found", "you may not do this") | needs `access:ok` |
| An answer became any other error, such as "not available" or broken arguments | refused; no label |
| A text of the erased profile is shown, or its number anywhere but in an owner's audit; its answer changed; it is no longer asked or looked for | refused; no label |

The lead sets `access:ok` after reading the change. It holds for the commits read: a later push needs it again
(`.github/ci/approved.sh`, the rules of `oneway:ok`).

**More** is judged by rows and fields, never by length. A row is a line; its fields are separated by ` | `, `; `, `, `
and `: `. A row is known when one row of the old answer has all of its fields in the same order, and each old row
counts once. Any other row is more, so a reworded row in `cases` needs the label too. An answer that was an error, such
as "Not found", counts as more when it turns into anything else, another error included.

Many refusals start with "Refused:" and have nothing to do with access, such as broken arguments. So the judge knows the
exact beginnings of the access refusals (`access_verdicts` in `club_reads_compare.c`); a new wording needs a new entry there.

Numbers that are drawn at random are written as names (`<case-a>`), so a file changes only when an answer does. The
owner's audit names the erased profile's number: it records who erased what. Its alias, description, contacts and
the texts of its outcome may appear nowhere; `0-never.txt` lists them.

## The form of a file

| Line | Meaning |
|---|---|
| `never TEXT` | a text that no answer may contain |
| `hidden TEXT` | a text that only an owner's audit and the answers about the erased profile may contain |
| `person NAME` | the reads that follow are this person's |
| `call FAMILY ARGUMENTS` | a read; `erased` instead of `call` for one about the erased profile |
| `answer shown` or `answer error` | what came back |
| `> ROW` | one row of it |

`club_reads_compare_test` pins each kind of difference, and `.github/ci/reads-test.sh` the script's.
