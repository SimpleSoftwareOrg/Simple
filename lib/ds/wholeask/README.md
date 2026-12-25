# lib/ds/wholeask

A question of `lib/fmt/buildask` that decides a landing is cut into 1 to 3 parts of about equal length, and the answers of the parts become one
answer again. A part of another tree, a missing part or a forgotten target never makes GREEN. Pure: no clock, no allocation. Starting the parts,
and where they run, is the caller's.

## The cut: `wholeask_split`

In: the whole question, the rules of `buildask`, and one `wholeask_time` for each target of `rules->required`, in its order: the expected time
(0: nobody knows) and the modes it runs in, its *kind*. `wholeask_room` (1.4 MB) holds the lists of the parts, so it stays as long as the cut.
One part is the question itself, and nothing else is looked at. Else, in this order:

| Refused with | When |
|---|---|
| `BAD_PARTS` | 0 parts, or more than 3 |
| `NOT_A_WHOLE` | a part already, not for a landing, of the kind `required`, or with targets of its own |
| `REFUSED` | `buildask_check` has a reason against it |
| `TOO_LARGE` | more than 16,384 targets, or a list of more than 1,048,576 bytes |
| `BAD_TIMES` | not one row for each target, no modes, modes that the question does not have, more than a day |
| `TOO_FEW` | fewer targets than parts |

1. An unknown time is the middle of the known times of its kind (of two the lower), else the middle of all, else 1.
2. The order is by kind, then the longest first, then the place in the list.
3. Each target goes to the part that is shortest so far. So a wrong guess for one kind hits all parts alike, and the longest part is at most
   the mean plus `(parts - 1) / parts` of the longest target.
4. Each part lists its targets in the order of the required list and asks for all modes of the question. Its key is zeros until
   `buildask_question_write` sets it.

`wholeask_parts` gives the number of parts: the first of 1, 2, 3 whose longest part is at most the goal. If none reaches it, the number with the
shortest longest part, of equal ones the smallest. A question that cannot be cut: 1.

## The join: `wholeask_join`

It gives the verdict, what is missing, and in `into` one answer to the whole question. `buildask_judge` says the same verdict of that answer.

1. One part: the answer is copied and `buildask_judge` decides, as without this package. `missing` stays empty.
2. A whole question that is refused or cannot be cut is NOT PROVEN, and no part is looked at.
3. Each part is judged with its own question. In a wrong place, or with another project, tree, base, list, engine, image, policy, kind, use, store
   or limit than the whole, it is `OTHER_QUESTION`. A part may ask for fewer modes than the whole, never for others.
4. The heaviest verdict counts: RED, NOT PROVEN, machine fault, GREEN; of equal ones the first. One RED is RED while others are missing.
5. Each pair of target and mode counts once, however many parts tell it. A pair that no GREEN or RED part has is missing: then it is not GREEN, and
   `missing` has the number of these pairs and the first target with its missing modes.

| Field of `into` | From |
|---|---|
| `key`, `asker`, `engine`, `required` (pairs) | the whole question and its list |
| `log` | zeros: the caller puts the digest of its list of the parts there |
| `level` (lowest), `waited_ms`, `ended_ms`, `peak_bytes` (largest), `machine` (0 when they differ) | parts that are GREEN, RED or a machine fault |
| `covered`, `ran`, `stored`, `red` (sums that never wrap; `covered` at most the pairs that were told), the first 16 reds with their machines, the earliest `first_red_ms` | parts that are GREEN or RED |
| `touched` with its names | the GREEN or RED part with the most |
| checks and `not_covered` | part 1, the only one that runs the checks. If a part is RED without a red target, the rows are those of the first such part |

## Good to know

- Times are those of one machine that runs one target after the other. Who runs eight at once gives a goal eight times as large.
- Times never decide what is green. Wrong ones only make the parts uneven.
- The same question, list and times give the same cut. Other times give other keys, so the caller keeps the questions it sent.
- What the parts compile in common is compiled in each of them. The times do not show that.

## Tests

| Test | Covers |
|---|---|
| `wholeask_split_test` | 1,000 random sets, two fixed cuts, 869 real times, each refusal, the largest list |
| `wholeask_parts_test` | the goal, one long target, unknown times |
| `wholeask_join_test` | one part, each foreign field, missing parts, targets and pairs, the order of the verdicts |
| `wholeask_sum_test` | each sum, machines, the first 16 reds, checks, the largest numbers, writing and reading |
| `wholeask_fuzz` | any times and any change of each part against a second computation with a plain table of the pairs |
