# rootpages: the composition root's page server

A part of the composition root (`lib/drv/root`). It decides from the lines of the credentials file whether the pages of the application
(`lib/drv/pageserve`) are served, and gives their driver its row in the driver table. It never stops the server: each fault is one journal
line, and the server runs on. No line holds a value from the credentials file.

| File | What it holds |
|---|---|
| `rootpages.h` | the lines, the verdict, the link names, the calls |
| `src/rootpages_lines.c` | `root_pages_judge`, `root_pages_link_next`, `root_pages_note_sound`: pure checks |
| `src/rootpages_plan.c` | `root_pages_take` (reads the lines), `root_pages_seat` (the driver table with one more row) |
| `src/rootpages_ports.c` | what a page may ask of the host (`root_page_ports`). The table of the event log's files (`log_reads`) holds the two calls that read and nothing else, so a page cannot write there |
| `src/rootpages_run.c` | `root_pages_start`, `root_pages_open` (the port, after the replay), `root_pages_end` (close and wipe) |

The application gives `root_config.club_page` (`lib/drv/rootsetup/rootclubpage.h`): the callbacks of `pageserve`, the shell, the files and
two calls of its own. `told` gets the good links, the note and the root's memory, once in each start, before the event log is opened; what it
gets stays valid until the end. `owned` is asked after the replay, before the port opens; no means that the port stays shut. `told` may be NULL. A program
without `owned` cannot say that there is an owner, so its port stays shut too.

## The lines

None has a `_HOSTS` line. Without any of them nothing happens: no output line, no listener, no driver.

| Line | Must be | Journal line `<program>: no page server: ...` |
|---|---|---|
| `PAGE_PORT` | 1024 to 65535, not the main, media, hooks or key page port | `PAGE_PORT is used by another part of this server or is no port` |
| `PAGE_ORIGIN` | `https://` and a host name, at most 256 bytes, not `KEYS_ORIGIN`, the media origin or an `--origin` | `PAGE_ORIGIN must be https and an address of its own` |
| `PAGE_AUDIENCE` | 64 signs of `0-9 a-f`, not `ACCESS_AUDIENCE` or `KEYS_AUDIENCE` | `PAGE_AUDIENCE must be the audience of the page's own sign-in` |

With some of the three missing, or only one of the lines below: `PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together`. Without
`ACCESS_ISSUER`: `it needs a sign-in with ACCESS_ISSUER`. Later: `no owner is set` (`owned` said no or is missing), `cannot listen on the port of PAGE_PORT`,
`its driver did not start`, `the program has no place for its driver`.

Six lines are optional. A fault in them is said without `no page server: `, because the pages run without the wrong part.

| Line | Must be | Journal line `<program>: ...` |
|---|---|---|
| `PAGE_LINKS` | `<name>=https://...` parted by `;`; the names `keys`, `staff`, `shift_sheet`, `site`, `store` (the base address of the key store, `https://` and a host, for owners whatever need the line names), each once; an address of at most 200 bytes without a quote that `http_url_opens` (`lib/fmt/url`) accepts, the rule the page asks too: a sound host, a sound port and nobody named before the host, since such an address shows one place and opens another | `PAGE_LINKS: the link <name> is left out`; with an unknown name the number of the part, from 1 |
| `PAGE_BLOCKS` | `on` or `off`; `on` serves `root_club_page.switched` in place of the pages the program names first. Missing is `off` | `PAGE_BLOCKS is left out`; then it is `off` |
| `PAGE_OFF` | parsed by `root_club_page.read_off` (in `clubd`, via `lib/view/pageswitch`); ignored when the chosen page leaves it NULL (`credfile` refuses an empty `KEY=`, so omit the line or use blanks) | when `off_note` is set: `PAGE_OFF does not know <entry>; <off_note>`; else `PAGE_OFF is not understood in full, known entries are kept: <entry>` or `PAGE_OFF is not understood, no known entry is applied: <entry>` |
| `PAGE_PRESS` | parsed by `root_club_page.read_press` (in `clubd`, via `lib/view/pageswitch`); ignored when the chosen page leaves it NULL (`credfile` refuses an empty `KEY=`, so omit the line or use blanks) | `PAGE_PRESS is not understood: <entry>`; then no family is on |
| `PAGE_NOTE` | 1 to 80 printable signs, a first line for practice pages | `PAGE_NOTE is left out` |
| `PAGE_VIEWER_CLIENT_ID` | the client id of the one service token that may look: 32 signs of `0-9 a-f` and `.access`, not `ACCESS_READER_CLIENT_ID`, `ACCESS_DESK_CLIENT_ID` or `ACCESS_INBOX_CLIENT_ID`; only in a program that sets `viewers` in its `root_club_page` | `PAGE_VIEWER_CLIENT_ID is left out`; then nobody is a viewer |

**Who gets a link.** `<name>:<need>=https://...` says it for this link, such as `keys:owner=https://...`. The application knows the needs
(`root_club_page.need_of`: the number of a need, 0 for none it knows) and gives a link without one its own. An unknown need is no small fault, since a link
could go to the wrong people: `no page server: PAGE_LINKS asks for a need that is not known`, wherever in the line it stands.

On success the server says exactly `serving pages on http://127.0.0.1:<port>/`. It listens on 127.0.0.1 only, for the proxy.

## Rules

- The issuer and its signing keys are the connector's; the audience and the origin are the pages' own.
- The row sits before the socket's, over the table that `lib/drv/rootkeys` made: the clock stays first and the socket last.
- The port opens after the replay and the settling, so no page is made from a half read log. Until then, and when it cannot open, the
  driver sleeps and does nothing.
- `lib/drv/rootkeys` refuses `KEYS_PORT` when it equals `PAGE_PORT`, so of two equal ports neither page opens.
- `root_pages_end` closes the port with all its connections at once and overwrites the driver's memory.

## Tests

`tests/rootpages_lines_test.c`, `tests/rootpages_lines_fuzz.c`, `tests/rootpages_around_test.c` (each value of the neighbours is read) and
`tests/rootpages_seat_test.c` (the eight tables of keys, pages and hooks) here; the whole path in `lib/sim/hostsim/tests/hostsim_pages_test.c`; the words that other programs look for in
`apps/club/clubd/tests/outside_test.c`.
