# postshadow

Compares drafts folded from a posting raw event file against an export of published posts.
It reads files only, never modifies a log, and performs no network calls.

## Usage

```
postshadow [options] <log-file> <export-file>
```

Options:
- `--tolerance <seconds>`: maximum allowed difference between scheduled time and published time (default `900`; a whole hour, the usual fault of a wrong time zone, is therefore a difference).
- `--as <log-channel>=<export-channel>`: map a log channel (`1..16`) to an export channel (`1..16`). May be repeated up to
  `16` times; each log channel may appear once. An unmapped log channel whose number is claimed as another channel's
  export target does not compete for that export channel. Output labels mapped channels as `<log>-><export>`.
- `--week YYYY-MM-DD`: compare only the records published in the local Monday..Sunday week starting on that Monday. A record finds its
  post also when the event is in a later week.
  A non-Monday date is refused with the Monday it belongs to in the error message.
- `--show-text`: print the first differing line of both texts when text differs.
- `--counts-only`: print only the counts table per channel and total (no post text, event ids, image names, links, or
  reminder line).
- `--no-ignore-trailing-space`: do not ignore trailing ASCII space (`0x20`) or tab (`0x09`) on a line.
- `--no-ignore-trailing-empty`: do not ignore trailing empty lines.
- `--no-ignore-crlf`: do not treat CRLF (`\r\n`) as LF (`\n`).

`--show-text` and `--counts-only` cannot be combined.
Exit status is `0` only when something was compared, everything is equal and nothing was left over; see "End" for the others.

## Export format

UTF-8 text, LF (`\n`) line endings, one record per line, at most `4096` records.
Each line has exactly six tab-separated fields:

```
<channel>\t<event_id>\t<published_utc>\t<lang>\t<text>\t<images>\n
```

| Field | Format |
|---|---|
| `channel` | Lowercase name: `telegram` (1), `viber` (2), `google_business` (3), `facebook` (4), `instagram` (5), `manual` (6), `desk` (7), `channel_8`..`16`. |
| `event_id` | 32 lowercase hexadecimal digits (`0-9`, `a-f`), non-zero, or `-` for a record without an event (weekly round-up). A 32-zero id is refused with a message naming `-`. |
| `published_utc` | UTC timestamp `YYYY-MM-DDTHH:MM:SSZ` (`1970..2199`, valid calendar date and clock time). |
| `lang` | Two lowercase ASCII letters (`a-z`), ISO 639-1. |
| `text` | Valid UTF-8, no raw control bytes; escapes: `\\`, `\n`, `\t`, `\r`. Any other escape is rejected. Max `8192` decoded bytes. |
| `images` | Comma-separated image variant names in order, or empty for none. At most `4` names; each is `1..32` bytes of `a-z`, `0-9`, `-`. |

Malformed lines (empty lines, wrong field count, invalid escape, invalid UTF-8, raw CR/NUL, bad channel/id/time/lang/images,
duplicate `(event_id, channel, lang)` for event records or duplicate `(channel, lang, published_utc)` for `-` records,
line longer than `20480` bytes, or more than `4096` records) are all listed on
stderr with their 1-based line number, and the tool exits with status `2`.
Two `-` records in the same week with different `published_utc` values are allowed.
An empty export file (`0` bytes) is valid and holds `0` records.

### The line of a weekly message

`weekly_line.py` makes the line for a message without an event from its text in a file, so that no line break and no
time zone is worked out by hand. It reads the file and prints; it never writes, sends or opens the network:

```
python3 tools/postshadow/weekly_line.py telegram Europe/Berlin 2027-01-15T11:00 en round-up.txt poster-week > export.tsv
```

A clock time that the change of the clocks skips or shows twice is refused. Its test, by hand:
`python3 -B tools/postshadow/tests/test_weekly_line.py -v`. `postshadow_weekly_test` reads the same line in C.

### The lines of a channel's history

`telegram_export.py` makes the lines from the history of one channel, exported by Telegram Desktop as JSON (`result.json`):

```
W="--zone Europe/Berlin --week 2027-01-11 --trial -1000000000000"
python3 tools/postshadow/telegram_export.py table $W --name "Amber Hall" --lang en result.json > table.tsv
python3 tools/postshadow/telegram_export.py lines $W --name "Amber Hall" --channel telegram result.json table.tsv > export.tsv
```

`--name` is the name of the channel as Telegram shows it, `--trial` the number of the channel where Simple posts for trial. The export of
another channel is refused, and that of the trial channel always: Simple would be compared with itself and would always be right.

The export knows no event, no language and no picture name, so a person completes the table between the two calls: message,
language, event (`-` without one), a name for each picture (`?` until then), check. The language `skip` leaves a message out, and
the program says so. The week goes from Monday to Sunday in the time zone named; the moment comes from `date_unixtime`, never from `date`,
which is the clock of the computer that exported.

**The check** is `ok`, or `?` and what the file cannot tell: a message was edited, forwarded, sent as a reply or has the words of an earlier one;
Telegram does not show it (`unsupported`); numbers are missing between two messages (`gap:8-9`), as after a deletion; the file has
no message before the week (`begin`) or after it (`end`), so it may begin late or stop early. A person looks at the channel and
writes `ok` in place of the question mark. The words stay: an answer to another question does not count.
`lines` says every question answered with ok once more, so that the result stands beside what was believed. A missing or hidden message that the
other publisher did send makes the week a no.

Bold and other marks are said on stderr and not compared. Nothing is written when a message has no row or a row no message,
when a name is missing, when an address behind words is not shown as a whole, when a person stands behind a name (Simple sends plain
text and would lose both), when a message has neither words nor a picture, or when it holds something that this program does not know. All reasons are named at once.
Its test, by hand: `python3 -B tools/postshadow/tests/test_telegram_export.py -v`.

## Log reading and comparison

The tool replays the raw event file read-only via `evreplay_run` in `fold_only` mode, with the whole club application
(`postshadow_house`), as the server writes it. A log that a newer build has written ends with `2` and says so: use the
`postshadow` of the build that runs on the server. The library alone (`log_source.house` is `NULL`) reads the small logs of
its tests, with `posting_system` and a declaration-only `venue` system.
It reads `editorial.posts`, `editorial.schedule`, and `editorial.rules` (for the venue zone) through their own selectors.

Per `(event_id, channel, lang)` for event records:
- Active drafts are posts in state `draft`, `approved`, or `scheduled`. Closed posts (`stale`, `rejected`, `withdrawn`)
  are excluded. When multiple slots share a triple, the newest `revision` (then `updated_seq`) is used.
- `match`: matched pair with no difference, planned in Simple (approved and with a time).
- `not_planned`: a post was found, but it is not approved or has no time, so Simple would send nothing. Its words are compared as well.
- `text_differs`: text differs after applying only the enabled ignore rules. No case folding and no Unicode
  normalisation are ever performed. Only ASCII space and tab are treated as trailing line white space.
  The reported `text_offset` is the byte offset of the first difference in the compared text.
- `time_differs`: the draft has a scheduled time and `|scheduled_utc - published_utc| > tolerance`.
- `images_differ`: image counts, names, or order differ.
- `missing`: published record exists with no active draft.
- `held_here`: a `missing` record whose key also has a post in state `stale`; no active draft was compared. It stays a
  difference, and `text_differs` is never added. One stale post stands for one record only. More than one stale post
  with the same key picks the newest `revision`, then `updated_seq`, then the lower `post_id`. A post that a person
  closed (`rejected` or `withdrawn`) is looked for first and keeps `closed_here`.
- `extra`: active draft has no published record and its `event_start_utc` lies within `[min_published_utc, max_published_utc]`
  of the export records. An empty export defines no range, so it reports no `extra` entries.
  With `--week` the week itself is the range, also when the export has no record in it: `extra` is then every active
  draft whose planned time (without one, its event) lies in that week.

For posts without an event (weekly round-up):
- In the posting system, a post without an event carries the `NOEVNT\0\0` prefix checked by `posting_approval_has_no_event`
  (an all-zero `event_id` is refused by `posts_checks.c`). In the export, such records use `-`.
- Records and posts join on effective channel (after `--as`), language, and local Monday..Sunday week computed from the
  log's `editorial.rules` zone via `systems/posting/shared/posting_zone` (a log without a zone is refused, nothing is compared).
- A post's time is its planned time (`editorial.schedule`, else `entry.due_utc` when scheduled). A post without a planned
  time is a candidate only when no planned post exists for that `(channel, lang, week)`.
- A stale post without an event joins a `-` record by `(effective channel, lang, local week)`; its week is the local week
  of its planned time, else its `event_start_utc`. A stale event record joins by
  `(event_id, effective channel, lang)`.
- When multiple candidates exist, the one nearest to `published_utc` wins; equal distance picks the earlier planned time,
  then the lower `post_id`. Each post is used for at most one record.
- Export records are sorted into canonical `(channel, lang, week, published_utc)` order before matching, so export line
  order never affects the result.
- A `-` record without a post is `missing`; a planned post without a record is `extra` when its planned week lies within
  the local weeks from the first to the last export record, or in the week of `--week`. An unplanned post is never `extra`.

One pair may carry multiple difference kinds at once.

## Output

First, a table of counts per channel with activity and a `total` row:
`channel`, `match`, `text_differs`, `time_differs`, `images_differ`, `not_planned`, `missing`, `extra`.

Then, also with `--counts-only`, one line for each of these that is so:
- nothing was compared;
- published records outside the week of `--week`;
- posts planned here on a channel that `--as` replaces: they would go out there too;
- posts here without a published record that lie in no compared week or have no time;
- published records of posts that a person closed here (rejected or withdrawn, with the same words): the other publisher
  sent them, Simple would not. One closed post stands for one record only;
- published records have a post here that was held, because its event changed or its yes ended: Simple would have sent
  nothing;
- posts closed here (stale, rejected or withdrawn): for information, they do not change the end by themselves;
- the largest difference of time among the matches, in minutes;
- when a `-` record was compared: `look at the phone: the picture, the links and the order of the nights are not compared by this tool`.

Unless `--counts-only` is given, one line follows per non-matching pair:
`<event_id_hex_or_dash> <channel_label> <lang> <comma-separated-kinds> [text_offset=<n>] [sent_later_min=<n>|sent_earlier_min=<n>] [day=<YYYY-MM-DD>]`.
`missing,closed_here closed_post=<post_id_hex>` names the closed post of a record.
`missing,held_here held_post=<post_id_hex>` names the stale post of a record; with `--show-text` nothing new is printed.
The local day stands only on lines with `-`: it tells two weekly posts apart.

The last line always says what was compared and how many of each: posts planned in Simple with records sent by the other
publisher. What Simple itself sent or held back is not looked at.

## End

| Exit | Meaning |
|---|---|
| `0` | At least one pair was compared, every pair is equal and planned, nothing was left over on either side. |
| `1` | At least one difference. |
| `2` | Wrong option, unreadable export or log. |
| `3` | Nothing was compared. |
| `4` | No other difference, but something was left over, also a record of a post that a person closed here: a line says what. |
| `5` | The log holds no time zone of the venue. |

Compare a trial week always with `--week`. Without it the records alone tell which days are meant, so a week in which the
other publisher sent nothing at all ends with `3` and not with an `extra` for each planned post.

No post text is printed unless `--show-text` is passed, which adds `  draft: ...` and `  published: ...` lines for the
first differing line of each text mismatch (escaped with `\\`, `\t`, `\r`, `\xHH`).

## Example

Trial week `2027-01-11` (UTC+2), weekly post planned on `channel_10` at `2027-01-15T10:00:00Z` with text
`Amber Beats week round-up` and image `poster-week`, compared against an export record on `telegram` (channel `1`):

```
telegram	-	2027-01-15T10:00:00Z	en	Amber Beats week round-uX	poster-week
```

Command:

```
postshadow --as 10=1 --week 2027-01-11 --show-text events.raw export.tsv
```

Output (exit status `1`):

```
channel            match  text_differs  time_differs  images_differ  not_planned  missing  extra
channel_10->telegram       0             1             0              0            0        0      0
total                 0             1             0              0            0        0      0
look at the phone: the picture, the links and the order of the nights are not compared by this tool
- channel_10->telegram en text_differs text_offset=24 day=2027-01-15
  draft: Amber Beats week round-up
  published: Amber Beats week round-uX
compared: 1 pairs, planned in Simple (1 posts) with sent by the other publisher (1 records); what Simple itself sent or held back is not looked at
```

## Search bounds

- Export duplicate detection: open-addressing hash table of `8192` slots for at most `4096` records (`load <= 0.5`).
- Draft deduplication and event matching: open-addressing hash table of `4096` slots for at most `2048` drafts (`load <= 0.5`).
- Stale matching: stale event posts use an open-addressing hash table of `4096` slots for at most `2048` posts
  (`load <= 0.5`), one lookup per missing event record; probing is bounded by the `4096` slots. Stale weekly posts are
  sorted by `(channel, lang, week, rank)` with fixed-gap Shell sort (`8` gaps), then swept once beside the sorted weekly
  records: each stale post is skipped or used at most once (`O(records + posts)` steps). Used stale posts are marked, so
  each serves at most one record.
- Weekly matching: drafts and records are sorted by `(channel, lang, week, time)` with fixed-gap Shell sort (`8` gaps).
  Inside each `(channel, lang, week)` run, a two-stack sweep advances strictly monotonically: each planned post is shifted
  onto the left stack at most once and popped at most once (`O(records + posts)` steps). Unplanned fallback uses a single
  forward cursor across sorted unplanned posts.
- Line splitting and text normalization advance their cursor monotonically across input bytes (`O(bytes)`).

## Limits and failure cases

- Static memory only; no heap allocation, no recursion.
- Export file cap: `64 MiB`; line cap: `20480` bytes; record cap: `4096`; decoded text cap: `8192` bytes; images cap: `4`.
- Draft cap: `2048` (`POSTS_CAP`); non-matching pair cap: `6144`.
- Replay group cap: `POSTING_STEP_BYTES` (`4194304` bytes); slot cap: `4194344` bytes; window cap: `131072` bytes.
- Replay memory cap: `8781904` bytes (derived from `POSTING_STEP_BYTES`, `RAWFILE_COMMIT_BYTES`, and window size).
- Replay scratch cap: `524288` bytes; plan caps: `512` kinds, `1024` refs, `64` instances.
- Log file name must fit `RAWFILE_MAX_NAME_BYTES` (`55` bytes).
- Missing files, unreadable files, corrupt logs, skipped newer-build records, or malformed exports exit `2`.
