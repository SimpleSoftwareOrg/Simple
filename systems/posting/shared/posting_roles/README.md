# posting_roles

Pure shared helper for `systems/posting`: the table of who may read and who may edit posts. `posting.content` holds the rows.

- `posting_roles_set(rows, person, role)` takes one change. False, and no change: person 0, a role over 2, or a new person
  when all 128 rows are used. Role 0 frees the person's row.
- `posting_roles_of(rows, person)` gives the role, or 0 for a person who has none.
