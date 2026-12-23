# tools/desk/viewer: a person's view of the desktop

Only a person may sign in, type codes or accept terms. The viewer gives them the guest's screen in a browser and takes it back afterwards.
Meanwhile Simple waits, and the page reader in the guest is silent.

## Use

```sh
./viewer.sh open www.site.example sign-in     # prints a link; open it in a browser on the same machine
./viewer.sh unlock                            # only after a crash: asks, then lets Simple work again
```

The link gives control of the desktop to whoever opens it first. So a person runs this command, or a program that hands the link straight to the
person and writes it nowhere: no log, no chat, no transcript of an agent.

1. The link opens a page: which site is waiting, and for what. Looking at it does not use the link up.
2. "Open the desktop" shows the screen. Above it: the site, "You are controlling this. Simple is waiting." and the minutes that are left.
3. "Finished" hands the desktop back. So does closing the page. Simple then waits 3 s and loads the start page and the
   job page anew before it reads.

- **Reasons:** `sign-in`, `code`, `check` (are you human?), `terms`, `look`. The sentences are in `viewer.py`.
- **The site** must be in the guest's hosts file. The page shows the site that Simple is waiting for. The guest's Chrome has no address bar.
- **Limits:** the link works for 10 minutes and for one connection. The visit ends after 30 minutes, or after 10 minutes without typing or clicking.
- **Keyboard:** the 95 printable ASCII characters arrive exactly, whatever keyboard or phone sends them. Other letters are left out and the page says so.
  Passwords with other letters cannot be typed. Caps Lock and AltGr are not passed on; what they produce is.
- **Clipboard:** not connected in either direction. A password manager outside cannot fill in the guest.
- `viewer.sh open` again replaces a link that nobody has used. It refuses while a person is connected or the desktop is locked.

## How it is kept safe

- It listens on 127.0.0.1 only. There is no option for another address. No program runs when there is no open link.
- The link's secret (32 random bytes) stands after `#`. The browser does not send that part, and the page takes it out of the address at once. It goes to the
  viewer in the body of one question and in a header of the connection. It is in no log and in no list of processes.
- A wrong host name, a wrong origin, and a used, old or wrong link get 403 and one line in `run/viewer.log`. The log has fixed words only.
- **The lock** is the file `run/config/person`. It is made before the console is opened and removed after it is closed. The reader in the guest sees the same
  file, so there is one truth and not two. After a crash it stays, and the machine stays idle until `viewer.sh unlock`.
- The browser may send screen requests, the pointer and plain keys. The clipboard, sound, resizing, power and raw key codes do not get through.
- **Every key and mouse button is released** when a link opens, when it is closed and when the connection breaks. `release.py` does it over QEMU's control socket
  `stop.sock`, and again when QEMU threw some away. If it does not succeed, a link does not open, and the desk stays locked at the end: a key that is still down would change what Simple types.
- No key repeats inside the guest. Keys that a person holds down, such as Backspace, are repeated by the person's own browser and arrive as whole presses.
- What a person types passes through the program's memory: no swap, no core dump, nothing written.
- noVNC is the pinned package from `versions.txt`, checked and unpacked into `$DESK_HOME`. The page loads nothing from other places.

## On a phone

Only for a phone. It must be in your private Tailscale network. **Never use `tailscale funnel`: it makes the page public.**

1. On the host: `tailscale serve --bg --https=443 http://127.0.0.1:18099`
2. Check that it is not public: `tailscale serve status` must say "tailnet only", and `tailscale funnel status` must not show it as "Funnel on".
3. `./viewer.sh open www.site.example sign-in --phone-name NAME.TAILNET.ts.net` prints a second link that starts with `https://`. Send it to yourself only.
4. On the phone, "Keyboard" shows the phone's keyboard.
5. Turn it off: `tailscale serve --https=443 off`

These commands are from Tailscale's documentation as we know it and were not run here.

## Test

`./test.sh` needs `DESK_HOME`, `DESK_NO_START_HOURS`, the built image and more than 60 GB free. The first part runs without a guest,
the second with a throw-away profile and the local test page.

**A person still has to try by hand:** a real phone (Android and iPhone): the keyboard appears, every sign of a test word arrives, delete works, turning the
phone, two-finger scrolling; a real sign-in with its code; a Cyrillic and a German keyboard; what a password manager does with the page.

## What a JUI page would take over later

The pages before and after the picture: which site waits, for what, the button, "Handed back". They become the start page of the desktop in Simple, with
the list of sites that wait, and its button makes the link. This page then opens directly with the picture. The picture, the thin bar with "Finished"
and the phone's keyboard stay here: JUI remembers what is typed, and a password must not get there.

## Not covered

- When the guest stands still for more than about a second while somebody types, QEMU throws keys away. The page then says "The desktop was too busy and lost
  a key or a click", and `run/qemu.log` has a line for each. Empty the field and type it again. We saw this only when we forced it.
- Chrome throws away a tap or a key that comes before a new page has shown its first picture. So wait until you see the page, then tap.
- Which site the guest really shows. The person sees the page, but no address. A bar with the address would need a change in the guest.
- Every program of this user can connect to `run/vnc.sock` directly. File modes stop mistakes, not a program that means harm.
- Simple itself must look at the lock before each step; the viewer cannot stop keys that others send.
