# tools/desk: the posting desktop

A small guest computer (KVM) with its own Chrome. A person signs in there to sites that have no API; Simple then reads the page and sends
keys and clicks from outside. No root on the host, no graphics card, no open network port.

## Use

```sh
export DESK_HOME=/srv/desk                            # any folder on a disk with 65 GB free; there is no default, the scripts refuse without it
export DESK_NO_START_HOURS="12 13"                    # hours in which no desktop starts, or none; there is no default either
./pins.sh                                             # newest signed packages -> versions.txt; look at the change, commit it
./build.sh                                            # image from exactly those packages, about 3 minutes, needs 65 GB free
./selftest.sh                                         # proof on a local test page with a throw-away profile
./profile.sh new KEY_FILE $DESK_HOME/profile.qcow2     # once: an empty encrypted profile
./profile.sh keep PROFILE                             # before a run: a copy. After it: good PROFILE or back PROFILE
filter/filter.sh build                                # the way out: Squid in a container, judged by its own test
filter/filter.sh start SITE HOSTS_FILE                # one container for each site, with that site's hosts only
./start.sh --key KEY_FILE --page https://HOST/PATH --filter $DESK_HOME/filter/SITE
./page.sh https://HOST/OTHER                          # another job page while the guest runs, on a host of the same file
./stop.sh                                             # takes about 60 s; --now does not wait
```

- **When:** choose a time when the machine does not update or restart itself. List the hours in which it does in `DESK_NO_START_HOURS`.
- **Weekly:** `filter/filter.sh pin`, `filter/filter.sh build`, then `pins.sh`, `build.sh`, `selftest.sh`. The profile stays, so nobody signs in again. `start.sh` warns when the image is older than 14 days.
- **Hosts file:** one lowercase name a line, 1 to 256 lines. `*.name` is every name below `name`, not `name` itself.
- **Key file:** 16 to 512 printable ASCII characters without spaces or a line end, mode 0600. `profile.sh new` makes one when the file is missing.
  QEMU gets its path, never its content. A lost key means a new profile and a new sign-in. There is no backup, on purpose.
- `pins.sh` and `build.sh` compare every package with the signed lists and with `versions.txt`, also those already in `debs/`, before anything is unpacked.
- `start.sh` refuses: a filter that does not answer, a second guest, less than 60 GB free, a start in an hour of `DESK_NO_START_HOURS`, a wrong key, a bad hosts file, a page on another host,
  a changed image, a run folder with other files, a machine without a systemd user session. When it is broken off, the guest ends too.
- **A run that is stopped halfway: the profile from before the run goes back.** A page can keep what was typed, in its storage or in a service worker, and send it later: at the next
  visit, or by itself with no page open. Leaving the page or a new start of the guest does not help. So: `profile.sh keep` before the run; after a run that ended well
  `good` (the copy is deleted), after any other end `back` (the copy becomes the profile, the used one is gone). Both only without a guest, and `back` before the filter opens
  again. The state stands in `PROFILE.state` before each step, so whoever was ended in between only calls the same again. `start.sh` refuses a profile whose last run
  is not finished. The copy is encrypted like the profile, with the same key, and stands beside it with mode 0600.
- **The copy from the middle of a run:** `profile.sh snap KEY_FILE PROFILE RUN_FOLDER`, 45 s after the last page and before the first key, so that a sign-in that the site has just renewed is
  in it. The guest stands still while its file is copied. The new copy takes the place of the older one only when it is whole, checked and on the disk; until then
  there are two for a moment. Nothing is ever written into the older one, so no end by force can damage it. When it fails, the older copy stays, and no run goes on.
  Ended by force between the two orders to QEMU, the guest goes on standing still: `stop.sh --now`.
- **After going back** no guest starts until a person has looked at the site and said `profile.sh seen`: the sign-in may be older, and something may have been done since.
- **Each start checks the profile's file.** Lost space, as every end by force leaves it, is given back. A damaged file starts nothing: move it aside, make a new one, sign in again.
- `stop.sh` waits until nothing has gone in or out for 5 s, at most 30 s, cuts the guest's network, waits 45 s, then presses the guest's power button. Chrome closes, the profile disk is closed, the guest ends.
  After 20 s more it is ended by force. The wait is for the sign-in: Chrome writes a cookie to the disk up to 30 s after a page has set it, and not always
  when it closes. Without the network no page can renew a sign-in during the wait. An answer that takes
  the site longer than 5 s can still be cut off, and with it a sign-in that the site has just renewed. Broken off with Ctrl-C, it gives the network back and the guest runs on.
  **`stop.sh --now`** is for an emergency: it presses the button at once, and a sign-in of the last 45 s may be lost.
  After every end by force, whatever was waited for, a person may have to sign in again.
  It touches only a folder that `start.sh` made and the QEMU of that folder. When another guest holds the desk, it stops nothing and ends with an error.

## Files

| File | What it is |
|---|---|
| `packages.txt`, `versions.txt` | what we ask for; every package with version, size, SHA-256 and address |
| `pins.sh`, `build.sh` | newest versions from the signed sources; the image from the pinned ones |
| `lib.sh` | the shared rules: free space, hours, hosts, addresses, key file, Chrome's policy |
| `profile.sh`, `start.sh`, `stop.sh`, `page.sh` | see above |
| `guest/install.sh` | makes the system in the build container, which has no network |
| `guest/boot.sh`, `guest/init.sh`, `guest/session.sh`, `guest/power.py` | start disk, first program, Chrome's session, power button |
| `guest/reader.py` | answers "what is on the page?" |
| `guest/policy.json`, `guest/weston.ini`, `guest/xkb-desk` | Chrome's rules, the screen, the keyboard (Cyrillic on right Alt) |
| `filter/` | the way out: Squid with one site's list of hosts; see `filter/README.md` |
| `viewer/` | a person's view of the desktop in a browser; see `viewer/README.md` |
| `release.py` | lets go of every key and mouse button in the guest |
| `selftest.sh`, `test/` | the self-test, its web site and its client. `test/altgr.json` is the keyboard table |
| `test/stopped.py` | when a test stops: a picture of the screen and what the reader says, kept with the logs in `$DESK_HOME/selftest-failure` or `viewertest-failure`. Only for the guest of a test |

Outside git, in `$DESK_HOME`: `debs/` (packages), `image/` (system disk, kernel, start disk, SHA-256), `profile.qcow2`,
`run/`, `guest.lock`, `build.lock`.

## The running guest

`run/` has mode 0700, its sockets 0600.

| Name | Use |
|---|---|
| `read.sock` | the page reader. Send `read N` or `read N ["Title","Date"]`; the answer has the format of `lib/fmt/pagetree` with `"ask":N`. ` links` after the question adds `"to"` to links, ` at X Y` tells what a click there reaches |
| `qmp.sock` | keys, mouse, screenshots |
| `stop.sock` | the same protocol, kept free for `stop.sh` and `release.py`, which need it for less than a second. A QMP socket serves one client at a time |
| `vnc.sock` | the screen for the viewer |
| `shots/` | where QEMU puts a `screendump`, the only folder of ours that it can fill; the desk's `--shots`. A start empties it and keeps the folder itself. Take the file over without following a link, as `screen()` in `test/desk.py` does; the desk's C program does not yet, see below |
| `qemu/` | what QEMU sees as the run folder; the four sockets are in it, and their names above are links to them |
| `media/` | the guest sees it as `/media`, read only |
| `config/` | start page and Chrome's policy, `/config` in the guest, read only |
| `config/person` | the viewer makes this file **before** it shows the screen to a person and removes it after. While it exists the reader gives no answer |
| `hosts` | copy of the filter's hosts file, for `page.sh` and Chrome's policy |
| `console.log`, `qemu.log` | logs. No key, no page contents. The connections are in the filter's log: `filter/filter.sh log SITE` |

- **System disk:** read only. Chrome's cache and all temporary files are in the guest's memory. **Profile disk:** qcow2 with LUKS, kept.
- **The guest's memory** holds sessions, typed passwords and the disk's key. It has no swap (`MemorySwapMax=0` in a scope of the user's systemd, no root)
  and is left out of core dumps. The guest has at most 4 GB and 1024 processes and threads, one `socat` for each connection included. The most we saw was 37.
- **Network:** closed. The only way out is the filter's Unix socket; QEMU starts one `socat` to it for each connection.
- **Certificates:** no certificate of ours is in the guest, and nobody may pass a warning about one. The exception are names below `test.example`, for
  the self-test, whose stand-in has a certificate that nobody signed.
- **Start page:** `file:///config/start.html`, a file in the guest, so it needs no host. Alt+Home opens it. It has one link, `Open the job page`.

**The first click and the first key on a page can get lost.** Chrome throws away every click and every key until a new page has shown its first picture, and
tells nobody. Pointer moves pass. The page can be in the reader's answers before that. Measured: 60 presses at random moments, 25 before the first picture and 35
after it; 22 were lost, every one of them before it. The start of the desktop is only the slowest case of it. So:
1. **Before the first click or key on a page** wait until it stands still: the same answer of the reader again and again for at least 1 s (`settled()` in `test/desk.py`).
2. **After every click and every text** look whether its effect shows. If not, that is an answer of its own, "not taken" (`taken()`): the run stops. Nobody presses
   again, for perhaps the press did arrive and only its effect is late.

**A slow start.** `start.sh` waits up to 180 s. Meanwhile `console.log` says every 10 s why the desktop is not ready yet, and `start.sh` repeats the last reason when it gives up.

**Keys.** No key repeats in the guest: a key that is held types one letter. So a release that comes late, on a busy host, types nothing. Send one event at a time,
20 ms apart: QEMU's queue holds 64 events and drops what does not fit, also a whole command. A drop writes `virtio_input_queue_full` to `qemu.log`. After a drop,
or when you do not know which keys are down, run `release.py RUN_FOLDER`, which repeats until nothing is dropped: a key that is still down cannot be pressed again, and Shift changes all that follows.

## The page reader

- It reads the page and what the browser itself shows. It cannot click or type.
- Parts that are below or above the screen are listed too, with their position.
- `{"cut":true}` comes instead of the end line when it is not certain: a person is at the screen, no page or two pages show, the page changed three times
  while it was read, more than 2,000 items, 262,144 bytes of field text, 65,536 bytes in a line or 1 MiB in all, or no result after 4.5 s. The header then
  has `"items":0`.
- **Values only by name.** A field has `text` only when the question names it exactly (up to 32 names) and no second field has that name.
- **Sign-in pages.** A page with a password field in any frame gives only its password fields: name and position, no text and nothing else of the page.
  It stays so until the page is loaded anew, also after "show password", and also when a site signs in without loading a new page.
  Between questions the reader looks for password fields every 0.25 s, so it knows them although nobody asked. It keeps object numbers, no names or texts.
  After a gap of more than 3 s in this watch the pages that were open are not read until they are loaded anew. The start page is still read: it is our own file.
  `console.log` says why a question had no answer (`desk: no answer: ...`), once for each new reason; a reason never holds anything of a page.
- A field for a one-time code or a new password in plain text counts as a password field when its name, id or placeholder says so (`SECRET_WORDS`).
  Chrome's tree does not show the HTML attribute `autocomplete`, so this is a guess. The rule "values only by name" does not depend on it.
- Nothing inside a field is listed. The address ends before the first `?` or `#`.
- **Where links lead** (`"to"`): only when the question ends with ` links`. Scheme, host and path, nothing after `?` or `#`. No `"to"` means the reader
  does not say: a mail address, a script, an address with a user or a port, a path over 2,000 bytes, any other that `lib/fmt/pagetree` would refuse, or
  more than the answer has room for. The row stays. Look at `"to"` before a click; a site can still send the browser on to another address. A path itself
  can hold a secret, so keep these answers as carefully as the page. A `lib/fmt/pagetree` without `"to"` refuses an answer that has it.
- **What a click would reach**: only when the question ends with ` at X Y`, a point of the screen. Chrome says which element takes a click there.
  - The first line has `"at":[X,Y]`. `"hit":true` stands on the innermost element with an action of its own at that point, and on its parts under the point.
  - **Yes:** the control's own row has the mark. The click goes to the control, or to a part of it that does nothing of its own.
  - **Covered:** the first line has `"at"`, and the control's row has no mark. Something else takes the click: a box above it, a box around it, or a
    control inside it. A "Delete" button inside a link has the mark, and the link has none. The rows with the mark say what takes the click; there can be none.
  - Chrome says which elements act, also those where only a script of the page listens for a click, `mousedown` or `mouseup`. A part inside the control
    that can have the focus counts as acting too.
  - **Two things nobody can see here.** A script that listens for `pointerdown` or `pointerup` on a part inside the control: Chrome describes such a part
    exactly like a plain one. And a script that listens further out and then looks where the click was. The answer is then "yes", the control does get
    the click, and the script hears it as well. So look what the click did.
  - Chrome leaves the label of a tick box out. When it names a link that holds such words, the link counts as covered. The label of a hidden tick box is
    in the tree and takes the click itself.
  - **Not known:** there is no `"at"`. Never click then. It is so outside the screen, on a sign-in page, with `cut`, and when Chrome names nothing on the page.
  - When the element moved while Chrome was asked, the page is read again. After the answer it can still move: ask twice, and look what the click did.
  - Ask for the exact point that will be clicked. Boxes cannot tell all this: pages wrap links in boxes and lay clear boxes over them.
  - While a window of the browser itself is open (a list, a date picker, a tool tip, a question), every control is covered: no row has the mark. A tool tip
    goes when the pointer moves away.
  - A `lib/fmt/pagetree` without `"at"` and `"hit"` refuses such an answer.
- When a person leaves (`config/person` is gone), nothing is read until the start page has been loaded again: what they left can show recovery codes.
  **Wait 3 s, press Escape, then load the start page with Alt+Home.** An open list takes Alt+Home for itself; Escape closes it. One that is loaded earlier can count as the person's too and then gives `cut`; loading it once more helps. When it
  does not come, for example because the browser asks "Leave site?", start the desktop again. Press no other key blindly.
- **After a click into a list of hints under a field** the page gets no keys, not even Escape or Alt+Home, until the next click into the page. So click a
  field before typing, every time, and read it back.
- **A picture of the screen** (`screendump`) shows what the reader leaves out. Take one only as `picture()` in `test/desk.py` does: it refuses while
  `config/person` is there and whenever the reader gives `cut`, so also until the start page is loaded again, and on a sign-in page; it looks again afterwards and then deletes a
  picture that should not be. Say why there is none.
- Chrome's own sign-in box counts as a sign-in page.
- A question of the browser itself ("Leave site?", an alert) comes as a `dialog`. The page may be missing then; the address is `about:blank`.
  Alt+Home on a form with unsaved text can ask "Leave site?".
- A date or time field has one `entry` for each part (`Month When`, `Day When`, `Year When`); an empty part has the text `""`.
- Chrome adds advice about missing descriptions to pictures inside links. The reader takes it out of the name.
- `text` is the value of a field or the chosen entry of a drop-down. In a rich text field each block starts a new line.
- Boxes are one pixel smaller at the right and at the bottom than Chrome says. Chrome rounds outwards, so a link and the text after it would share a
  pixel, and `lib/fmt/pagetree` would call the link covered.

## Not covered

- Any real site, any real sign-in, a real phone, a run of many hours. The self-test's site is a stand-in inside the filter's network.
- The file window is not in the page list. Check its effect: the page shows the file's name.
- A site that shows a secret as ordinary text on a page without a password field, for example recovery codes in a list. The reader lists that text.
- A password field that exists for less than 0.25 s, and an alert of the browser over a sign-in page: its words are listed.
- File modes stop mistakes, not a program that means harm and runs as the same user.
- **Is a guest running?** The lock `guest.lock` says yes, but never no: QEMU holds it and could give it back while it runs on. So every script also asks for the guest's scope in the
  user's systemd, whose name stands in `guest.scope` beside the lock, where QEMU cannot reach it. `stop.sh` ends everything in that scope.
- `console.log` can grow to 4 GB; then the guest ends. `desk_running` holds the lock for a moment, so a start at that moment can be refused; try again.
- Nothing starts the weekly rebuild by itself.

## Before the first real account

- **QEMU stands behind `bwrap`**: it sees the system's programs (read only), the image, the key, the profile and the filter's socket. No home, no socket
  of a container service or of the user's session, no other process, no network. For it the run folder is `run/qemu`: it can write its sockets there, `console.log` and `shots/`,
  and nothing else that the scripts read or write. It could put another socket in the place of its own, so what comes over them is never trusted. It is still the same user on the same kernel: a fault in the kernel gets past it, and whatever
  runs as this user outside the wall can reach the run folder. A user of its own without rights to containers or root, or a small separate computer (O3), is stronger.
  A host that forbids user namespaces to ordinary programs must allow them for `bwrap`; without `bwrap` the desk does not start.
- **The desk's C program follows a link in `shots/`** (`lib/io/posix_fs` opens files without `O_NOFOLLOW` and `O_NONBLOCK`), and nothing checks that the bytes are a picture. A QEMU that was taken over could so
  have a file of the user stored as a picture, or make the program wait for ever. To be closed.
- **The key** is typed by a person and kept in memory only. Until then: a file under `/run/user`, deleted after the start.
- `qmp.sock` and `stop.sock` both give full control of the guest: keys, screen, memory. Every program of this user can open them.
- The filter refuses private addresses, and the viewer makes `config/person`.
