# posting_request

Reads what a call of the posting tool asks for out of its arguments. Stateless: it checks the form, never whether the post
exists or may change. `posting_ask` is its user and says the refusals.

- `posting_request_read_edit`: `edit`, with the text given as `text` or as `text_blob` (`../posting_ask/README.md`, "Text for
  `edit`").
- `posting_request_text_not_utf8`: whether arguments that are no JSON fail only because the value of `text` is not UTF-8.
- `posting_request_read_pair`, `posting_request_read_period`: `approve` and `approve_period`. A period takes at most
  `POSTING_APPROVE_PERIOD_MAX` pairs, each post once. `posting_request_has_post` looks a post up in them.
- `posting_request_read_note`: `reject` and `withdraw`. Without `reason_code` it is 1.

A reader returns false for arguments it refuses; where it takes `out_reason`, that is the `POSTING_REASON_*` to answer with.

`tests/posting_request_test.c` covers one good and the refused forms of each call, `tests/posting_request_fuzz.c` feeds every
reader any bytes. The answers to refused arguments are tested in `../posting_ask/tests`.
