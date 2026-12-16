# cases.gate

Decides who may read or add an uploaded file of the case files (house system 6, `cases` slot 2; feature plan R-10, F540). The
`/media` handler checks the sign-in token and asks here with the verified email; it never decides access itself.

| Handles | Answers |
|---|---|
| `upload.asked` open | `upload.answer` 200 with the upload's number, and `cases.upload_opened` |
| `upload.asked` done | `upload.answer` 202, then the handler joins the parts and reports `upload.finished` |
| `upload.asked` get | `cases.media_seen` and `upload.serve`, a permit of at most 10 minutes |
| `upload.asked` original | the same for owners only, with its own act in `cases.media_seen`; staff who may view get the 404 of an unknown file |
| `upload.finished` | `cases.media_set`, `cases.media_seen` and `upload.answer` 200; access is decided again here |
| `cases.access_set`, `cases.erased`, `people.removed`, `people.owners_seeded` | `cases.rights_changed`, only while a permit is out |
| `cases.rights_changed` | `upload.revoked` for every permit whose person may no longer read the file |
| `people.email_set` | `upload.revoked` for every permit of that person, whatever the new email may do: the permit was given to the old one |
| `cases.erased` of a case with files, and every refused `upload.finished` | `upload.sweep` |

## Rules

- Access is `house_access`'s, the rules `cases.ask` uses: owners, and people granted the case. Reading needs view, adding needs
  contribute.
- No such file, no access, erased, nobody with the email and two people with it all get the same 404 with no other field
  set. `cases.media_seen` keeps the reason for the audit.
- Every answered request writes its `cases.media_seen` in the same step, except an allowed open (its record is
  `cases.upload_opened`) and an allowed done (its record is the `cases.media_seen` of `upload.finished`).
- A handler runs before the folds of its own event. The recheck therefore runs on `cases.rights_changed`, one event later in
  the same step, and sees the new rights.
- A grant that ends with its day is asked again at the next request; a permit given just before midnight runs out by itself, at most 10
  minutes later.
- An image is at most 8 MiB, a video 64 MiB; the checked type must fit what was announced. Four open uploads a person, 16 in all,
  32 permits. Past them the answer is 503, with a full book 507.
- An upload ends one hour after its opening and a permit after 15 minutes, by the events' own times, whatever the handler reports.
  A finish for an ended upload is refused like a missing file and records no file.
- An owner who becomes staff keeps a view that a grant allows, but loses the permit for an original. The `/media` handler has no path
  for originals yet: it may only get one when the live version and the one before both answer route 6.
- The sweep after a refused finish is for a file that was already stored and whose last item was erased while this upload was
  finishing: the sweep of the erase passes over it, and the upload did not add it, so nothing else would remove it before the next start.
- Events of an earlier start are ignored.

| Status | When |
|---|---|
| 400, 413, 415 | a wrong field, too large, another type than announced |
| 404 | see above |
| 409 | parts missing, or size and parts differ from the announced ones |
| 500, 503, 507 | not stored, no free place now, no room |

What a request adds to the event log, without the commit records of its steps (`cases_gate_log_test` pins it):

| Request | Records | Bytes |
|---|---|---|
| a file viewed, any number of ranges under one permit | 4 | 440 for a 3 MiB photo, 2,392 for a 64 MiB video |
| a file uploaded | 9 | 1,048 for a 3 MiB photo, 4,952 for a 64 MiB video |
| a refused request | 3 | 272 |

A refused `upload.finished` adds one `upload.sweep` to that.

An export (`cases_gate_export.c`) is for owners only, whoever of them made it. One that is not there, is not finished or is past its time is a 409 for an owner, and the same 404 as ever for anybody else. Each answer is one `media_seen`.

## Tests

`cases_gate_upload_test`, `cases_gate_get_test`, `cases_gate_recheck_test`, `cases_gate_original_test` and `cases_gate_fate_test` (what the store may remove, also
after a full replay) run whole host steps with `cases.keep`, `cases.media` and
`house.roles` and invented people. `cases_gate_fuzz` runs random requests, grants, erases and people changes against its own
model of who may read what: nothing is served without the right, every refusal looks the same, and no uncut permit outlives
its right.
