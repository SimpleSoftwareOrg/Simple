# lib/ds/stepkey

Gives the result of a build step a name that is the same only when nothing has changed that the step can see. Pure: no
I/O, no memory of its own. It stores, chooses and starts nothing.

| Call | Does |
|---|---|
| `stepkey_sort` | brings environment, inputs and outputs of a step into their one order; the arguments stay as they are |
| `stepkey_make` | writes the bytes of a step into the caller's store and gives the key, SHA-256 over these bytes |
| `stepkey_read` | makes the same step out of the bytes |
| `stepkey_result_sort`, `stepkey_result_digest` | the same for a result: order, bytes, SHA-256 |

**The rule.** The program that runs a step gets this struct, or its bytes, and nothing else. What it needs beside it must
become a field first, or an old result is used again although something has changed.

## The step

| Field | Content |
|---|---|
| `form` | `STEPKEY_FORM`; any other number is refused. A change of the bytes, or of what a field means, needs a new one |
| `kind` | the caller's own number for the kind of step, not 0 |
| `arguments` | in the order of the command |
| `environment` | name and value; a name is not empty and has no `=` |
| `inputs` | path, mode, SHA-256 of the content; for a link, of the text it holds |
| `outputs` | the paths that the step shall write |
| `box` | the digest of `boxargs_digest` |
| `filter` | the digest of the filter for system calls, which `boxargs_digest` does not know; all zero says that there is none |
| `tools` | one digest over all tools |
| `limits` | the limits of `boxargs`, each one named |

Paths are those of `treerows`: relative, at most 255 bytes, no `.` and no `..`. Modes are a plain file, a program or a
link. No text has a zero byte.

- **Order.** Names and paths are sorted by their bytes and stand there once. `stepkey_make` changes nothing in a step: one
  that is not sorted is refused, so the program that runs it sees the same order as the key.
- **The box** names folders outside of it. When these differ from one run to the next, so does the key, and the step runs
  again without need. The caller gives such folders a fixed name before it asks for the digest.
- **A result** has the outputs with path, mode and digest, the exit code and one digest over the texts that the step
  printed. Its outputs are rows as the inputs are. The next step takes these rows and never the key of the step before it:
  equal outputs give it the same key as before, and it need not run.
- **Not checked:** a path below another path that is a file, and whether a result has the outputs that its step named.

## The bytes

A number has 8 bytes, the low byte first. A text is its length as a number, then its bytes. A list is its count, then its
rows. A digest has 32 bytes. A step is the text `step`, then all fields in the order of the table; a result is the text
`result`, the form, the outputs, the exit code and the digest of the texts. Keys are stored for good: these bytes must not
change under the same form.

`stepkey_read` takes only bytes that `stepkey_make` would write. The caller sets the four lists and their counts to the
room it has; afterwards the counts are those of the step. Its texts point into the bytes.

The store needs one byte more than the bytes themselves. No text of the step may lie in it.

## Refusals

After a refusal the key is all zero and the store has no bytes; after a refused read the whole step is zero.

| `STEPKEY_` | When |
|---|---|
| `OTHER_FORM`, `NO_KIND`, `NO_LIMIT` | the form is not ours; the kind or a limit is 0 |
| `NO_DIGEST` | a digest is all zero, except the one of the filter. `boxargs_digest` gives zeros for a refused box |
| `BAD_TEXT`, `BAD_NAME`, `BAD_PATH`, `BAD_MODE` | as above |
| `NOT_SORTED`, `TWICE` | the order; a name or path that stands there twice |
| `NO_ROOM` | the store or a list is too small |
| `BROKEN` | the bytes are cut, too long, or not those of a step |
| `NO_HASH` | the hash library failed (not tested) |

## Tests

| Test | Covers |
|---|---|
| `stepkey_key_test` | a key that a separate program computed, each single field, borders between texts and lists |
| `stepkey_order_test` | any order of the inputs, up to 1,000; the arguments keep theirs |
| `stepkey_read_test` | the way back, each cut, each changed byte, lists that are too small |
| `stepkey_refusal_test` | the refusals of a step |
| `stepkey_result_test` | the digest of a result; equal outputs give the followers the same key |
| `stepkey_fuzz` | any step comes back the same; any bytes are refused or are exactly those of the step they give |
