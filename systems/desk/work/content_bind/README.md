# content_bind

`systems/desk/work/content_bind` is a pure work module that fetches, verifies, parses, and binds approved job content
before a playbook run begins. It runs on `outcall.queue` as service `2`, operation `1` (`desk_blob`).

## Wire request

For each claimed blob (text blob at slot `0`, images at slots `1..4`), `content_bind` sends `POST <path>` (default
`/mcp`) with JSON-RPC 2.0 `tools/call`, tool `"posting"`, `arguments`:

- `action`: `"desk_blob"`
- `job_id`: 32 lowercase hex characters
- `lease_seq`: unsigned integer
- `hash`: 64 lowercase hex characters

The request sets `to_blob = 1`, so the HTTPS driver places the reply body in the blob store and reports its hash.

## Checks and failure reasons

- Precheck rejects missing hash or length, `has_text_blob == 0 && image_count == 0`, text over `8192` bytes, and any
  image over `1048576` bytes (`BLOBS_BYTES_MAX`, reason `"blob too large"`).
- Reply check rejects non-`OK` outcomes, HTTP errors (`404` -> `"blob missing"`, `413` -> `"blob too large"`),
  missing blob store bytes, length mismatch (`"blob length mismatch"`), and SHA-256 mismatch (`"blob hash mismatch"`).
- Text blob JSON must be an object mapping the closed field names (`title`, `short_text`, `body_text`, `event_date`,
  `event_time`, `lineup`, `dress_code`, `ticket_note`, `event_url`) to strings.
- Every decoded character must be in the 97-character US-layout key table (`0x20..0x7E`, `\n`, `\t`). Any other byte or
  code point fails the job before any step with `"text not typeable"` and the total count of untypeable characters.
- Failure emits `work.club_fail_detail` and `work.content_failed`; `club_calls` formats the report reason.

## Media staging

After all blobs pass verification, if `image_count > 0`, `content_bind` emits `work.media_stage_wanted` and waits for
`work.media_staged`. Only a matching success with `image_count == job.image_count` emits `work.run_wanted`.

## State limits

- Max text blob: `8192` bytes.
- Max image blob fetched through `lib/drv/blobs`: `1048576` bytes (catalog allows `16777216`).
- Max images per job: `4`.
- Max text fields per blob: `9`.
