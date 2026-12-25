# lib/fmt/landask

Translates the question of the landing order (`lib/fmt/landquestion`) into one for the build service (`lib/fmt/buildask`), and the answer back into the one that `lib/ds/landproof` reads. Pure: no I/O, no memory of its own. It computes no list and judges nothing.

## Mapping

| Landing use | Build `kind` | Build `use` | `targets` | `required` |
|---|---|---|---|---|
| `latest` | `parents` | `land` | empty | `question->targets` |
| `good` | `whole` | `land` | empty | `question->targets` |
| `one` | `folder` | `look` | `given->target` | SHA-256 of `given->target` |

A git name, an image or a build program that is not in the table of the caller is refused, never guessed.

What the build question cannot carry (number of targets, checks, what is gone, the judge) is compared with what the service found. A difference is NOT_PROVEN, and `not_covered` says which.

**Two lists, two questions.** The one for the tree ahead is a second question of `kind` 4 with `version` and `against` exchanged; in `buildwork.asked` both have `why` 7 and `helps` 0. An exchange by mistake looks just the same, so make both only with `landask_ask_lists`. Which targets a question of the kind `required` means (`parents` for `latest`, `whole` for `good`) stands in no field of `buildask` version 2, and `landquestion` has no use `list`.

**A repeat** after a silence, and each repeat of a single check, needs `store none` (`fresh` 1); with the same key it would join the first build or get its answer. The digest of the landing question stays the same.

Machines to avoid stand around the order.

For `one` the service may count more than one pair for a name; `landproof` then says that the numbers do not fit.

`landask_answer` groups `asked`, `answer` and `found` in `landask_reply`, and `landask_ask_lists` groups the two output buffers in `landask_list_bufs`, so every function stays within the four-parameter limit.

## Tests

| Test | Covers |
|---|---|
| `landask_question_test` | the four build questions and fixed keys, every field of the landing question, unknown tools and trees, wrong one target, empty required list and buffer edge |
| `landask_answer_test` | each ending and level through `landproof_judge`, each differing field returning NOT_PROVEN with reds cleared, wrong key and asker, machines and reds, single check |
| `landask_list_test` | both list questions and fixed keys, exchanged answers, half or empty answers, use `one`, small second buffer |
| `landask_fuzz` | generated landing questions and mutated landing texts, round-tripped through `buildask_question_read` and `landask_answer` |
