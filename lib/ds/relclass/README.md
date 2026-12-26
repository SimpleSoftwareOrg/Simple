# lib/ds/relclass

How dangerous is a release, from what was changed? `relclass_judge` gives a letter and all reasons for it. Pure, no state; the
caller collects the facts.

| Letter | Meaning |
|---|---|
| A | the same program, or every changed path ran in the rehearsal with equal answers |
| B | the change is behind a switch that is closed, and closed was proven |
| C | answers change, or nobody can say that they do not |
| D | money, access, or a step without a way back |

## Which reason leads where

| Reasons | Letter at best |
|---|---|
| marks `SIGN_IN`, `RIGHTS`, `PAYMENT`; `KIND_UNREAD`, `NO_WAY_BACK`; `FOLDERS_NOT_KNOWN`, `KINDS_NOT_KNOWN`, `CHECK_NOT_KNOWN` | D |
| marks `OUTSIDE` (input from outside), `FOREIGN` (foreign code); `ANSWERS_CHANGE`, `CHECK_SAYS_NO`; `PROGRAM_NOT_KNOWN`, `HANDLERS_NOT_KNOWN` | C |
| `KIND_NEW`, `NO_HANDLER`, `NEVER_RAN`, `CHECK_NOT_PROVEN` | B with `SWITCH_CLOSED`, otherwise C |
| `SAME_PROGRAM`, `ALL_EQUAL` | A |

`SWITCH_NOT_PROVEN` and `SWITCH_NOT_KNOWN` only cost the B. The switch is named only when something speaks against A.

- **Marks are never outweighed.** They count also when the program did not change by a byte. Then only the folders count: their
  marks, and whether the list and each row are known and the list is whole. A caller that leaves the folders out gets D.
  Handlers, kinds, check and switch are not read then.
- **B** needs whole lists, no changed answer and a check that did not say no. The state is `PROVEN` when the whole change is
  behind closed switches and the examples ran with the same bytes as before.
- **No changed handler is not A** when the program is another one: "every changed path ran" would be true of nothing.

## The facts: zero is "not known"

A struct of zeros is a release of which nothing is known, and D. A fact that is missing never makes the letter better.

| Fact | Meaning |
|---|---|
| `before`, `after` | digests of both programs; 32 zero bytes are not known |
| `folders` | one row for each changed folder. `known` is false in a row when the caller's table of marks lacks the folder, so a new folder needs its row there. Another program without a changed folder is `FOLDERS_NOT_KNOWN` |
| `handlers` | one row for each changed handler: `ran` steps in the rehearsal, `same` of them with equal answers |
| `changed` | how many there are, counted apart from the rows, so a list that was cut off shows |
| `kinds` | `written`: kinds of events that only the new program may write. `unread`: kinds that the new program may write and the old one cannot read |
| `result` | the answer of the release check: `MAY_GO`, `NOT_PROVEN`, `MAY_NOT_GO`, `NO_WAY_BACK`; `NONE` when there is none |
| `state` | of the switches: `NO_SWITCH` also when one is open or only a part of the change is behind it |

**The way back** is seen twice. A kind that the old program cannot read is D even behind a closed switch and even when it is
declared: ship the reading first, the writing in the next release. `NO_WAY_BACK` is a check that said no because of the way
back. `MAY_NOT_GO` is for a caller who has read all reasons of the check and found others; any other no is `NONE`.
`NOT_PROVEN` says nothing about the way back; then only the kinds speak.

## The letter decides nothing

`decides` is always false. It may be turned on, by a change of this package, when over 55 past releases fewer than 15% are C and
no harmful one is A or B. Only releases without a reason `..._NOT_KNOWN` count: one without a check is D, and a pile of these
would keep the share of C low without saying anything.

A wrong fact is not seen here, for example a mark that the caller's table lacks.

## Tests

| Test | Covers |
|---|---|
| `relclass_letter_test` | each letter and each reason with known facts, always with all reasons; the state of the switches that is not known |
| `relclass_missing_test` | each other fact that is not known, alone; all facts together |
| `relclass_all_test` | each mark with 16,384 mixes of the other facts; 3,888 mixes, from each of which 11 facts are taken away |
| `relclass_fuzz` | any numbers against a second computation; the order of rows; one fact taken away |
