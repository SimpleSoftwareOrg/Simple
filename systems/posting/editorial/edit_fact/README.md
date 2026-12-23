# editorial/edit_fact

The parts of an edit that need no call and no state, for `../posting_ask`.

- `edit_fact_copy_identity(dst, entry)`: what a new revision takes over from the post it changes: ids, start, channel, brand, kind,
  language and the hash of its source. The origin becomes a person. Revision, editor, text and pictures stay with the caller.
- `edit_fact_pack(wanted, fact)`: the request `editorial.edit_wanted` for a draft fact, by a person.
- `edit_fact_text_matches(blob, bytes, event, reason)`: whether the stored text is the one the call named, by size and SHA-256.
  Refusals: `41` no such text or another size, `42` another content. An empty text needs no stored bytes, only the hash of nothing.
