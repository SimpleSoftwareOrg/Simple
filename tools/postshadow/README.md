# postshadow

Compares drafts folded from a posting raw event file against an export of published posts.
It reads files only, never modifies a log, and performs no network calls.

## Usage

```
postshadow [options] <log-file> <export-file>
```

Options:
- `--tolerance <seconds>`: maximum allowed difference between scheduled time and published time (default `3600`).
- `--show-text`: print the first differing line of both texts when text differs.
- `--counts-only`: print only the counts table per channel and total (no post text, event ids, image names, or links).
- `--no-ignore-trailing-space`: do not ignore trailing ASCII space (`0x20`) or tab (`0x09`) on a line.
- `--no-ignore-trailing-empty`: do not ignore trailing empty lines.
- `--no-ignore-crlf`: do not treat CRLF (`\r\n`) as LF (`\n`).

`--show-text` and `--counts-only` cannot be combined.
Exit status is `0` when everything matches, `1` when any difference is found, and `2` on bad input or usage.

## Export format

UTF-8 text, LF (`\n`) line endings, one record per line, at most `4096` records.
Each line has exactly six tab-separated fields:

```
<channel>\t<event_id>\t<published_utc>\t<lang>\t<text>\t<images>\n
```

| Field | Format |
|---|---|
| `channel` | Lowercase name: `telegram` (1), `viber` (2), `google_business` (3), `facebook` (4), `instagram` (5), `manual` (6), `desk` (7), `channel_8`..`16`. |
| `event_id` | 32 lowercase hexadecimal digits (`0-9`, `a-f`), non-zero. |
| `published_utc` | UTC timestamp `YYYY-MM-DDTHH:MM:SSZ` (`1970..2199`, valid calendar date and clock time). |
| `lang` | Two lowercase ASCII letters (`a-z`), ISO 639-1. |
| `text` | Valid UTF-8, no raw control bytes; escapes: `\\`, `\n`, `\t`, `\r`. Any other escape is rejected. Max `8192` decoded bytes. |
| `images` | Comma-separated image variant names in order, or empty for none. At most `4` names; each is `1..32` bytes of `a-z`, `0-9`, `-`. |

Malformed lines (empty lines, wrong field count, invalid escape, invalid UTF-8, raw CR/NUL, bad channel/id/time/lang/images,
duplicate `(event_id, channel, lang)`, line longer than `20480` bytes, or more than `4096` records) are all listed on
stderr with their 1-based line number, and the tool exits with status `2`.
An empty export file (`0` bytes) is valid and holds `0` records.

## Log reading and comparison

The tool replays the raw event file read-only via `evreplay_run` in `fold_only` mode with `posting_system` and a
declaration-only `venue` system owning `calendar_catalog` with the seven calendar fact routes required by
`posting_foreign` and `editorial.drafting`.
It folds any routed calendar event facts present in the log into `editorial.drafting`, and logs without calendar facts
(including one-system `posting`-only logs) still replay.
It reads `editorial.posts` and `editorial.schedule` through their own selectors.

Per `(event_id, channel, lang)`:
- Active drafts are posts in state `draft`, `approved`, or `scheduled`. Closed posts (`stale`, `rejected`, `withdrawn`)
  are excluded. When multiple slots share a triple, the newest `revision` (then `updated_seq`) is used.
- `match`: matched pair with no difference.
- `text_differs`: text differs after applying only the enabled ignore rules. No case folding and no Unicode
  normalisation are ever performed. Only ASCII space and tab are treated as trailing line white space.
  The reported `text_offset` is the byte offset of the first difference in the compared text.
- `time_differs`: the draft has a scheduled time and `|scheduled_utc - published_utc| > tolerance`.
- `images_differ`: image counts, names, or order differ.
- `missing`: published record exists with no active draft.
- `extra`: active draft has no published record and its `event_start_utc` lies within `[min_published_utc, max_published_utc]`
  of the export. An empty export defines no range, so it reports no `extra` entries.

One pair may carry multiple difference kinds at once.

## Output

First, a table of counts per channel with activity and a `total` row:
`channel`, `match`, `text_differs`, `time_differs`, `images_differ`, `missing`, `extra`.

Unless `--counts-only` is given, one line follows per non-matching pair:
`<event_id_hex> <channel> <lang> <comma-separated-kinds> [text_offset=<n>]`.
No post text is printed unless `--show-text` is passed, which adds `  draft: ...` and `  published: ...` lines for the
first differing line of each text mismatch (escaped with `\\`, `\t`, `\r`, `\xHH`).

## Limits and failure cases

- Static memory only; no heap allocation, no recursion.
- Export file cap: `64 MiB`; line cap: `20480` bytes; record cap: `4096`; decoded text cap: `8192` bytes; images cap: `4`.
- Draft cap: `2048` (`POSTS_CAP`); non-matching pair cap: `6144`.
- Replay group cap: `POSTING_STEP_BYTES` (`4194304` bytes); slot cap: `4194344` bytes; window cap: `131072` bytes.
- Replay memory cap: `8781904` bytes (derived from `POSTING_STEP_BYTES`, `RAWFILE_COMMIT_BYTES`, and window size).
- Replay scratch cap: `524288` bytes; plan caps: `512` kinds, `1024` refs, `64` instances.
- Log file name must fit `RAWFILE_MAX_NAME_BYTES` (`55` bytes).
- Missing files, unreadable files, corrupt logs, skipped newer-build records, or malformed exports exit `2`.
