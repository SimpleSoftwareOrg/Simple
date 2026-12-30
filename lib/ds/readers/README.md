# lib/ds/readers

How many readers a design or a change needs, and which. Pure: facts in, a list of at most 16 tasks out. The same facts
always give the same bytes. The caller finds the facts and gives pointers that are not NULL.

| What | Tasks | Examples |
|---|---|---|
| Design, `readers_of_design` | one `CRITIC` for up to 8 modules, and one more (`EXAMPLES`) who follows every example through all | 1 and 8 modules: 1 + 1; 9: 2 + 1; 64: 8 + 1 |
| Change, `readers_of_change` | one `PART` for up to 3 modules, and one more (`WHOLE`) for the whole change | 3 modules: 1 + 1; 4: 2 + 1; 40: 14 + 1 |
| Change of one module | one reader who does both (`PART_AND_WHOLE`) | 1 |

`first` and `count` of a task name modules in the caller's own list, counted from 0. They are spread evenly: 9 modules for
two critics are 5 and 4. `modules` are all touched ones, tests and texts too; `code_modules` are those of them whose
product code changed. 0 modules count as 1, and `code_modules` counts when it is larger than `modules`. `guards` are the
protected files: checks, limits, rights, tool chain. `EQUAL` means touched, but they let through the same as before.

| Class | When | Besides |
|---|---|---|
| 1 | tests, text, one module that behaves as before, `guards` untouched or equal | nothing |
| 2 | behaviour, a contract or a test expectation changed, code of several modules, a tighter check | the reader of the whole uses another model than the author (`other_model`) |
| 3 | a looser check, limit, right or tool chain; money, sign-in, deleting | as class 2, and an `OWNER` |

- **Unknown is one class higher.** Unknown behaviour, contract or expectation is class 2. Unknown money, sign-in, deleting
  or `guards` lifts the class by one, once for all of them, up to 3. Unknown `guards` count as
  tighter and are lifted as well: class 3. A value outside of its list is unknown. All zero but the author is class 3.
- **Designs have no class.**
- **The author is never a reader,** not even as an owner. Ask `readers_may_take` before a task is given away. When the only
  owner wrote a change of class 3, nobody may take the owner's task: the caller must say so and not wait (#1490).
- **Another model.** A person counts as one, also beside another person. An agent whose model is 0 (not known) does not, and
  no agent does when the author is an agent whose model is not known.
- **Each task goes to a reader of its own.** This package does not know who has one already.
- **Split.** More than 16 tasks (46 modules, 43 in class 3, 121 of a design) mean that the work is too large. The list is
  empty and `wanted` says how many tasks it would have.
- **No author** (number 0): no list, and all else is zero.
- **More facts never mean fewer readers:** class and `wanted` never go down.

Not here: finding the facts, choosing a model by name, what a reader looks for.

| Test | Covers |
|---|---|
| `readers_count_test` | the counts at their edges, the split, the same bytes |
| `readers_class_test` | each fact, known and unknown, and the tasks of each class |
| `readers_take_test` | who may take a task |
| `readers_more_test` | 2,000 random changes that get one more fact at a time |
| `readers_fuzz` | the whole answer against a second plain computation |
