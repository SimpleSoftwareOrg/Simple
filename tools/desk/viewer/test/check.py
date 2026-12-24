#!/usr/bin/python3 -I
"""Tests of the viewer. check.py rules FOLDER NOVNC: against a made-up console, without a guest. check.py guest FOLDER: against the guest of test.sh."""
import contextlib
import http.client
import json
import os
import re
import secrets
import signal
import socket
import struct
import subprocess
import sys
import threading
import time

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE + "/../../test", HERE + "/../.."]
import release  # noqa: E402
from desk import Input, Reader, Stop, named, pass_warning, settled, start_page  # noqa: E402

VIEWER, PORT = HERE + "/../viewer.py", 18098
HOST = f"127.0.0.1:{PORT}"
ASCII = "".join(map(chr, range(32, 127)))
SHIFTED = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()_+{}|:"<>?~'
SHIFT = 0xFFE1
STARTED = []  # viewers of the first part; ended also when a check fails


def check(name, right, note=""):
    if not right:
        raise Stop(f"{name}  {note}")
    print(f"  ok  {name}", flush=True)


# ---- a browser in a few lines ----

def ask(method, path, host=HOST, origin=None, body=None, **more):
    line = http.client.HTTPConnection("127.0.0.1", PORT, timeout=10)
    headers = {"Host": host, **({"Origin": origin} if origin else {}), **more}
    line.request(method, path, body=body, headers=headers)
    answer = line.getresponse()
    data = answer.read()
    line.close()
    return answer, data


class Screen:
    """A connection like noVNC's. status is the HTTP answer; 101 means that the console is open."""

    def __init__(self, token, host=HOST, origin="http://" + HOST):
        self.line = socket.create_connection(("127.0.0.1", PORT), 40)  # six rounds of releases take 10 s on a busy host
        self.line.sendall((f"GET /screen HTTP/1.1\r\nHost: {host}\r\nOrigin: {origin}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                           f"Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Protocol: binary, desk.{token}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())
        head = b""
        while b"\r\n\r\n" not in head:
            piece = self.line.recv(1)
            if not piece:
                break
            head += piece
        self.status, self.words, self.why = int(head.split(b" ")[1]) if head else 0, [], None
        if self.status == 101:
            self.line.settimeout(None)
            self.file = self.line.makefile("rb")
            self.reader = threading.Thread(target=self.read, daemon=True)
            self.reader.start()

    def read(self):
        while True:
            head = self.file.read(2)
            if len(head) < 2:
                return
            size = head[1]
            size = struct.unpack(">H", self.file.read(2))[0] if size == 126 else struct.unpack(">Q", self.file.read(8))[0] if size == 127 else size
            data = self.file.read(size)
            if head[0] & 15 == 1:
                self.words.append(json.loads(data))
            if head[0] & 15 == 8:
                self.why = data[2:].decode()
                return

    def send(self, data, kind=2):
        mask = os.urandom(4)
        head = bytes([0x80 | kind]) + (bytes([0x80 | len(data)]) if len(data) < 126 else struct.pack(">BH", 0x80 | 126, len(data)))
        self.line.sendall(head + mask + bytes(byte ^ mask[place & 3] for place, byte in enumerate(data)))

    def greet(self, *encodings):
        """QEMU takes the pointer's places as they are only after the list of encodings."""
        for piece in (b"RFB 003.008\n", b"\x01", b"\x01", struct.pack(f">BBH{len(encodings) + 1}i", 2, 0, len(encodings) + 1, 0, *encodings)):
            self.send(piece)
            time.sleep(0.15)

    def key(self, symbol, down):
        self.send(struct.pack(">BBHI", 4, down, 0, symbol))

    def type(self, text, shift):
        """shift: as a computer sends it. Without: as many phones do."""
        for letter in text:
            held = shift and letter in SHIFTED
            if held:
                self.key(SHIFT, 1)
            self.key(ord(letter), 1)
            self.key(ord(letter), 0)
            if held:
                self.key(SHIFT, 0)

    def click(self, left, top):
        for buttons in (0, 1, 0):
            self.send(struct.pack(">BBHH", 5, buttons, left, top))
            time.sleep(0.05)

    def finish(self):
        self.send(b"", 8)
        self.ended()

    def ended(self, seconds=10):
        self.reader.join(seconds)
        return self.why


# ---- without a guest ----

class MadeUpConsole:
    """Listens like QEMU, greets like QEMU, and notes what arrives and whether the lock was there."""

    def __init__(self, run):
        self.lock, self.got, self.lock_at = run + "/config/person", b"", []
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.bind(run + "/vnc.sock")
        self.socket.listen()
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            line = self.socket.accept()[0]
            self.lock_at.append(os.path.exists(self.lock))
            try:
                line.sendall(b"RFB 003.008\n")
                while data := line.recv(65536):
                    self.got += data
            except OSError:  # the viewer was killed; the next one still finds a console
                pass
            time.sleep(0.3)  # a console that is slow to finish
            self.lock_at.append(os.path.exists(self.lock))
            line.close()

    def keys(self):
        """The keys that arrived, as (down, symbol)."""
        rest, keys, sizes = self.got[14:], [], {3: 10, 4: 8, 5: 6}
        while rest:
            size = sizes.get(rest[0]) or 4 + 4 * struct.unpack(">H", rest[2:4])[0]
            if rest[0] == 4:
                keys.append((rest[1], struct.unpack(">I", rest[4:8])[0]))
            rest = rest[size:]
        return keys


class MadeUpControl:
    """QEMU's control socket. Notes for each visit which keys and buttons went up, whether the lock was there, and how often the console was opened
    and closed before."""

    def __init__(self, run, console):
        self.path, self.lock, self.console, self.visits, self.deaf, self.full, self.log = run + "/stop.sock", run + "/config/person", console, [], False, 0, run + "/qemu.log"
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.bind(self.path)
        self.socket.listen()
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        while True:
            line = self.socket.accept()[0]
            if self.deaf:
                line.close()
                continue
            visit = {"ups": [], "lock": os.path.exists(self.lock), "console": len(self.console.lock_at)}
            self.visits.append(visit)
            try:
                line.sendall(b'{"QMP": {}}\n')
                for text in line.makefile("r"):
                    for event in json.loads(text).get("arguments", {}).get("events", []):
                        data = event["data"]
                        visit["ups"].append((data["key"]["data"] if event["type"] == "key" else data["button"], data["down"]))
                    if self.full and "input-send-event" in text:  # QEMU says yes and drops it
                        self.full -= 1
                        with open(self.log, "a", encoding="ascii") as log:
                            log.write("virtio_input_queue_full queue full\n")
                    line.sendall(b'{"event": "OTHER"}\n{"return": {}}\n')
            except OSError:
                pass
            line.close()


def viewer(run, novnc, limits="600,1800,600", *more):
    program = subprocess.Popen([VIEWER, "--run", run, "--novnc", novnc, "--site", "form.test.example", "--reason", "sign-in", "--port", str(PORT),
                                "--limits", limits, *more], stdout=subprocess.PIPE, text=True)
    STARTED.append(program)
    return program, program.stdout.readline().strip().split("#")[1]


def wait_for(what, test, seconds=8):
    limit = time.monotonic() + seconds
    while not test():
        if time.monotonic() > limit:
            raise Stop("waited in vain: " + what)
        time.sleep(0.05)


def rules(folder, novnc):
    run = folder + "/made-up"
    os.makedirs(run + "/config")
    lock, log = run + "/config/person", run + "/viewer.log"
    qemu_log = run + "/qemu.log"
    open(qemu_log, "x").close()
    console = MadeUpConsole(run)
    control = MadeUpControl(run, console)
    everything = [(name, False) for name in release.KEYS + release.BUTTONS]
    ours = "http://" + HOST
    program, token = viewer(run, novnc, "600,1800,600", "--phone-name", "desk.test.example")

    answer, page = ask("GET", "/")
    check("page: shown, nothing secret in it", answer.status == 200 and token.encode() not in page and b"form.test.example" not in page)
    policy = answer.getheader("Content-Security-Policy")
    check("page: strict policy, no address passed on", "default-src 'none'" in policy and "unsafe" not in policy and answer.getheader("Referrer-Policy") == "no-referrer")
    check("noVNC: its files are there, nothing else", ask("GET", "/novnc/core/rfb.js")[0].status == 200 and all(
        ask("GET", path)[0].status == 404 for path in ("/novnc/../viewer.py", "/viewer.py", "/novnc/vnc.html", "/novnc/core/", "/?" + token)))
    check("wrong host name: refused", ask("GET", "/", host="evil.test.example")[0].status == 403)
    check("the phone's name: only over https", ask("POST", "/turn", "desk.test.example", "https://desk.test.example", token)[0].status == 200
          and ask("POST", "/turn", "desk.test.example", "http://desk.test.example", token)[0].status == 403)
    check("wrong origin: refused", ask("POST", "/turn", origin="http://evil.test.example", body=token)[0].status == 403
          and ask("POST", "/turn", body=token)[0].status == 403 and Screen(token, origin="http://evil.test.example").status == 403)
    check("wrong link: refused", ask("POST", "/turn", origin=ours, body=secrets.token_urlsafe(32))[0].status == 403
          and Screen(secrets.token_urlsafe(32)).status == 403 and Screen("").status == 403)
    check("nothing of this made a lock or reached the console", not os.path.exists(lock) and not console.lock_at)
    turn = json.loads(ask("POST", "/turn", origin=ours, body=token)[1])
    check("whose turn: site and reason", turn["site"] == "form.test.example" and turn["reason"] == "Please sign in there." and not turn["locked"])

    screen = Screen(token)
    check("the link works, also after it was only looked at", screen.status == 101)
    wait_for("the console", lambda: console.lock_at)
    check("a link opens: every key and button goes up first, with the lock taken", control.visits == [{"ups": everything, "lock": True, "console": 0}])
    check("lock: there before the console is opened", console.lock_at == [True] and os.stat(lock).st_uid == os.getuid())
    check("second use: refused", Screen(token).status == 403 and ask("POST", "/turn", origin=ours, body=token)[0].status == 403)
    screen.greet(-258, -0x3F5E1A32, 7, -259)
    screen.send(struct.pack(">BBHH", 5, 1, 60, 89))
    wait_for("the press", lambda: b"\x05\x01" + struct.pack(">HH", 60, 89) in console.got)
    check("a tap: the pointer moves there before it presses", console.got.endswith(struct.pack(">BBHHBBHH", 5, 0, 60, 89, 5, 1, 60, 89)))
    screen.send(struct.pack(">BBHH", 5, 0, 60, 89))
    screen.send(struct.pack(">BBHi", 6, 0, 0, 14) + b"CLIPBOARD-text")
    for symbol in (0xFFE5, 0xFE03, 0xFFEA, 0x06C1, 0x0101F5A4, 0xE4):
        screen.key(symbol, 1)
        screen.key(symbol, 0)
    with open(qemu_log, "a", encoding="ascii") as file:
        file.write("virtio_input_queue_full queue full\n")
    wait_for("the word about lost keys", lambda: {"lost": True} in screen.words)
    check("the guest was too busy for a key: the person is told", screen.words.count({"lost": True}) == 1)
    screen.key(SHIFT, 1)
    screen.key(ord("/"), 1)
    screen.key(ord("/"), 0)
    screen.key(0xFFE3, 1)
    wait_for("the keys", lambda: len(console.keys()) >= 6)
    check("clipboard and raw key codes: not passed on", b"CLIPBOARD" not in console.got and console.got[14:26] == b"\x02\0\0\x02" + struct.pack(">2i", 0, 7))
    wait_for("the word about letters that were left out", lambda: {"dropped": 3} in screen.words)
    check("letters outside ASCII: left out and counted", True)
    check("a sign without Shift, typed with Shift held", console.keys()[:5] == [(1, SHIFT), (0, SHIFT), (1, 47), (0, 47), (1, SHIFT)], str(console.keys()))
    screen.finish()
    wait_for("the end of the program", lambda: program.poll() is not None)
    check("Finished: every key and button goes up, after the console is closed and before the lock is gone",
          control.visits[1:] == [{"ups": everything, "lock": True, "console": 2}], str(control.visits[1:])[:300])
    check("Finished: held keys are released", console.keys()[-2:] == [(0, SHIFT), (0, 0xFFE3)], str(console.keys()))
    check("Finished: lock there until the console is closed, then gone", console.lock_at == [True, True] and not os.path.exists(lock) and screen.why == "finished")

    program, token = viewer(run, novnc)
    began = time.monotonic()
    screen = Screen(token)
    screen.greet()
    program.terminate()
    check("closed on the host: the person is told", screen.ended() == "the viewer was closed on the host", str(screen.why))
    program.wait(10)
    check("closed on the host: the lock is given back, after 3 s at least", not os.path.exists(lock) and time.monotonic() - began >= 3)

    program, token = viewer(run, novnc)
    screen = Screen(token)
    screen.greet()
    screen.key(0xFF08, 1)
    screen.key(0xFF08, 1)
    screen.key(0xFF08, 0)
    wait_for("the Backspaces", lambda: console.got.endswith(b"".join(struct.pack(">BBHI", 4, down, 0, 0xFF08) for down in (1, 0, 1, 0))))
    check("Backspace held down: each repeat of the person's browser is one whole press", True)
    seen = len(control.visits)
    control.full = 1
    screen.line.shutdown(socket.SHUT_RDWR)
    program.wait(10)
    check("a broken connection: every key and button goes up, again after a loss", [visit["ups"] for visit in control.visits[seen:]] == [everything * 2] and not os.path.exists(lock))

    control.deaf = True
    program, token = viewer(run, novnc)
    opened = len(console.lock_at)
    screen = Screen(token)
    program.wait(20)
    check("keys that cannot be released at the start: no console, and the desk stays locked", screen.status == 0 and len(console.lock_at) == opened and os.path.exists(lock))
    os.unlink(lock)
    control.deaf = False
    program, token = viewer(run, novnc)
    screen = Screen(token)
    screen.greet()
    control.deaf = True
    screen.finish()
    program.wait(20)
    check("keys that cannot be released at the end: the desk stays locked", os.path.exists(lock))
    os.unlink(lock)
    control.deaf = False
    program, token = viewer(run, novnc)
    control.full = 1000
    screen = Screen(token)
    program.wait(20)
    check("a guest that takes no release at all: no console, and the desk stays locked", screen.status == 0 and os.path.exists(lock))
    os.unlink(lock)
    control.full = 0

    program, token = viewer(run, novnc)
    screen = Screen(token)
    program.send_signal(signal.SIGKILL)
    program.wait()
    check("after kill -9 the lock stays", screen.status == 101 and os.path.exists(lock))
    program, token = viewer(run, novnc)
    check("a lock that is there: nobody gets in, and the page says so", json.loads(ask("POST", "/turn", origin=ours, body=token)[1])["locked"]
          and Screen(token).status == 409 and os.path.exists(lock))
    program.kill()
    program.wait()
    os.unlink(lock)

    program, token = viewer(run, novnc, "1,1800,600")
    check("a link that nobody uses ends by itself", program.wait(10) == 0)
    program, token = viewer(run, novnc, "600,1.5,1")
    screen = Screen(token)
    screen.greet()
    with contextlib.suppress(OSError):  # the viewer may close before the last key
        for _ in range(4):
            screen.key(ord("a"), 1)
            time.sleep(0.4)
    check("the whole time is limited", screen.ended() == "the time is over", str(screen.why))
    program.wait(10)
    program, token = viewer(run, novnc, "600,2,600")
    screen, began = Screen(token), time.monotonic()
    screen.greet(0)
    screen.send(struct.pack(">BBHI", 4, 1, 0, 0xFF08) * 1000)  # 40 s of work in one block
    check("the whole time is limited also inside one large block", screen.ended() == "the time is over" and time.monotonic() - began < 8,
          f"{time.monotonic() - began:.0f} s")
    program.wait(10)
    program, token = viewer(run, novnc, "600,1800,1")
    check("the time without input is limited", Screen(token).ended() == "nothing was typed or clicked for a while")
    program.wait(10)
    check("no lock is left", not os.path.exists(lock))
    refused = subprocess.run([VIEWER, "--run", run, "--novnc", novnc, "--site", "x", "--reason", "sign-in", "--port", str(PORT), "--limits", "601,1800,600"],
                             stderr=subprocess.DEVNULL)
    check("the times can only be made shorter", refused.returncode != 0)
    with open(log, encoding="utf-8") as file:
        lines = file.read().split("\n")[:-1]
    check("log: fixed words only", len(lines) > 20 and all(re.fullmatch(r"\S+ [A-Za-z0-9 ;-]+(: [a-z ,]+)?", text) for text in lines), str(lines[:3]))


# ---- with the guest ----

def site_log(folder):
    if not os.path.exists(folder + "/site.log"):
        return []
    with open(folder + "/site.log", encoding="utf-8") as log:
        return [json.loads(text) for text in log]


def link(folder, *more):
    out = subprocess.run([HERE + "/../viewer.sh", "open", "form.test.example", "sign-in", "--run", folder + "/run", "--port", str(PORT), *more],
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    found = re.search("#([A-Za-z0-9_-]{32,})", out.stdout)
    if not found:
        raise Stop("viewer.sh open: " + out.stdout)
    return found.group(1)


def handed_back(run):
    """The reader needs 3 s after a person has left, before a page is loaded for Simple."""
    wait_for("the lock to go", lambda: not os.path.exists(run + "/config/person"))
    time.sleep(3)


def job_page(folder, hand, reader, path):
    subprocess.run([HERE + "/../../page.sh", "https://form.test.example" + path, folder + "/run"], check=True)
    row = start_page(reader, hand, "https://form.test.example" + path)
    hand.click(row["box"][0] + 20, row["box"][1] + 8)


def guest(folder):
    run = folder + "/run"
    hand, reader = Input(run), Reader(run)
    hand.move(640, 700)
    subprocess.run([HERE + "/../../page.sh", "https://form.test.example/other", run], check=True)
    pass_warning(reader, hand, "https://form.test.example/other")
    subprocess.run([HERE + "/../../page.sh", "https://form.test.example/", run], check=True)
    start_page(reader, hand, "https://form.test.example/")
    screen = Screen(link(folder))
    screen.greet()
    for buttons in (1, 0):
        screen.send(struct.pack(">BBHH", 5, buttons, 60, 89))
    wait_for("the page behind the link", lambda: any(row.get("get") == "/" for row in site_log(folder)))
    check("a tap opens the link", True)
    screen.finish()
    handed_back(run)
    with open(folder + "/password", encoding="ascii") as file:
        password = file.read()

    first = link(folder)
    second = link(folder)
    check("a new link replaces one that nobody used", Screen(first).status == 403 and first != second)
    open_ports = subprocess.run(["ss", "-ltnH", f"sport = :{PORT}"], stdout=subprocess.PIPE, text=True).stdout.split("\n")[:-1]
    check("listens on 127.0.0.1 only", len(open_ports) == 1 and f" {HOST} " in open_ports[0])
    with open(run + "/viewer.lock", encoding="ascii") as file:
        number = file.read()
    with open(f"/proc/{number}/cgroup", encoding="ascii") as file:
        group = "/sys/fs/cgroup" + file.read().strip().split(":", 2)[2]
    with open(group + "/memory.swap.max", encoding="ascii") as file:
        check("what a person types cannot reach the swap file", file.read().strip() == "0")
    with open(f"/proc/{number}/cmdline", "rb") as file:
        check("no process shows the link", second.encode() not in file.read())

    job_page(folder, hand, reader, "/typing")
    reader.wait("the page for typing", lambda _, rows: named(rows, "entry", "Text"))
    settled(reader)
    held = lambda down, *names: hand.events(*({"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": name}}} for name in names))
    held(True, "shift", "k")  # left over from somebody; the viewer has to free them, or the texts below come out wrong
    screen = Screen(second)
    screen.greet()
    time.sleep(0.5)
    check("while a person is there the reader is silent", reader.ask() is None)
    for times, name, shift in ((1, "with", True), (2, "without", False)):
        screen.click(300, 165)
        time.sleep(0.3)
        screen.type(ASCII, shift)
        try:
            wait_for("the text", lambda: sum(row.get("typed") == ASCII for row in site_log(folder)) == times, 60)
        except Stop:
            raise Stop(f"{name} Shift, got {[row['typed'] for row in site_log(folder) if 'typed' in row][-1:]}") from None
        print(f"  ok  all 95 characters arrive exactly, {name} Shift from the browser", flush=True)
        screen.key(0xFFE3, 1)
        screen.key(ord("a"), 1)
        screen.key(ord("a"), 0)
        screen.key(0xFFE3, 0)
        screen.key(0xFF08, 1)
        screen.key(0xFF08, 0)
        wait_for("the empty field", lambda: sum(row.get("typed") == "" for row in site_log(folder)) == times)
        time.sleep(0.5)
    held(True, "x")
    time.sleep(2.5)
    held(False, "x")
    time.sleep(1.5)
    lines = {row["typed"] for row in site_log(folder) if set(row.get("typed", "")) == {"x"}}
    check("a key that stays down for 2.5 s types one letter", lines == {"x"}, f"{max(map(len, lines), default=0)} letters")
    losses = release.Losses(run)
    held(False, *["k"] * 70)  # more than QEMU's queue holds
    wait_for("the word about lost keys", lambda: {"lost": True} in screen.words)
    check("QEMU drops what does not fit: qemu.log shows it and the person is told", losses.new() > 0)
    release.release(run)
    held(True, "ctrl")
    screen.key(SHIFT, 1)
    time.sleep(0.3)
    screen.line.shutdown(socket.SHUT_RDWR)
    wait_for("the lock to go", lambda: not os.path.exists(run + "/config/person"))
    hand.type("y")
    wait_for("the y", lambda: site_log(folder)[-1].get("typed", "")[:1] == "x" and len(site_log(folder)[-1]["typed"]) == 2)
    check("a lost connection leaves no key down for Simple", site_log(folder)[-1]["typed"] == "xy")
    check("the page that the person left is not read", all(reader.ask() is None for _ in range(3)))
    time.sleep(3)

    # A sign-in: a person types the marker, hands back, and Simple goes on.
    job_page(folder, hand, reader, "/login")
    reader.wait("the sign-in page", lambda _, rows: named(rows, "password", "House word"))
    settled(reader)  # Chrome throws clicks away until the page has shown its first picture, and this one is not looked at afterwards
    seen = len(site_log(folder))
    screen = Screen(link(folder))
    screen.greet()
    screen.click(200, 165)
    time.sleep(0.3)
    screen.type(password, False)
    try:
        wait_for("the page to count the letters", lambda: any(row.get("get") == f"/typed/{len(password)}" for row in site_log(folder)))
    except Stop as why:
        raise Stop(f"{why}; of {len(password)} letters it counted {[row['get'][7:] for row in site_log(folder)[seen:] if row.get('get', '').startswith('/typed/')][-1:]}") from None
    screen.finish()
    handed_back(run)
    job_page(folder, hand, reader, "/other")
    reader.wait("the page after the sign-in", lambda _, rows: named(rows, "heading", "Other"))
    check("handed back: Simple reads again after a new load", True)

    third = link(folder)
    with open(run + "/viewer.lock", encoding="ascii") as file:
        number = int(file.read())
    screen = Screen(third)
    os.kill(number, signal.SIGKILL)
    wait_for("the end of the viewer", lambda: not os.path.exists(f"/proc/{number}"))
    check("after kill -9: locked, the reader stays silent", os.path.exists(run + "/config/person") and reader.ask() is None and screen.status == 101)
    unlock = [HERE + "/../viewer.sh", "unlock", "--run", run]
    refused = subprocess.run([HERE + "/../viewer.sh", "open", "form.test.example", "sign-in", "--run", run], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    check("no new link while it is locked", refused.returncode == 1 and "viewer.sh unlock" in refused.stdout)
    check("unlock: not without a yes", subprocess.run(unlock, input="no\n", text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT).returncode == 1
          and os.path.exists(run + "/config/person"))
    check("unlock: after a yes", subprocess.run(unlock, input="yes\n", text=True, stdout=subprocess.PIPE).returncode == 0
          and not os.path.exists(run + "/config/person"))
    other = subprocess.run([HERE + "/../viewer.sh", "open", "other.test.example", "sign-in", "--run", run], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    check("a site that is not in the hosts file: no link", other.returncode == 1 and "hosts file" in other.stdout)
    for name in ("viewer.log", "viewer-errors.log", "console.log", "qemu.log"):
        with open(f"{run}/{name}", "rb") as file:
            data = file.read()
        if any(secret.encode() in data for secret in (password, first, second, third, ASCII[33:60])):
            raise Stop(f"{name} holds a link or typed text")
    print("  ok  no log holds a link or anything typed", flush=True)


try:
    rules(sys.argv[2], sys.argv[3]) if sys.argv[1] == "rules" else guest(sys.argv[2])
except Exception as why:  # whatever it is: say it, and leave no viewer behind
    print(f"  FAILED  {type(why).__name__}: {why}", flush=True)
    for left in STARTED:
        left.kill()
    os._exit(1)
