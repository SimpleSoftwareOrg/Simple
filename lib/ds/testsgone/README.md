# lib/ds/testsgone

Is every test that disappeared explained? Pure: the sorted tests before and after a change and the explanations go in, the
tests without a good explanation come out, each with the reason. It keeps nothing, reads no files and finds no new name by
itself. A test is a target and a case; two tests are the same only when both are the same.

| Explanation | Must show |
|---|---|
| `MOVED` | exactly one new test, which is there after the change and was not there before |
| `REPLACED` | 1 to 16 tests, all there after the change; they may be older than the change |
| `GONE` | the folder of the feature, with this test in it. The caller says it no longer exists, and no test in it ran |

**R16.** Each explanation also needs the yes of a reader whose model is another than the writer's. Models are numbers of the
caller. 0 means not known, and that is never enough.

The first reason that holds is given, in this order:

| Reason | When |
|---|---|
| `NO_WORD` | nobody explained this test |
| `UNKNOWN_KIND`, `WRONG_COUNT` | the explanation is none of the three, or names too few or too many tests |
| `NEW_MISSING`, `NEW_IS_OLD` | a named test is not there after; a moved test was there before |
| `OTHER_FOLDER`, `FOLDER_STANDS` | the test is not in the folder; the folder is still there, or a test in it still ran |
| `NOT_AGREED`, `MODEL_UNKNOWN`, `SAME_MODEL` | the reader said no; a model is 0; reader and writer are the same model |

- **Give the tests that ran,** not those that exist. A list that is empty because a run failed makes every test gone (after)
  or hides all (before): the caller looks at that.
- **All is well** only with `LOOKED` and `refused` 0. `refused` counts all, also when `room` was too small to name them.
- **Order** of all three lists: by the bytes of the target, then of the case; the shorter text first when one begins the
  other. A list that is not sorted, or a test twice, is refused with the first wrong `place` and says nothing about the tests.
- A folder is written `lib/ds/alpha`: not empty, no `/` at the end, no `:`. Anything else is `OTHER_FOLDER`.
- Two tests may both say they moved to the same new one; that is for the reader to see. Words for tests that are not gone
  are passed over.
- At most 65,536 tests before, after and explained, else `TOO_MANY`. Deleted lines inside a test are not seen here.

## Tests

- `testsgone_word_test`: each kind of explanation, the folder and the reader, with every reason.
- `testsgone_list_test`: the walk, the order of the lists, short room and 65,536 tests.
- `testsgone_fuzz`: any choice out of 12 tests gives the same findings as a second computation that compares no texts.
