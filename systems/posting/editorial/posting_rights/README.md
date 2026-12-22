# posting_rights

The book of who may use the posting tool, moved out of `posting_ask` to keep that module inside its size limit:

- readers and editors (at most 128 people) and approvers (at most 64), folded from `editorial.posting_editor_set` and
  `editorial.posting_approver_set`; an empty list means nobody;
- the last 64 audit records, folded from `editorial.posting_audited`.

The code works on a `posting_ask_access` the caller owns and has no state of its own. `editorial.posting_ask` holds the book
in its state (selector `editorial.posting_access`) and decides with it. A record with a wrong value changes nothing and is
counted in `unapplied`.

`tests/posting_rights_test.c` covers granting, revoking, the limits and the audit ring; the tests of `posting_ask` cover the
rest through its handlers.
