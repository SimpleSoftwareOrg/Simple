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
./start.sh --key KEY_FILE --hosts HOSTS --page https://HOST/PATH --proxy /path/to/deskproxy
./page.sh https://HOST/OTHER                          # another job page while the guest runs, on a host of the same file
./stop.sh
```

- **When:** choose a time when the machine does not update or restart itself. List the hours in which it does in `DESK_NO_START_HOURS`.
- **Weekly:** `pins.sh`, `build.sh`, `selftest.sh`. The profile stays, so nobody signs in again. `start.sh` warns when the image is older than 14 days.
- **Hosts file:** one lowercase name a line, 1 to 256 lines. `*.name` is every name below `name`, not `name` itself.
- **Key file:** 16 to 512 printable ASCII characters without spaces or a line end, mode 0600. `profile.sh new` makes one when the file is missing.
  QEMU gets its path, never its content. A lost key means a new profile and a new sign-in. There is no backup, on purpose.
- `pins.sh` and `build.sh` compare every package with the signed lists and with `versions.txt`, also those already in `debs/`, before anything is unpacked.
- `start.sh` refuses: a second guest, less than 60 GB free, a start in an hour of `DESK_NO_START_HOURS`, a wrong key, a bad hosts file, a page on another host,
  a changed image, a run folder with other files, a machine without a systemd user session. When it is broken off, the guest ends too.
- `stop.sh` presses the guest's power button. Chrome closes, the profile disk is closed, the guest ends. After 20 s it is ended by force.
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
| `selftest.sh`, `test/` | the self-test, its web site, its proxy and its client. `test/altgr.json` is the keyboard table |

Outside git, in `$DESK_HOME`: `debs/` (packages), `image/` (system disk, kernel, start disk, SHA-256), `profile.qcow2`,
`run/`, `guest.lock`, `build.lock`.

## The running guest

`run/` has mode 0700, its sockets 0600.

| Name | Use |
|---|---|
| `read.sock` | the page reader. Send `read N` or `read N ["Title","Date"]`; the answer has the format of `lib/fmt/pagetree` with `"ask":N` |
| `qmp.sock` | keys, mouse, screenshots |
| `stop.sock` | the same protocol, kept free for `stop.sh`, because a QMP socket serves one client at a time |
| `vnc.sock` | the screen for the viewer |
| `media/` | the guest sees it as `/media`, read only |
| `config/` | start page and Chrome's policy, `/config` in the guest, read only |
| `config/person` | the viewer makes this file **before** it shows the screen to a person and removes it after. While it exists the reader gives no answer |
| `hosts` | copy of the hosts file, for the proxy |
| `proxy.log`, `console.log`, `qemu.log` | logs. No key, no page contents |

- **System disk:** read only. Chrome's cache and all temporary files are in the guest's memory. **Profile disk:** qcow2 with LUKS, kept.
- **The guest's memory** holds sessions, typed passwords and the disk's key. It has no swap (`MemorySwapMax=0` in a scope of the user's systemd, no root)
  and is left out of core dumps. The guest has at most 4 GB and 256 processes, the proxies included.
- **Network:** closed. The only way out is the proxy program, started once per connection as `PROGRAM --hosts FILE --log FILE`.
  `--test-host NAME SOCKET` is passed on; the name must end in `.test.example`.
- **Start page:** `file:///config/start.html`, a file in the guest, so it needs no host. Alt+Home opens it. It has one link, `Open the job page`.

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
  After a gap of more than 3 s in this watch the pages that were open are not read until they are loaded anew.
- A field for a one-time code or a new password in plain text counts as a password field when its name, id or placeholder says so (`SECRET_WORDS`).
  Chrome's tree does not show the HTML attribute `autocomplete`, so this is a guess. The rule "values only by name" does not depend on it.
- Nothing inside a field is listed. The address ends before the first `?` or `#`.
- When a person leaves (`config/person` is gone), the pages that are open are not read: they may show recovery codes. **Wait 3 s, then load the start
  page.** A page that is loaded earlier can count as the person's too and then gives `cut`; loading it once more helps.
- Chrome's own sign-in box counts as a sign-in page.
- A question of the browser itself ("Leave site?", an alert) comes as a `dialog`. The page may be missing then; the address is `about:blank`.
  Alt+Home on a form with unsaved text can ask "Leave site?".
- A date or time field has one `entry` for each part (`Month When`, `Day When`, `Year When`); an empty part has the text `""`.
- Chrome adds advice about missing descriptions to pictures inside links. The reader takes it out of the name.
- `text` is the value of a field or the chosen entry of a drop-down. In a rich text field each block starts a new line.
- Boxes are one pixel smaller at the right and at the bottom than Chrome says. Chrome rounds outwards, so a link and the text after it would share a
  pixel, and `lib/fmt/pagetree` would call the link covered.

## Not covered

- Any real site, any real sign-in, https through the proxy, a real phone, a run of many hours.
- `deskproxy` itself: the self-test uses `test/proxy.py`, which takes the same arguments.
- The file window is not in the page list. Check its effect: the page shows the file's name.
- A site that shows a secret as ordinary text on a page without a password field, for example recovery codes in a list. The reader lists that text.
- A password field that exists for less than 0.25 s, and an alert of the browser over a sign-in page: its words are listed.
- File modes stop mistakes, not a program that means harm and runs as the same user.
- `console.log` can grow to 4 GB; then the guest ends. `desk_running` holds the lock for a moment, so a start at that moment can be refused; try again.
- Nothing starts the weekly rebuild by itself.

## Before the first real account

- **Run QEMU under a user of its own, without rights to containers or root**, or on a small separate computer (O3). QEMU is the only wall between a
  hostile page and the host.
- **The key** is typed by a person and kept in memory only. Until then: a file under `/run/user`, deleted after the start.
- `qmp.sock` and `stop.sock` both give full control of the guest: keys, screen, memory. Every program of this user can open them.
- `deskproxy` refuses private addresses, and the viewer makes `config/person`.
