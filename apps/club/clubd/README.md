# clubd: the club server binary

`clubd` is the club's new binary (`plan/wave5/port.md` 4.8 and H12, task T605g), in the form of the demo binary
(`apps/demo/root`): `main.c` is one call, `clubd_words(count, words)`, which
answers `fill` and `names` and gives every other word to `clubd_dispatch`; that ends in `root_main(&clubd_root_config, count, words)`. `clubd_root.h` declares the
configuration and `clubd_root.c` defines it with the club application (`apps/club/app`, T605f): the template
`club_host`, the bindings `club_bindings`, the start check `clubd_check` (`club_check`, then every block of the page against what it reads: the first one that does not fit is named and the program ends), program `clubd`, front system `CLUB_FRONT`,
issuer kind `MCP_SIGNIN_ISSUER`, the selectors `signin.keys` and `endpoints.table`, and the venue settings
`club_settings` (`apps/club/venue`, T679a: the iCash map, Viva tills and D1 brands from the credentials file), and the `/media` page. Targets: `root` (the
configuration), `status` (the commands `status` and `states` and the dispatch
`clubd_dispatch`), `words` (`fill` and `names`, which stand above `status` because its tables use it), `clubd` (the binary), `kit`
(the test kit).

```
clubd serve --dir D --port P [--origin O]... [--credentials PATH] [--media-port P --media-origin O] [--hooks-port P] [--app-dir FOLDER]
clubd status --dir D
clubd states --dir D
clubd fill --dir D
clubd names
```

`--hooks-port P` binds the public webhook listener (`ROOT_DRIVER_HOOKS`) of the inbox on loopback, serving
`/hooks/page` and `/hooks/instagram`. It reads `PAGE_SECRET`, `PAGE_TOKEN`, `INSTAGRAM_SECRET` and `INSTAGRAM_TOKEN`
from the credentials file. Without the flag no listener opens and the start lines are unchanged.

`--app-dir FOLDER` is taken and not used. The program that loads the club from a file (`club_host`) needs the word, so the command line of the service can
have it before the program changes, and after a way back.

## The key page

`clubd_keys.c` gives the root the owners' key page (`root_config.key_page`): the rules of `posting_keys`, the owner, change and
address questions of the posting system, the writers of `channels.key_changed` and `channels.key_page`, and the files
`page/keys.html`, `page/keys.js` and `page/keys.css`. It is served only with the four `KEYS_*` lines
(`lib/drv/rootkeys/README.md`). `keys_test` holds the events to the catalog; `keys_flow_test` sets, replaces and removes a
bot token on the page and looks at the next scheduled post, then searches the event file, every blob and every line for the values.
`keys_again_test` holds the page's words "switch the channel on again" to the behaviour: a post that was due without a usable key leaves
once, after a key is there and the channel is switched on, not before.
The lengths in `clubd_keys.h` are those of the three files: change them together (`keys_test`).

It gives the root the key store too (`root_config.key_store`): the same rules, the folder `posting`, and a writer that writes nothing, since
no system has an input for the picture of the store yet.

Before `clubd_dispatch` starts the server, and so before a secret is read, it sets `PR_SET_DUMPABLE` to 0: no core file, and other
processes of the same user cannot read the server's memory or open files under `/proc`. If the system refuses, one line says so and the
server runs on. `status`, `states` and `fill` read no secret and stay as they were.

## The club page

`page/club.html`, `page/club.js` and `page/club.css` are the club page in the browser (`club_page`, `club_script`, `club_style`), for the page server of
`lib/drv/pageserve`. The page starts the renderer, asks `/look` for its lines and says in one band what is wrong: sign-in over, connecting again, no
connection, picture lost. It keeps nothing in the browser but the notes of presses and types no colour: the ground is read from the renderer's own picture,
the rest are the browser's own colour names. The version of the renderer stands only in `club.html`.

**Kept awake in Safari.** Safari 26.4 and later can hold an idle worker for one second when a message comes ([WebKit bug 301665](https://bugs.webkit.org/show_bug.cgi?id=301665)), and a tap with it. So while the page is in view
the worker has a timer that does nothing, every 500 ms; hidden it has none. Only browsers on WebKit for iOS and macOS, which alone know the font `-apple-system-body`, get it (`naps`). JUI does the same for its own workers, and its
`docs/web-driver.md` says why, and when it can go. A tap in the first second after the page comes back can still wait for what is left of that second.

`page/later.js` (`club_later`, taking the place of `emoji.js`, max 26,624 bytes) is loaded only after the first picture and at most three times when it fails
to load. It holds the emoji colour probe (one at a time, making no claim until it comes; signs that need colour are shown as on a device without them), the watch of taps
(`tapWatch`), the client of the worker `page/pages.js` (start, GET page requests only, request-time + 3 s watchdog with 2 s `ping`, state restore after a restart),
kept-page age and confirmation checking on the page's thread, and menu prefetching (`ahead=1`, a server bucket of its own, 30 in 60 s for a person, of which one loaded page takes at most 28: two are left because one look may be longer on its way than the next; paused on failures until the next real page, on 429 only as long as `Retry-After` says and twice as long at each further refusal, at most a minute: another page of the same person may have used up the thirty, so this page's share of them halves, at most once a minute, and grows by three a minute, stopped for the session only on 400; after a press or saved form that empties the store, at most the first three menu pages are fetched ahead within a minute and the rest on the next real page).
After the two lists come **the pages behind the rows**: the head of `/`, `/nights` and a night names in `next` up to four pages that this person may open, in the order of their use (`plan/clubd_page_next`: the coming night, the last one, its money, what it
sold; on the night of today or an earlier one its own money and what it sold; money only where the night itself leads to it: costs are kept or the till told something). The worker asks for them one after another: first the money of the night on the screen, then the lists that name the nights (`/` and `/nights`, wherever they stand in the menu), then the coming and the last night with its money and what it sold, then what else the page on the screen names, then the rest of the menu. The first page is fetched before there is a worker: `later.js` hands its names over. They count within the same looks of a minute, and the worker goes on when there is room again; a tap cuts the look and the page is asked for again. They take a free place or that of a page of the first kind below, never another one. While nobody has opened such a page, news do not fetch it at once (every sale is news of all nights): it is asked for again when it is five minutes old, and a tap shows and renews it.
When all of these are held comes what `/menu` leads to beside the bar (on a phone the menu itself names four pages and `/menu`), and then **the rows of the page on the screen**, the first twelve, at most eight in a minute, so that news and a second open page of the person have room beside them. The worker reads both out of the page (`ROW_LINK`), so they are pages that the server itself offered to this person; they count and are kept like the pages behind the rows. A row that has changed and that nobody opened is not fetched again for that: a tap shows and renews it. One that is not allowed is left out, and deletes nothing else. A fresh opening of `/` takes at most eleven looks for an owner with seven pages in the menu, and the first rows of the next list fit into the same minute.
One look ahead is on its way at a time and a tap cuts it, so however many may go in a minute, at most one stands before a tap at the server.
**A page that is held is asked for ahead as data alone:** the look names it (`from` is its own address, `holds` its surface, stamp and weight) and the server, which finds the same stamp, answers with `stay`. The worker puts these values into a copy of the kept page and then takes the copy, so there is never half a page.
What does not fit is thrown away and the page is asked for again without `holds`, as a whole: another stamp or surface, an older mark or none, a line that cannot be read, an answer cut short. After two misfits in a row the page is asked for whole from then on. A changed layout is answered as a whole page by the server itself. `DATA_ONLY` in `page/pages.js` is the way back.
The line knows one mark of an address, so only the pages of one layout are held, that of now (`useLayout`): when the phone is turned the others are dropped and fetched anew, and their frames stay. The bar of the address and the keyboard change the height alone; on a phone the layout is as before.
At most 24 pages and 1 MiB are kept. The line holds twelve of them, those that go last first; one beside them is an old page on a tap: shown at once and renewed at once by the person's own look. Words say so only when the answer has not come after 1 s, or at once when the page is over 5 minutes old. **The order of dropping:** first a page that was named in `next` or was a row, was never opened and is so no longer; then a row; then a page of the menu that was only fetched ahead; then `/`, `/nights` or one of the named pages that nobody has opened; then a page that the person has opened; among equals the one that lay longest.
**The frames on the phone** (`ON_DISK` in `page/pages.js`; `tests/club_js_disk_test.mjs`, `tests/page_frames_test.c`). What stays on the phone when the app is closed is the frame of a page: its parts, where each value stands and its fixed words, and the stamp of these. No value is in it: no sum, name, title, date, text of an article or note, and no address of a night, article, post or product.
It is kept once for each kind of page (`KINDS`, such as `/night/*`) and layout, in the IndexedDB `frames`, which only the worker opens. At the next opening the first page comes whole as before; only when its answer has named the same person does the worker read the frames, and asks for the pages in the same order as ever, with the frame as `holds`. The server answers `stay` and the values, or a whole page. A page is kept, and can be shown, only after that answer. Within one opening the second night is asked for with the frame of the first.
- A frame is written when its stamp has changed, in one transaction, and never while the person waits for an answer. `frameOf` lets no frame through that holds a day, a sum, a long number, an e-mail, a way to one thing or out of the app, a form that may not be held (`isUnsafeForm`), the strip of a trial or the page's own address. An answer to a frame that lacks one of its values is thrown away. `/people`, `/staff`, the pages that owners make and the money of one night (its way back names the day) are not stored. A new kind of page has to be written into `page_frames_test.c`, which draws every kind with made-up people, sums and texts and finds none of them in a frame, and into `page_frames_same_test.c`, which builds two clubs that share no name, title, date, sum or text and differ in their counts, and demands the same frames byte for byte. Words that an owner writes into a built-in page with `screens` are fixed words, and stand in the frame.
- Everything is deleted for all tabs by another person, a sign-out, a 401, a 403 or 404 of a page (but not of a row that nobody opened), and a page that is gone. Each deleting begins a new turn, and a tab of an older turn writes nothing more. A row of another person, JUI or application version is deleted with the rest. A frame older than seven days is fetched anew; at 1 MiB no new one is taken.
- A phone without the store, a full, broken or slow one (the looks ahead wait for it at most a second, the first page and a tap never) works as before. One that hangs or is full when it has to be emptied keeps its frames until the next person signs in: they hold no values. The way back: `ON_DISK = false`, which also deletes what is stored.
A page with fields is kept and fetched ahead only at `/night/*`, whose address names its own night, and only when the server gives no field a value (`isUnsafeForm` in `page/pages.js`): each field stands at `/<block>/form/NAME` and is empty there. So the nights are held. Never held are `/` and the lists with a form (what they show changes with the day), pages with a field in a row of a list (`/money/MONTH/gaps`, whose question changes while its address stays) or with a suggestion, and pages with a part that is neither in `FIELD` nor in `NO_FIELD`; `page_frames_test.c` demands that every part a block may use is in the right one. A renewal leaves a field as it stands, and a held one would be shown and sent as it was before. That holds for an open page too: words typed at `/` stay there when its night changes, so a form belongs on a page that names its night. What a person types is in the open page only, never in a page that is held, in a frame or in the worker.
`/press`, forms, and `/receipt` go straight from `club.js`. Until `later.js` arrives, if it never comes or breaks, or where no worker can start or it has died three times,
`club.js` asks the server itself, keeps no page, and fetches nothing ahead. `page/pages.js` is a worker script only (no exports) and imports two files that only the worker loads (no `modulepreload`): `page/typed.js` (`club_typed`, max 20,480 bytes: what a person is typing in a form or in the rows of a list stays while the values around it are renewed, and after a press that was done the fields it sent are emptied) and `page/line.js` (`club_line`) to hold the optional `/live` WebSocket once a `/look` head carries a valid decimal u64 `"live"` mark; without one no socket opens and requests stay as before. `club.js` talks to
`later.js` through five functions:

- `open(host)`: starts `later.js` after the first picture and returns the functions below.
- `kept(at)`: asks the worker for a kept page at `at` and returns it with its age banner text, or `null`.
- `ask(args, stop)`: sends a page GET request through the worker with watchdog and abort, or returns `null` so `club.js` fetches directly.
- `state(kind, data)`: passes flags (`flags`), opened pages (`opened`), delayed kept-page renewals (`renew`), changed-button handling (`changed`), completed looks (`taken`), a renewal that is not drawn (`behind`), cache/queue drops (`clear`, with status/Retry-After), and menu clearing (`menu`).
- `links(told)`: gives the header `Felt-Links` that belongs to what `felt("told")` gave last. `Felt` is a text in every version and the links go beside it: the page and its worker can be of two versions after a
  deploy, and the one that knows no links passes them over.
- `judge(x)`: checks a waiting press against a fresh page answer (foreground when that page is on top and sought, background in `pages.js` otherwise, paused behind no `ahead=1` prefetch).
- `felt(step, ...given)`: runs one step of `tapWatch`; the first error ends measuring for this page (`tests/club_js_emoji_test.mjs`, `tests/club_js_pages_test.mjs`, in node).

**The open line on the phone** (`page/line.js` and `page/pages.js`, both in the worker; `tests/club_js_line_test.mjs`, `tests/club_js_live_test.mjs`). The page's own thread hears one small
event (`live`) and says nothing about the line to anybody: a line that does not open leaves the page as it is without one.

- The line holds the page on the screen first, with the mark of what is drawn, and then the kept pages. News of 250 ms go in one pass: first the page on the screen (a look like any other, at
  most one in two seconds, and only from the first half of the room of `makeRate`, so that a page that changes all the time leaves the other half to the person), then the kept ones with `ahead=1`, one at a time, at most ten in a minute: the rest is for pages that are not held, because a tap on those waits for the server, and one on an old page does not. A look ahead that is
  refused with `Retry-After` holds back only looks ahead, never a tap. Nothing is fetched while the page is hidden, a finger is down or a press or look is at work.
  A phone that saves data fetches nothing ahead; the page on its screen is renewed as on every other.
- News is settled by an answer whose mark is not older. An answer without a mark settles it only when it is a whole page that was asked for after the news came.
  The mark `0` says that the server cannot tell: news with it is always news, and any answer that was asked for after it settles it, so each news costs one look.
- Close code 4001 means that another tab or device of the person took the place. The page goes on as without a line and asks for a new one only when it comes into sight again or the network
  comes back, so that more tabs than places do not push each other out.
- The greeting names the person (`me`, the same words as in the first line of a page). Another one than the page's is only a doubt: the line closes and is asked
  for again as after 4001, and the page on the screen looks once in silence. The `me` of that look decides: another person loads the page again, the same one goes on without a line.
- A tab that comes into sight looks once at its page, also when the line says that it is true, because somebody else may have signed in meanwhile. That look is silent. Until one has been answered, a
  kept page that is opened is looked at too.
- A renewal with the same parts (`stay`) moves only the values. One that builds the page anew (`new`) for the address on the screen goes into the open surface: the worker compares the two pages and
  sends the values, then only the components that differ (`updateComponents`), then what is gone, so JUI keeps place, focus, caret and open parts by the names of the components. Not while a try is open.
- The words typed in a form stand at `/<block>/form`. The block of a form is therefore written name by name, in both kinds of answer, and never at `form`, whatever the server sends.
- JUI keeps components that no longer belong to the page until its surface goes. They become empty texts, count in the `weight` that the page tells the server, and are at most 64. A page with more of
  them, over the room of the renderer, or with other settings of the surface (another catalog) is made as a new surface, as every page is without the worker. From a renewal by the line that is not drawn once the
  reader has touched the page: it counts as stale, and the next look for it (a press, coming back) shows the new one. A page that is no longer allowed is always replaced.
- What the phone has sent proves nothing. Each list of held pages asks for an answer (`ask`), and a page is current only when the server has spoken since the page's mark was sent, and in the last 22 s.
  A held page that is not is an old one on a tap. No word in 5 s: the line is closed and asked for again with the growing waits, and then the phone waits 15 s, because the network may only be slow, until five answers in a row have come within 2 s. A miss right after waking says nothing of the network: the socket is dead, and a new line is opened at once. Any word, also a late one, proves the line.
- **After an own press** nothing from before it is shown. While a press or a form is on its way, a held page and the one below on the way back count as not held: a tap asks the server. When it is
  answered, looks on their way are dropped (one of the person is asked for again) and the line gets the whole list at once with a number (`list`). Its word `checked` for that very number comes after
  `changed`: what it did not name is current again, what it named is never shown and its data are fetched first. What the head does not call `"late":false` or has no mark goes at once.
  No line, no word in 5 s, a line that closes, a server without lists, an end that nobody knows, or a press of which a later look tells: the store is emptied, and at most three pages are fetched ahead within a minute.
- **The page comes with the press.** The look that would follow goes out at the same moment as the press, marked `from=ADDRESS?with=press` (`,with=press` when the address has a question
  mark) and with the number of the press first in `was`. The application keeps it until that press has ended, then begins it as any other look, with the rights and the clock of that moment.
  It is drawn only when its own head says `done` for that number, the press was answered `done` too, and address, layout and the count of own presses are still the same. Otherwise it is thrown away and the
  look follows as before. None goes out when another press waits behind this one, none after a press that was answered and not done until one is done again (each costs one of the looks a minute), and after two in a row that were of no use (a server of before) none until the page is loaded again.
  A form asks first, so its look goes with the yes (`sendForm` in `club.js`), is drawn after the fields it sent are emptied, and nothing is renewed in between. When the page of the form fails after a press that was done, the one that came along is dropped and the server is asked once; the person is told that nothing was sent only when nothing was. While a yes is on its way the worker fetches nothing ahead, as during any press. The form belongs to the page it was drawn on (`drawnAt`): what it says and what it empties never goes to a page that came since. An end that is lost, or a yes that came too early, counts for nothing: the next one takes its look along again.
  Without the line none goes out before the first mark is known: that mark may count a change that the page of the press does not show yet.
  The server: `press_ends/README.md`, `page_press_with_test`; the page: `later.js` (`pairs`), `tests/club_js_live_test.mjs`.
- A page that was true on the line until the line closed ages from that moment. When the line has not come back in 5 s, the page on the screen is renewed once, in silence. A renewal that fails for want of an answer is tried again in silence for 30 seconds.

**How long a tap took** (`tapWatch` in `page/later.js`, `tests/club_js_felt_test.mjs`). When the server numbers its answers (`Request-Number`) and JUI
measures (`felt: true`), the script notes for each tap that asks for a page or presses: its kind, the times to its one or two requests and their answers,
the numbers of these answers, and from JUI the first picture after the finger and the picture with the answer. A tap that ends in another way (failed, left for another tap, page hidden) has
the time until then: the person waited at least so long. The same tap again while its look runs is no new one, and the first goes on counting. At most eight taps wait in memory, never on
the device; four go with the next look in the header `Felt`, and what is left when the page is hidden goes once with `POST /receipt`, four in each. Nobody waits
for that answer and there is no second try. A look that no finger caused is no tap, and forms (`page/form.js`), which may ask a question first, are not
measured. The last number of a tap holds two things: how many taps before it were left out, and 100,000 times what the tap met at the worker: 1 a held page that was current, 2 a held one that was old,
3 none, 4 more when the looks ahead were at their limit then, 0 not said (a press, a page that was still below, a tap left at once, an older script). The first error in it ends it for this page: every request, line and word is as without it. After go, back and next too the script says
`juiAnswered`, in the same stream as the lines of the look, so that the picture with the lines is the one that counts.

**Where a tap waited.** Beside `Felt` goes `Felt-Links`: six times for each of its taps, in the same order. The rest since the last finger was lifted; from the browser's own time of the
finger until this script heard of it, down and up; from the lift until JUI took it, until it gave the action on, and until this script heard the action. A tap by key has no finger, and one
that was not drawn none of the six: 0. So has a rest that is not known: another finger was still down, or its lift was never heard.
`Felt` stays as it was, so an older server counts every tap of this page, and this one every tap of a page from before: no order of the two costs a report.

The server's half is `clubd_page.c` (who asks, which page, its words) and `plan/clubd_page_reads.c` (the reads). `/` shows the first page,
`page/first.json`: the own shift that runs or comes next in one sentence, the nights of this day with their hour under "Tonight", ten coming nights, fourteen own shifts and the
links of `PAGE_LINKS`; its title is the day, which changes at 07:00. The page of an article, a post, a menu group or a drink has its name as the title when this person may see it (`blocks_name_thing`). A page below 360 px gets
`page/first_narrow.json`, where each name stands below its day; `page_first_test` holds that nothing else differs. The page is one column of at
most 720 px at the left; the wheel moves it from the ground beside it too. The reads are `shifts.mine` and `calendar.upcoming`,
whose argument `later` asks for the nights of this day (0) or of the later days (1); without it come all. A night that still runs is one of this
day until it ends, and an event of the morning belongs to its own day (`calendar_view`, "Named columns for a screen"). The reads are taken from the
state at the moment of the look: a look is no event, writes nothing and calls no other server.

- Only the columns that `first.json` shows leave the server, and the `id` of each coming night, which the button below the list sends back. The identity
  of tonight's night and of a shift and the `title` of the next shift stay here, because the page does not need them.
- An empty block "Tonight" says "No night is planned for tonight.", or "Nothing more is planned for tonight." when an event of this day has ended
  already (`page_tonight_test`).
- "Show the next ones" stands below the coming nights when there are more than ten. The script then asks for `/?after=nights.<id of the last one>` and gets
  the page with the nights behind it and the button "Back to the first"; the place stands in the script only, so a page loaded anew starts at the first
  night. Any other name behind `?` is refused with 400. The other lists have no such button and say how many more there are.
- A link of `PAGE_LINKS` that cannot be opened safely is left out at the start, so the page itself always comes (`page_links_test`).
- A person is known by the e-mail of the sign-in, and only by it: nobody is added and nothing is changed. An unknown e-mail and a person who was
  removed get the same page: "This sign-in is not known here. Ask an owner of the club.", without a name,
  a link or `PAGE_NOTE`. For somebody known every other address has the sentence "There is no such page for you."
- **Every known person of the club gets the page, not only an owner.** Until pages can be opened one by one, the sign-in list in front of
  the server decides who comes in. `CLUB_OWNERS` decides here only that the port opens at all and that the link `keys` is shown to owners.
- The hour's line names a look `tonight`, or `other` for everything else.
- **The viewer.** `PAGE_VIEWER_CLIENT_ID` (`lib/drv/rootpages`) may name one login that is no person and only looks. It gets the first page as "Viewer, look only": the nights, and in
  the place of everything else "Not for this login: the shifts." `front_needs.viewer` says which reads are open to it, and a new one is closed until it is named there. Of a night it gets
  `id`, `title`, `day_words` and `start` and nothing else (`clubd_page_viewer_columns`), whatever `first.json` comes to show. It gets no
  name, no address, no `PAGE_NOTE` and of the links only `site`; a new link is closed too. It counts nowhere as a person. Each of its looks is one journal line with the hour and the count.
  Only the viewer may ask for the standard page of an area: `at=/?area=bar`, `door`, `host`, `events` or `office`. Today they are all the same page, and the page says so.
- The lengths in `clubd_page.h` are those of the three files: change them together (`page_test`).

How long each request took is written to `times/` in the data directory, for no person and not in `events.raw`
([`lib/io/reqtime`](../../../lib/io/reqtime/README.md)); `REQUEST_TIMES=off` in the credentials file switches it off at the next start.

### The pages of several blocks

`PAGE_BLOCKS=on` in the credentials file puts the pages of `lib/view/pageblocks` in the place of the first page; without the line, or with `off`, everything
above stays as it is, byte for byte (`page_blocks_same_test`). Any other word is said as "PAGE_BLOCKS is left out" and counts as off.

- **Pages**: every page is a document. `apps/club/screens` puts the built-in ones and the kept ones into one table of addresses, by name; `plan/clubd_page_plan.c`
  takes the page of the address, asks for each of its blocks whether this person may have it, and gives it its title, settings, words and key `b<number>`.
  A new block or a new page needs no C as long as the reads and facts it names exist. A kept text that no longer fits is passed over: the built-in one of
  the same name stands in its place, and the owners see a line that says so; a new page that does not fit has no address.
- **A try is a mode** (`?try=<number>` behind an address, `plan/clubd_page_try.c`, `plan/clubd_page_strip.c`): every page as it would be, for
  owners alone, with the strip of `lib/view/blockpage/strip` always in sight. `?try=<number>.before` is the same page as it stands for everybody, with the
  same strip. The server keeps no memory of the mode: the page script (`carried` in `page/club.js`) puts the word behind every address of ours it goes to, never
  behind one of another site, and `page/try.js` (fetched with the first address in a try) turns Before to After in the open page, so that its place stays.
  What changed is worked out by `lib/view/screendiff` from the tried document and what stands now, never from the reason; what differs is marked with a word
  behind the title of a block and with a dot in the menu. Discard and Keep are presses (`screens.drop`, `screens.keep`), each asked once; Keep is missing when
  somebody has changed the same document since. Only an answer ends the mode: when the try was kept or dropped, the head line has `ended` with the words, and
  the script takes the word out of all its addresses. What was done stays to read until it is closed or another page is opened. A failed request ends nothing. Everybody else, the one who tried it and is no
  owner any more too, gets the page that stands, with `ended` and without a strip, in the same words for every number; a number that cannot be read gets them too, however long it is, as long as
  the whole address has at most 128 bytes.
  Titles and reasons go through `blockpage_clean` wherever they are shown, in the strip and in the questions of Keep and Discard: one line, no hidden signs.
  Known limits: when the title itself changes, the question names only the new one; Keep and Discard are drawn also while presses for screens are switched off, and then
  say that they do not work; an address that would grow above 128 bytes goes on without the try; on a very low phone both stand behind the list, which must be opened first.
- **Rights stand outside the documents.** The need written in a document hides more, never less: each read, and the class of each column a document shows, is
  judged for the person at each look, for built-in, kept and tried documents alike.
- **Fresh without a reload**: the script asks `/look?mark` every 10 seconds; the answer is the number of the newest change of the screens, for owners
  one that a try and a dropped try move too. When it moved, the
  page asks for its look again, as after any other change. The login that only looks does not get it.
- **`/menu`** lists every page of the menu that this person may open, as buttons, at every width (`lists_pages`), above the links to other sites. The other pages
  do not. `page_menu_test` holds the bytes of the other four.
- **Desk** (`clubd_page_blocks_desk.h`, handed in with every call; the linked program keeps its one desk in `clubd_page_blocks_held.c`): one place for each of the eight connections, and one arena for all, because a call of the page server ends before the next begins.
- **Open line** (`live/`): with `--line-port` and the new pages (`PAGE_BLOCKS=on`) the first line of an answer of `/look` has `live`, the mark of the
  watcher (`pagewatch/README.md`) from before the page was read, so it is never newer than what the page shows. The line asks the same function
  (`clubd_blocks_line.mark`), and `state` gives `changed`, `gone` or the same for a page; passing minutes are no change. No `live`: no line in this program, an
  address with `try=`, a page that is not there or not for this person, or a watcher that is not sure. A log that cannot be read ends the marks; the watcher
  begins again at its end in the next minute, with higher marks. The follower's buffer holds the largest group (4 MiB) and stands in the room of the page.
- **Room of the host** (`clubd_page_room.h`): both pages can stand in one room that the host gives. `told` clears it and writes nothing into a room that does
  not fit. `clubd_page_room_check` does not refuse a room in use, because after a restart it still holds the last run and cannot be told from one; it keeps which
  pages are off.
- **Documents are read once**: the desk owns the shelf (`lib/view/screenfile/shelf`, about 8.4 MB). At the start it takes every document of the program, 3.7 MB; kept
  ones and tries come from their first look. A document is found by its own bytes, so after a keep, an undo or a try no look can meet an older one. When the shelf is
  full, a document is read as without it; room is made when no page is being drawn.
- **States** (`clubd_page_state`): each state is read in the system that owns it: the menu in money, the recipes in trade, all others in the venue.
  A state with no known system is not read. `clubd_page_store` counts the events of the systems the blocks of this page read (`face_states.c` names the
  states of each read, including `system.*` and `posting.key_store`), so the menu moves a look at the bar and leaves the other pages alone. For pages that
  open `system.*` or `posting.key_store` for an owner, `blocks_now` adds a small 64-bit mark of the shown non-event values (rounded as shown for request
  times, days not read and table rooms; key-store availability and card state). A state whose system is not counted is refused.
  All reads come from the state of the moment and answer at once, so none is late today. When an event of the venue comes during a look, the look begins anew.
- **Who**: a person whom the venue knows gets these pages, and so does the viewer. An unknown e-mail and a removed person get today's answer from today's desk,
  with the same bytes, one at a time; a second one waits.
- **The viewer** sees here what an owner sees, and is no person: no name, no `PAGE_NOTE`, no link but `site`, no shift, no article to read, no event from any look.
  Articles marked "Owners only" and prices that wait for the till are open to it on purpose: the owner decided that this login includes everything on these pages. Where a page would
  tell a person how to get a right, it says "This login only looks."
  Four lists hold it, each closed for what is new: the pages (`plan_viewer_pages`), the reads (`front_needs.viewer`), the classes of columns (`viewer_classes`: open and
  money) and the documents of the blocks. `page_viewer_all_test` holds by name the columns each page sends and every column its blocks can draw, filled or not, so one column more is red.
- **Rights** are asked at the start and again when something changed. Somebody who is removed during a look gets no page (503).
- **Links**: `PAGE_LINKS` is `name[:need]=https://...`; `plan/clubd_page_need.c` knows the needs `everyone` and `owner`. Without a need `keys` is for owners and every other
  link for everyone. An unknown need opens no page server. A link that this person may not follow is not on the page, and the block `links` is left out when nothing is left for it.
- **Switches** (`PAGE_OFF`, `PAGE_PRESS`): read at the start only when `PAGE_BLOCKS=on` (so `page_first_test` stays unchanged when `PAGE_BLOCKS` is off). `PAGE_OFF` accepts the patterns of `club_addresses` except `/` and `/menu`, braces and all (`/nights`, `/shifts`, `/bar`, `/knowhow`, `/posts`, `/night/{night}/money`, `/money/{month}`) and closes each named page and every descendant by `parent` across multiple steps; off pages are absent from the menu, `/menu`, and link targets, ask no reads, and return the closed answer ("There is no such page for you."). `PAGE_PRESS` accepts `knowhow`, `posting`, `notifications`, `money` and `screens` (`Keep` on a try), asked by `press` at each press (`clubd_page_press_on`); with no family on `/press` answers 404. `credfile` rejects an empty `KEY=` value, so omit the line or pass blanks for an empty set. Two words in it are no page: `costs` hides what the nights cost, and `system-on` opens the page `/system`, which is off for everybody as long as the word is missing (`page_system_test`). An entry of `PAGE_OFF` that this version does not know is passed over and the known entries stay applied, so a version put back does not open pages: `clubd: PAGE_OFF does not know <entry>; off: <list|none>; on: </system and everything else|/system|everything else|none>`. A bad entry in `PAGE_PRESS` leaves no family on: `clubd: PAGE_PRESS is not understood: <entry>` (`page_switch_test`).
- **A press** (packages `press` and `press_ask`, `press/README.md`, `press_ask/README.md`): takes a `POST /press` from the page server and posts `press.asked` into Front, once the list of actions with a button, the switch, the
  arguments and the room in the book are right; everything else is refused with words and writes no event. A page that is off takes its presses with it. A place (`press_seat`) holds only what an open line needs; the press at work stands in `press.book` by its
  number, so a cut line and a new press in the same place touch nothing, and a person whose press still runs gets "Your last press is still at work." The answer comes from `press.book` only: "Done." stands there after
  the tool of the owning system has answered and the log holds it. Every action but `posting.approve` goes the one way of `press_form` (`press_form/README.md`). `knowhow.read` works at once (from the `I have read this` button on `/knowhow/<number>`, which replaces the `tell Claude` line of the article when `PAGE_PRESS=knowhow` is on, the reader is a known person, and the receipts book has room); `posting.approve` opens an in-memory question via `screenasks` (`world->mono` and `world->random`, handed over by `blocks_told` through `clubd_press_ports`) and writes `press.asked` (`PRESS_KIND_ASKED`) only on *Yes*, after the wait of 1.5 s; the question names everything on the sheet that the yes covers (`press_ask/README.md`); `money.set_income`, `money.set_cost` and `screens.keep` ask first; `posting.schedule` and `notifications.mark_done` are still refused. The person is the one who signed in with this
  request, so none of the events that look for a caller is written. `page_press_test` and the `page_press_ask_*` tests hold all of this.
  `tests/club_js_press_test.mjs` runs the page script's side of a press in node, `club_js_was_test.mjs` the notes of presses, `club_js_emoji_test.mjs` the emoji file and, through it, `club_js_form_test.mjs` the forms (`page/form.js`, loaded with the first press on one) and `club_js_felt_test.mjs` the times of taps, `club_js_try_test.mjs` the mode of a try, `club_js_pages_test.mjs` kept pages and calm taps, and `club_js_calm_test.mjs` a 200-seed random run over calm taps: the job `checks` starts the first three and so runs all six, by hand it is
  `node apps/club/clubd/tests/club_js_press_test.mjs` from the root of the repository. No target of the build runs it.
  In `page/club.js`, `page/press.js` and `page/notes.js` (loaded with the page via static import and `modulepreload` so they are ready at the first tap, served for both the old and the block pages), `_press` takes `action.metadata.extensions.org_simplesoftware_jui_press` when it matches 16 lowercase hex digits, `-`, and decimal 1 to 4,294,967,295 without a leading zero (written as the 16 hex session digits plus the count zero-padded to 16 hex digits), or else draws 16 random bytes with `crypto.getRandomValues` as a 32-char hex `number`; a tap that shows a kept page sends no `/look` at once (`later.js` waits 600 ms on top, and not at all for an old one, with the newest winning, skips renewal if fetched less than 5 s ago with the same mark, and starts renewal at once on a press; returning to an old kept page always renews it); `makeRate` in `notes.js` is the single gate for `/look` (at least 2 s between renewals of kept pages, at most 30 looks in any 60 s excluding first visits of unkept pages, honoring `Retry-After` for every status without coming back or going online shortening it, re-arming early timers when returning visible; `429` stops all background worker requests even if aborted; `503` and `409` on `/look` wait silently with `press.js` pauses for 30 s while a page is shown before showing `"Connecting again."`, keeping today's words before the first picture); `notes.js` caches parsed `was.*` notes in memory (renewed on own writes and the `storage` event, with `spare` taking precedence over `localStorage` when writes fail), writes each press note immediately with `q` holding `{tap,thing,seen}` while unsent (stripped right before `POST /press` so an in-flight press is never mistaken for unsent), plus `source` and `unchecked` when a check is needed (so adopted presses are always checked before sending; old notes without `source` send only within 60 s of the tap, else end `"unsent"`); `press.js` queues presses first in, first out (up to 50 total; beyond 50 shows "One moment. Your last press is still at work.") with each keeping its `number`, `tap`, `thing`, `seen` and page snapshot; a press waiting for a fresh page stays in the same queue across taps, back, failed looks, and lost connection, is judged once against a fresh answer of its page (in the background via `pages.js` before `ahead=1` prefetch if the person left, sharing one in-flight/cached 60 s answer across presses waiting on the same page, with check and page timestamps taken when the request began and a crash or silent worker treated as a failed try `{st:0}`), is never sent when its button or thing changed (renewing the page if on top from a background check, keeping the short notice `"The page has changed. Tap again."`), and presses waiting past 60 s are judged again up to 10 minutes before ending as `"Not sent. It waited too long."`; sends `POST /press` one at a time with `{"tap","thing","seen","number"}` (10 s timeout, `credentials: "same-origin"`, `redirect: "manual"`, `try`/`finally` recovery and a 10 s cap on follow-up look/feed waits); re-reads storage after every wait so an already-ended or taken-over note is never sent or overwritten; batches follow-up looks so quick `done` presses trigger one look after the last `done` or at most every 1 s while the line is long (clearing held `waited` notes on pause and running the owed look when the pause ends or the person navigates away); keeps waiting presses across page changes; drops queued presses that do not carry the signed-in person's exact `m` (including empty `m`); adopts another tab's fresh `q` notes only once at the tab's first look after load and reports expired ones as "Not sent. It waited too long." with `Open` for another page; retries status `0` with the same `number` only while visible and at most 120 s old before showing "Not known whether it was done"; keeps the line on `401` (dropping only presses waiting for their first check, never `unsure` presses) and asks for sign-in; treats `409`, `429` and `503` as not taken and waits silently for `Retry-After` (clamped to 1..60 s per timer step; without it, 10 s for `429` and 1, 2, 5, 10 s for `409`/`503`, never cut short by `resume`); treats `400`, `403`, `404`, `405`, `413`, `415` and unexpected 200 outcomes (except `"unknown"`) as `not_done`; renders empty refusal words as `UNSURE`; and sends `updateDataModel` `/answers: []` only when no other press (active or queued) waits on the same surface, keeping deferred releases for surfaces still in `pages` and replaying them if an in-flight look fails or returns identical lines. A `mark` change during 429 still sends `forceMark`. When the action carried a valid number and the person is still on the page, `juiAnswered` is sent once with the original text (and every `_go` tag is answered exactly once).
- **Frame**: `page/club_wide.css` is `club.css` with 1,440 px and the page in the middle (`page_test`). JUI keeps the 16 px beside the page itself (`page: true`), so the frame has none; only at 600 px and more it leaves 16 px above, because a `Row` as the root gets none from JUI. The column of at most 840 px stands beside the menu, 24 px from the top.
- **Notice**: it floats above the menu (`band over`); `Connecting again.` and `Still reading`, which cannot be put away, and the words that send somebody to a button of this page stand under the menu (`band under`), so that they never lie on it. `--menuHeight` is the height of the menu of JUI at 100, 150 and 200 % text; a new pin has to be measured against it.
- **Without a socket**: `club_page_compose` (`clubd_page_compose.c`) gives the same bytes as `/look` for an address, an e-mail and a moment, and tells parts, bytes and reads. It uses the places of the server: while any look runs it gives false and touches nothing.
  It uses the desk of the server, so it must not run while the server looks.

### Moves between pages

The script can already move between pages of several blocks (`lib/view/pageblocks`), told by the `stamp` in the first line of an answer. The first page of
today has none and behaves as before.

- **What it follows**: only an address that fits the line `ADDRESS`, at most 128 bytes; what stands behind `#` is cut off. The line knows only the
  shape of an address, not the pages: which address is a page, the server says, so a new page needs no new script. Anything else does nothing.
- **Move** (`_go.<address>`, or `_go` with `to`): asks with `from` and `holds`, and changes the address bar when the answer is there. The latest press
  wins: the look before is given up, and its answer is never drawn, however late it comes. A second press on the same way asks nothing.
- **Back** (`_back.<address>`, the key of the phone, the browser's own button): a page that lies below is there at once, where the reader left it, and is
  then read again. If none lies below, it is asked for. `_back` goes back in the browser's list only when the entry before is ours and is that page;
  else it leads to the page above. The server keeps one page below, so from a third level back the page comes from the server, at its first line.
- **More rows** (`_next` with `list` and `after`, `_first`): on block pages, one borderless button says `"Show <N> more"` (up to the block's `rows`), `"Show the next <rows> of <N>"`, or `"Show the next ones"` when the remaining count is unknown, with no extra sentence beside it. The address bar says `?after=<list>.<id>`, without a new entry. So the place in the list
  stands after a reload and after Back.
- **A move that fails** leaves the page and its address, and says why; it is made when the line is back. Refused with 400: "This page could not be shown."

## The words for other programs

`page/outside.txt` holds the words that programs outside this repository look for or write: the journal lines of the page server, the link
names of `PAGE_LINKS`, their separator, length and needs, the words of `PAGE_BLOCKS`, and the policy sent with every page. The line `off` ends with a blank. `outside_test`
starts the server with good and with bad lines and compares.

## The `/media` page

`page/media.html` and `page/media.js` are built into the binary (`media_page`, `media_script`) and served by
`lib/drv/mediaserve` when the server is started with `--media-port`. A person looks at a case file by its number or adds a
picture or video to a case. The page only sends what was typed; access is decided by `cases.gate` on every request. The lengths in
`clubd_root.h` are those of the two files: change them together (`page_test`).

- Parts are sent one after the other, and a 503 is tried again 3 times after a growing wait.
- When the end of an upload is not confirmed (the connection was lost, a 404, a 409 or a fourth 503), the page says to look at the case before
  sending the file again, as it may have been added. A 409 does not mean missing parts here: `done` is sent only after a 200 for each.
- A file is shown in the page (`<img>`, `<video>` with byte ranges) and never offered as a download; Close and leaving the page
  take it away. It cannot stop a screenshot, a photo of the screen, or saving a picture by a long press.
- The first 12 bytes of a file are read before anything is sent: HEIC and other unknown files are refused at once. An iPhone
  video (`.mov`) is taken. The video brands are the list of `media_sniff` (`lib/drv/media`): change both together, or a file is refused
  only after it was sent.
- There is no inline style or script, and nothing is loaded from another address.

## `clubd status --dir D`

Folds `D/events.raw` once, read-only, with `evreplay_run` in `fold_only` mode over the club template (`club_host`: its plan
tables, scratch and replay memory, which a status run never shares with a server), as `tools/dump/new` does, and prints the
system-scope selector `outside.status` of Outside in a fixed form, one line each, on standard output:

```
replay records=<n> torn_bytes=<n>
pull system=pos last_ok_utc=<s> last_failure_utc=<s> outcome=<n> running=<0|1>
pull system=access ...
pull system=website ...
pull system=viva ...
```

Times are UTC epoch seconds (0: never), so no reader parses a local time. The four systems are those of the `sync status`
view (`pos` iCash, `access` the key fetch, `website` D1, `viva`), in its order. Since every start folds `rt.started`, which
empties `outside.status`, a `last_ok_utc` above 0 is a successful pull of the server that wrote the file, since its last start:
this is what the deploy path (`simple-private` `deploy/vm`) reads from a copy of the live file to see that a new binary pulls.
A server started on a copy could not show it, as its own start empties the status.

When the file holds records of a newer build, they are skipped as the server skips them, and one line on standard error
says so: `clubd status: newer build: <s> systems, <c> catalogs ahead, <r> records skipped`. Standard output keeps its five
lines and the exit code is 0: the deploy path accepts only that exact form, so nothing may be added to it before
the deploy path on the VM accepts it.

Nothing is written: a fold-only replay only reads (`tools/dump/new`'s `no_side_file_is_written`, and `never_writes_the_data_directory`
here), and the directory is opened with `clubd_status_table`, the libc table of `lib/io/posix_fs` with every call that makes a
directory or changes a file refused (`mkdir`, `write`, `ftruncate`, `fchmod`, `renameat`, `unlinkat`: `-EROFS`; `openat` stays
libc's, since only `lib/io` makes system calls), so a missing directory is not made, and a torn tail is reported (`torn_bytes`),
never cut. Exit codes: 0 printed, 1 the directory
or the event file cannot be read (`clubd status: cannot read the event file: replay result <evreplay_rc>` on standard error) or
standard output failed, 2 usage (`usage: clubd status --dir D`). Any other first word goes to `root_main` unchanged.

## `clubd states --dir D`

Reads `D/events.raw` as `status` does (one fold-only replay, the same read-only table, no driver, no network, nothing written) and
prints every state the application declares, one line each, in the order of the declarations:

```
replay records=<n> torn_bytes=0
state system=<system> name=<subsystem/selector or selector> bytes=<n> sha256=<64 digits>
state system=<system> name=<subsystem>/declare.table bytes=<n> fixed
states total=<n> hashed=<n> fixed=<n>
```

It prints no contents. `fixed` is a state without a fold: no event can change it, so it belongs to the program and not to the log.
That comes only from the declarations (`fold_count` 0); in the club it is each `declare.table`, whose addresses change from run to
run, and `press.settings`, the program's list of actions with a button, which holds none. The last line counts them, and
`only_the_declared_tables_and_the_press_settings_are_fixed` pins the 22 and the one. Output without the last line is not complete.

Exit codes: 0 every state printed; 2 usage (`usage: clubd states --dir D`); 1 otherwise, with one line on standard error:

- `clubd states: cannot read the event file: replay result <evreplay_rc> system <n> step <n> offset <n>`
- `clubd states: newer build: <s> systems, <c> catalogs ahead, <r> records skipped`: this binary is older than the log
- `clubd states: the event file has a torn end, bytes: <n>`: take a copy that ends on a whole group
- `clubd states: cannot read the state system=<system> name=<name>`

### Comparing two versions

For a change of a fold, run the binary before and the binary after the change on the same copy of a log and compare the lines.

- The PR names every state that differs and why. Any other difference is a fault until it is explained.
- A different size is a changed layout. The same size does not prove the same layout: #209 changed `outside.status` on purpose and it
  kept its 192 bytes. So the author names the state, not the size.
- For a layout changed on purpose, compare the rows by themselves, field by field, as the hash says nothing there. All other
  states must be equal.
- **A hash of a state from the real log never goes into a public PR, a commit or a CI log**: the contents of a small state can be
  guessed from its hash. A PR gives only the names of the states that differ, their sizes and the reason.

The command line, the start-up refusals, the exit codes and the lines are those of today's `clubd`
(`systems/club/root/clubd`) minus `import` (H12): the host's root (`lib/drv/root`) gives them. Exit codes: 0 a signal,
1 a start failure, 2 usage, 3 an append to the event log failed. The signin access line keeps its prefix `clubd:`
(AW3); the club application has no `ROOT_DRIVER_DROP` binding, so the exit line `dropped <n>` (AX7) never appears.

## `clubd fill --dir D`

Reads `D/events.raw` as `status` does and says how full each fixed table is (`tools/fill/README.md`). It is a word of this binary so that
the sizes and the kinds of events are always those of the release: a report made with the deployed `clubd` cannot be older than the log.

## `clubd names`

Prints the kinds of events and their fields as [`tools/evnames`](../../../tools/evnames/README.md) writes them. It opens no folder and reads
no secret. A word of this binary for the same reason: the lake takes the names from the deployed `clubd`, and a new kind has its name from the first day.

## Tests

All but `main_test` run the real `root_run` over `lib/sim/hostsim`'s world (simulated clock, files, listener and HTTPS
transport; `tests/kit.c` stops the process on its first turn after it listens) and read the lines it said.

| Target | Tests |
|---|---|
| `usage_test` | exit 2 and the usage line for each odd command line: no command, an unknown command, `import`, no `--dir`, no `--port`, a port of 0, above 65535, with a non-digit, of six digits, each of `--port`, `--dir` and `--credentials` twice, an unknown option, a value missing, a positional word, an empty value, a value of 4,097 bytes, a ninth origin |
| `accepted_test` | the command lines that are not refused: any order, a port with leading zeros, eight origins, a value of 4,096 bytes |
| `credentials_test` | exit 1 and the line for a missing credentials file, a path without a name, a missing directory, a file over 16,384 bytes, an invalid line (named by number, never a value), a file or a start without `ACCESS_ISSUER`, without `ACCESS_AUDIENCE` |
| `access_test` | the `ACCESS_*` refusals (mode, issuer without https or host, audience too long or with a space, reader with a space) and the starts with `log` or no mode |
| `start_test` | data directory, blob directory, held lock, poisoned file, port in use (all exit 1 and no serving line), the serving line, a restart, a torn end cut and said |
| `exit_test` | exit 0 and replay `SAME`, exit 3 on a failed append, a restart after it, the low-space line and its recovery |
| `kept_test` | with a blob place as large as the data disk, `tools/list` asked three times leaves a `STORED` row; after a stop, `blobs/` emptied or each blob overwritten, the restart answers `tools/list` three times with status 200 and the first answer's bytes and says the rebuild once; with `blobs/` whole it rebuilds nothing |
| `people_test` | `serves_people_over_mcp_in_simulation`: a fixture token of `hostsim` (`tools/e2e/keys`, S2) signs `caller01` in; `people list`, `people add` and `people list` are answered over MCP and the file replays `SAME` |
| `main_test` | the production `root_main` with this configuration: `import` is usage (exit 2); an unreadable credentials directory exits 1 and makes no directory |
| `page_addresses_test` | the table of addresses is sound, a thing has one page, the script opens every one of them |
| `club_page_test` | the four files of the club page: sizes, no foreign address, no inline script, one version of the renderer, its words and what it asks |
| `page_rest_test` | the page beside the rest of the server: three hundred looks at the first page in one run of the server, seven hundred at a small one in another, and a page that always fails leave the event file, every state and every next number as without them; with a page that never ends and stuck browsers every call is answered and a post goes out |
| `page_first_test` | the first page over the whole simulated server (`page_kit`: an invented club of five people, seven nights and three shifts): what a person sees, only the own shifts, nothing for another audience, an unknown or a removed person; 100 looks beside 50 tool calls leave the event file, every state and every next number equal; 200 openings leave no place taken; a restart in the middle; lines of later pages stop nothing; without the `PAGE_*` lines file, states and lines are as in a program without pages |
| `page_blocks_test` | the pages of several blocks over the whole simulated server: what an owner, the bar, the door and somebody without a shift see on each page, one sentence for an unknown and a removed person, no block of links without an address, an unknown need, an address without a page, a list that goes on |
| `page_bar_test` | every read of every block finds the states it names, and no other, on a server filled over an invented till (`till_kit`: three groups, three products, one recipe); which systems a page counts; a change of the menu during a look leaves the bytes and the reads of the five other pages alone |
| `page_blocks_same_test` | the first page is the same with the setting missing, off and unclear; eight looks at once equal the same looks one by one; no event and no state from a look |
| `page_blocks_time_test` | the day changes at 07:00, also on both nights when the clock changes; a page made without a socket has the same bytes; an event removed before, during and after a look; a person removed during one |
| `page_line_test` | the open line through the whole program, over the simulated host: `live` in the answer; an article by another person names that page and no other; five half minutes change nothing; a page that needs an owner now is `gone` for a member; a person who is removed loses the line; after a start and after a damaged end of the log every page is looked at again once; no `live` for a try, for no page and for a page of others; without `--line-port` the answer is the same but for `live` |
| `file_line_test` | the same from the file: the calls get the room of that application; the next one, in the other room, has higher marks |
| `page_line_cost_test` | counted instructions, file calls and bytes of an idle question and of a beginning |
| `page_blocks_desk_test` | the callbacks alone: eight looks step by step in turn equal the same looks alone; the second reader of the first page waits; a dropped look makes room; a removed person loses only their own look; without an owner nobody gets a page |
| `page_flow_test` | whole walks over the simulated server: through the pages and back; an unknown person, a former one and a wrong sign-in; somebody who leaves between two looks; keys and page both on; a restart in the middle; 8 phones beside 100 calls, none mixed up; 200 looks leave every state and next number equal and no address or e-mail in the log |
| `page_posts_truth_test` | what the posts pages say, compared with what then happens on the simulated channel, story by story: the key only in the file, a lost or refused answer, a pause, a post taken back, and the server that stops between the sending and the answer |
| `page_screens_test` | a kept block and page are what everybody sees, a try only for owners with its line, a block of owners never at a colleague, a kept text that fits no more gives way to the built-in one |
| `page_menu_room_test` | the tool takes pages into the menu until all 15 places are taken, a try and a keep above that are refused with a sentence, and every page it took stands in the menu |
| `page_try_hold_test` | what the strip holds to: titles and reasons stay one line in questions, strip and links; an unreadable number ends the mode; a former owner and the login that only looks learn nothing; buttons go with the owners, the second owner too; links lead only to pages that open; an old question keeps and discards nothing newer; no document places the strip; a full strip on every page |
| `page_screens_press_test` | a new page kept by the press of an owner opens for a colleague and stands in the menu |
| `page_press_with_test` | the look that goes out with a press: in three orders of arrival it is the page of a look after the press, byte for byte; a refused press is told at once; a press that never comes, or is another person's, is waited for equally long; three wait, a fourth is answered at once, a newer look of the same person ends the older; looks that were closed keep no place; an exchange of the application answers it first; neither log nor state changes |
| `page_press_ask_test` | `posting.approve` question flow over the simulated server: off bytes unchanged, other non-`at_once` actions refused, tap then yes approves once with no event before yes, yes 50 times and after restart has one effect, early/1500 ms/300001 ms, *No* and *Next*, another person's number, edit between tap and yes, edit away and back, revoked approver right, `/posts` off between tap and yes, viewer refused |
| `page_press_ask_edge_test` | full `press.book` keeps the question open, special signs and Cyrillic roundtrip as sound JSON, missing and unseen posts return identical bytes, bad hash/not-waiting/8192/8193 text, random failure refuses cleanly, push failure after *Yes* reports `unknown` and consumes the question |
| `page_press_ask_sheet_test` | all lines of the question for five posts written out by hand, no row of the sheet lost, no post number, hash, picture address or chat number in the lines |
| `page_press_ask_sheet_change_test` | each value the hash covers changes a line; time alone changes none; the test bot is named |
| `page_press_ask_sheet_place_test` | the `Destination` line: first yes, one, all, another, some; withdrawn and live posts count, drafts do not |
| `page_press_ask_sheet_check_test` | the words of each refusal, the day moving between tap and yes, signs that need escapes, 8,192 quote signs, an unknown row |
| `page_press_ask_sheet_judge_test` | the checks no tap reaches, on sheets made by hand: a sheet not read whole, no approval facts, a text over the limit, an answer or a row that does not fit |
| `page_press_ask_frame_test` | the text in a field of its own, a hidden sign only in the title, the bot line of a channel worked by hand |
| `page_posts_count_test` | heading counts only on `posts_not_sent` and `must_read` (`posts_waiting` uses `leads`), empty/cut, no trace without posting role, two people in turn, refresh in place |
| `page_viewer_test` | the viewer over the whole simulated server: the nights with exactly the named columns and no name, shift, note or closed link; each area; every other page closed; the same bytes for a person beside it; no event, no state and no person from its looks |
| `page_viewer_all_test` | the viewer on the pages of several blocks, with links and a note set: exactly the named columns on each page and in each block, of the links only `site`, no note, every other page closed, no name, no event and no state from its looks |
| `outside_test` | `page/outside.txt` has its eight lines; the server says its words for good and bad `PAGE_*` lines, takes each link name with 200 bytes and not with 201, and sends its policy |
| `page_test` | the page and its script are the two files, whole; no inline style or script, no other address |
| `status_newer_test` | `a_newer_log_is_read_and_the_skipped_records_are_said`: a served file with an added OPEN whose first catalog lists one more kind, and two records of that kind: exit 0, the line on standard error, the five lines on standard output; `the_states_of_a_newer_log_are_refused`: exit 1 and only the line |
| `states_test` | `prints_every_declared_state_as_the_server_held_it` (each hash equals the one of the running server's own state, each line once, and the count), `only_the_declared_tables_and_the_press_settings_are_fixed` (22 `declare.table` and one `press.settings`), `the_working_memory_never_changes_a_hash`, `no_hashed_state_holds_a_memory_address`, `no_module_keeps_anything_outside_its_declared_states`; each failure exits 1 and says why: `an_unreadable_state_is_named`, `a_torn_end_is_a_failure_and_kept`, `a_failed_replay_is_a_failure`, `a_missing_event_file_is_a_failure_and_not_made`, `output_that_stops_is_a_failure` |
| `status_test` | `prints_each_systems_last_pull_as_the_server_folded_it` (a served file with the key fetch: each line equals the running server's own `outside.status`, `access` above 0, `pos` and `viva` 0), `never_writes_the_data_directory` (names, sizes and the file's bytes unchanged), `reports_a_torn_tail_and_keeps_it` (5 torn bytes reported, the file unchanged), `a_missing_event_file_is_a_failure` (exit 1, one error line, no file made), `a_sink_that_refuses_a_line_is_a_failure`, `odd_status_command_lines_are_usage` (exit 2), `a_missing_directory_is_a_failure_and_not_made` (exit 1), `the_read_only_table_refuses_every_change` (-30 for each changing call; `openat` and the read calls are libc's) |

## Refusals of today's `clubd` that this binary does not carry

- `clubd import --dir D FILE` and its usage form: `import` is H12's cut (exit 2 here).
- `the access adapter is not registered` (ACCESS_E): there are no adapters; the root checks the values itself.
- `cannot start: the clock, the listener or the HTTPS client did not initialise` has the root's text,
  `root: cannot start: ...`; `cannot open the event log: ...` has the root's `cannot open the event file: <code>`.
- The usage line has no `| clubd import ...` half.
- Added by the root: `ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters`.
