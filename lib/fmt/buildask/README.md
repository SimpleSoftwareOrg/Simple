# lib/fmt/buildask

One form for the question "does this build?" and one for its answer, whoever asks and whatever engine builds. Pure: no I/O, no allocation, no
writable static data. Sending, storing and running are the caller's.

All three records are text. Each line is a word and a value and ends with a line break; the order of the lines is fixed, and there is one way to
write each value. A digest is 64 small hex digits; zeros mean "none". Reading refuses another version, a missing, strange or further line, and a
control byte; then the caller's record is all zeros. Writing refuses the same values and leaves the buffer as it was. The texts of a record that
was read point into the text it was read from. The bytes carry no checksum: files travel by digest.

## Question

`project`, `tree`, `against` (the version it is checked against), `kind`, `use`, `modes`, `targets`, `part N of M`, `required`, `engine`, `image`,
`policy`, `wall` (ms), `memory` (bytes), `asker`.

- `kind`: `folder`, `parents`, `whole`; `required` asks which targets must be green. The log of the answer to `required` is that list, so its
  digest is the `required` of the next question. A `required` question itself has zeros there and no targets.
- `use`: `look`, or `land` when a landing hangs on it.
- `targets`: names in the order of their bytes, each once, one space between them. Empty means "all required". `required` is the SHA-256 of the
  whole required list in this form, also in a part.
- `part`: a question may be cut into at most 3 parts; each names its targets. GREEN for a part says nothing about the others.
- The **key** is the SHA-256 of all lines before `asker`. `asker` is the digest of the asker's own question. Reading and writing set the key.

## Order

What a machine gets: the workspace and edit it is for, the digest of the table that picks checks (zeros: everything runs), up to 64 rows
`gone WORKSPACE edit EDIT`, then the question. Its digest is the SHA-256 of all of it. None of this changes the key.

## Answer

Key, asker, verdict, level, class, engine; how many targets were required, covered, ran, came from the store; what was not covered, in words;
times in ms, peak memory in bytes, digest of the log; the number of reds, of changed files that matter and of checks, then their rows. The rows
are the first 16 reds, the first 16 files, and all checks (at most 64): what it said, why it ran, the number drawn, ms, version, name.
Two askers may share one answer, so `asker` in it is that of the order it was made for.

## Rules

- `buildask_check` refuses another image, an engine without a row, a `required` that is not the digest of the rules' list, a list of targets that
  leaves one out, and a part with a target that is not required.
- `buildask_judge` is the only way to a verdict. The verdict in an answer is only what the engine claims; a claim can make it worse, never better.
  Order: refused question; answer of another question, engine or class; for `land` a quick engine or kind `folder`; machine fault; red; then all
  that is missing. The class counts as the rules say it.
- GREEN needs: the number required is that of the rules and above 0, all covered, each by a run or from the store, no red, and no check that is
  red or did not run. A check on trial decides nothing, and its row is not a row that counts.
- Without a row that counts, a word under "not covered" is needed. The first part of a landing question needs a row that counts in any case.
- For `look`, no changed file that matters is NOT PROVEN, `nothing touched`. Not for `land`, and not for kind `required`: a change of a text can
  land.

## Tests

| Test | Covers |
|---|---|
| `buildask_form_test` | the fixed text with an own value in each field, there and back, every cut, each refused value, the longest texts, a full buffer |
| `buildask_key_test` | every field changes the key, and who asks does not |
| `buildask_judge_test` | R7, R11, R13 and each rule above |
| `buildask_fuzz` | any bytes and changed samples as each record; any counts never give a wrong GREEN |
