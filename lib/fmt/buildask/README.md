# lib/fmt/buildask

One form for the question "does this build?" and one for its answer, whoever asks and whatever engine builds. Pure: no I/O, no allocation, no
writable static data. Sending, storing and running are the caller's.

All three records are text. Each line is a word and a value and ends with a line break; the order of the lines is fixed, and there is one way to
write each value. A digest is 64 small hex digits; zeros mean "none". Reading refuses another version, a missing, strange or further line, and a
control byte; then the caller's record is all zeros. Writing refuses the same values and leaves the buffer as it was. The texts of a record that
was read point into the text it was read from. The bytes carry no checksum: files travel by digest. All three have version 2.

## Question

`project`, `tree`, `against` (the version it is checked against), `kind`, `use`, `modes`, `targets`, `part N of M`, `required`, `engine`, `image`,
`policy`, `wall` (ms), `memory` (bytes), `store`, `asker`.

- `kind`: `folder`, `parents`, `whole`; `required` asks which targets must be green. With `against` zeros it means the whole list; with another version the folders that changed and their direct parents, one step up and no further. The log of the answer to `required` is that list, so its
  digest is the `required` of the next question. A `required` question itself has zeros there and no targets.
- `use`: `look`, or `land` when a landing hangs on it.
- `targets`: names in the order of their bytes, each once, one space between them. Empty means "all required". A `land` question in one part is built
  itself and lists none.
- `required` is the SHA-256 of a list in this form, and for `land` always of the real list: the whole one, also in a part. A look of the kind
  `folder` or `parents` knows only the names it asks for, so it carries the digest of its own `targets`, needs at least one, and has one part. A
  look of the kind `whole` carries that of the real list or, in one part, that of its own `targets` (of the empty text when it has none).
- `store`: `any`, or `none` for a fresh build, which may use no stored result, no kept output and no warm place.
- `part`: a question may be cut into at most 3 parts; each names its targets. GREEN for a part says nothing about the others.
- The **key** is the SHA-256 of all lines before `asker`. `asker` is the digest of the asker's own question. Reading and writing set the key.

## Order

What a machine gets: the workspace and edit it is for, the digest of the table that picks checks (zeros: everything runs), the machines to avoid,
up to 64 rows `gone WORKSPACE edit EDIT`, then the question. The digest of the order is the SHA-256 of all of it. Nothing around the question
changes the key. `avoid` is one number: bit N stands for machine N, 1 to 31. It is a wish to whoever chooses the machine; the judge does not look
at it.

## Answer

Key, asker, verdict, level, class, engine, machine; how many pairs were required, covered, ran, came from the store; what was not covered, in
words; times in ms, peak memory in bytes, digest of the log; the number of reds, of changed files that matter and of checks, then their rows. The rows
are the first 16 reds, the first 16 files, and all checks (at most 64): what it said, why it ran, the number drawn, ms, version, name.

A **pair** is one name in one mode: two names in `release+san` are 4 pairs. A name that has nothing to do in a mode is covered there. So the
numbers of parts that were cut by mode add up to those of the whole.

Two askers may share one answer, so `asker` in it is that of the order it was made for.

A machine is a number from 1 to 255; 0 means "not known, or several". Each red row names its machine too. When the answer names one, all its reds
have the same; when it is joined from parts of several machines, it has 0 and each red says where it was red.

## Rules

- `buildask_check` refuses another image, an engine without a row, a `required` that is not the digest it must be (above), a list of targets that
  leaves one out, a part with a target that is not required, and a `land` question in one part that lists targets.
- `buildask_judge` is the only way to a verdict. The verdict in an answer is only what the engine claims; a claim can make it worse, never better.
  Order: refused question; answer of another question, engine or class, or with a stored result for a fresh question; for `land` a quick engine
  or kind `folder`; machine fault; red; then all that is missing. The class counts as the rules say it.
- `buildask_judge_by_digest` is its second door. It takes the digest of the real list and its number of `pairs` (names times the modes
  of the question), and does not read the list in the rules. A digest cannot tell whether a single name stands in the list. So when a question
  that carries the digest of the real list names targets, `names_held` says that `buildask_check` passed it with the text before; without that
  it is refused. A look with the digest of its own names does not need it. With that both doors give the same verdict for the same list.
- GREEN needs: the number required is above 0 and is names times modes, for the targets, or for the list when the question names none; all
  covered, each by a run or from the store; no red; and no check that is red or did not run. A check on trial decides nothing, and its
  row is not a row that counts.
- Two exceptions for that number. For a look that carries the digest of its own names the number of the engine holds, if it is not below the
  names times the modes: one name can lead to 33 targets. For the kind `required` any number above 0 of the engine holds: its answer gives the list.
- Without a row that counts, a word under "not covered" is needed. The first part of a landing question needs a row that counts in any case.
- For `look`, no changed file that matters is NOT PROVEN, `nothing touched`. Not for `land`, and not for kind `required`: a change of a text can
  land.

## Tests

| Test | Covers |
|---|---|
| `buildask_form_test` | the fixed text with an own value in each field, there and back, every cut, each refused value, the longest texts, a full buffer |
| `buildask_key_test` | every field changes the key, and who asks and which machines to avoid do not |
| `buildask_judge_test` | R7, R11, R13 and the other rules, each case through both doors |
| `buildask_look_test` | what `required` must be for a look and for a landing, and a fresh build |
| `buildask_pair_test` | names times modes, parts cut by mode, and a landing that lists no targets, each case through both doors |
| `buildask_machine_test` | the machine of an answer and of each red, machines to avoid |
| `buildask_fuzz` | any bytes and changed samples as each record; any counts and names never give a wrong GREEN, and both doors agree |
