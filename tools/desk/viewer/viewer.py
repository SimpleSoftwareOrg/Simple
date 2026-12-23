#!/usr/bin/python3 -I
"""A person's view of the desk: one link, one connection, 127.0.0.1 only. Started by viewer.sh; see README.md. Standard library only."""
import argparse
import base64
import fcntl
import hashlib
import hmac
import http.server
import json
import os
import re
import secrets
import select
import signal
import socket
import stat
import struct
import sys
import termios
import threading
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from release import Losses, release  # noqa: E402

LINK_SECONDS, TOTAL_SECONDS, IDLE_SECONDS = 600, 1800, 600
# QEMU's queue to the guest holds 64 events and drops what does not fit. One event at a time, read by QEMU before the next, stays far below.
KEY_PAUSE = 0.02
MOVE_PAUSE = 0.01
READ_SECONDS = 10
TAP_PAUSE = 0.04  # a finger presses where the pointer was not yet: without a move of its own first, the guest loses the press
FRAME_MAX = 65536
SEND_SECONDS = 20
LOCK_SECONDS = 3  # the shortest time for the lock: the reader in the guest looks for it about every second and must not miss it
HERE = os.path.dirname(os.path.abspath(__file__))
REASONS = {
    "sign-in": "Please sign in there.",
    "code": "Please type the code that the site sent you.",
    "check": "Please answer the site's check for people.",
    "terms": "The site shows terms or a question. Please read them and decide.",
    "look": "Something on the page is unclear. Please look at it.",
}
HEADERS = {
    "Cache-Control": "no-store", "Referrer-Policy": "no-referrer", "X-Content-Type-Options": "nosniff", "X-Frame-Options": "DENY",
    "Cross-Origin-Opener-Policy": "same-origin", "Cross-Origin-Resource-Policy": "same-origin",
}
POLICY = ("default-src 'none'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self' {screen}; "
          "base-uri 'none'; form-action 'none'; frame-ancestors 'none'")
KINDS = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8"}


# ---- what a person's browser sends: only screen requests, pointer and plain keys reach the guest ----

SHIFTS, OTHER_HELD = (0xFFE1, 0xFFE2), (0xFFE3, 0xFFE4, 0xFFE9)
NEEDS_SHIFT = {ord(letter) for letter in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()_+{}|:"<>?~'}
# Backspace, Tab, Enter, Escape, Home to End, Insert, F5, Delete.
SINGLE_KEYS = {0xFF08, 0xFF09, 0xFF0D, 0xFF1B, *range(0xFF50, 0xFF58), 0xFF63, 0xFFC2, 0xFFFF}
SAME_KEY = {0xFF8D: 0xFF0D, 0xFE20: 0xFF09, **{0xFFAA + step: 0x2A + step for step in range(16)}, 0xFFBD: 0x3D}
# Pictures, cursor, size of the screen, flow control. Not in the list: clipboard, sound, resizing, power, raw key codes.
ENCODINGS = {0, 1, 2, 5, 6, 7, 16, 21, 50, -260, -223, -224, -239, -307, -312, -313, 0x574D5664, *range(-32, -22), *range(-256, -246)}


class Refused(Exception):
    """The browser sent something that this viewer does not pass on."""


class Console:
    """Turns the browser's messages into the few that the guest may get. feed() gives (bytes, seconds to wait) pairs."""

    def __init__(self):
        self.waiting, self.greeting = b"", 14  # version, kind of security, shared or not
        self.held, self.pointer = set(), b"\0\0\0\0\0"
        self.dropped = 0
        self.last_input = time.monotonic()

    def take(self, size):
        if len(self.waiting) < size:
            return None
        piece, self.waiting = self.waiting[:size], self.waiting[size:]
        return piece

    def size(self):
        """The length of the next message, 0 when more bytes are needed to know it."""
        data, kind = self.waiting, self.waiting[0]
        if kind in (0, 3, 4, 5, 150):
            return {0: 20, 3: 10, 4: 8, 5: 6, 150: 10}[kind]
        if kind == 2:
            return len(data) >= 4 and 4 + 4 * struct.unpack(">H", data[2:4])[0]
        if kind == 6:
            return len(data) >= 8 and 8 + abs(struct.unpack(">i", data[4:8])[0])
        if kind == 248:
            return len(data) >= 9 and 9 + data[8]
        raise Refused("a message of an unknown kind")

    def feed(self, data):
        self.waiting += data
        if self.greeting:
            piece = self.waiting[:self.greeting]
            self.waiting, self.greeting = self.waiting[len(piece):], self.greeting - len(piece)
            yield piece, 0
        while self.waiting:
            size = self.size()
            if size and size > FRAME_MAX:
                raise Refused("a message that is too long")
            message = self.take(size) if size else None
            if message is None:
                return
            yield from self.passed(message)

    def passed(self, message):
        kind = message[0]
        if kind == 2:
            wanted = [code for code, in struct.iter_unpack(">i", message[4:]) if code in ENCODINGS]
            yield struct.pack(">BBH", 2, 0, len(wanted)) + b"".join(struct.pack(">i", code) for code in wanted), 0
        elif kind == 4:
            self.last_input = time.monotonic()
            for down, symbol in self.key(message[1] != 0, struct.unpack(">I", message[4:])[0]):
                yield struct.pack(">BBHI", 4, down, 0, symbol), KEY_PAUSE
        elif kind == 5:
            old, self.last_input, self.pointer = self.pointer, time.monotonic(), message[1:]
            if old[0] == message[1]:
                yield message, MOVE_PAUSE
            else:
                yield message[:1] + old[:1] + message[2:], TAP_PAUSE
                yield message, TAP_PAUSE
        elif kind != 6:  # 6 is the clipboard
            yield message, 0

    def key(self, down, symbol):
        """The key presses for one symbol. The guest has a US keyboard: Shift is set for each character as that keyboard needs it, whatever
        the person's own keyboard or phone sent."""
        symbol = SAME_KEY.get(symbol, symbol)
        if 0x20 <= symbol <= 0x7E:
            if not down:
                return []
            shifts = [name for name in SHIFTS if name in self.held]
            tap = [(1, symbol), (0, symbol)]
            if symbol in NEEDS_SHIFT:
                return tap if shifts else [(1, SHIFTS[0]), *tap, (0, SHIFTS[0])]
            return [*((0, name) for name in shifts), *tap, *((1, name) for name in shifts)]
        if symbol in SHIFTS or symbol in OTHER_HELD:
            (self.held.add if down else self.held.discard)(symbol)
            return [(int(down), symbol)]
        if symbol in SINGLE_KEYS:  # held down, the person's own browser sends it again and again; the guest itself repeats nothing
            return [(1, symbol), (0, symbol)] if down else []
        # A letter that this keyboard does not have. Keys without a letter (Caps Lock, AltGr, volume) are left out without a word.
        self.dropped += down and (0xA0 <= symbol <= 0x20FF or symbol >= 0x01000000)
        return []

    def release(self):
        """Lets go of what the person holds, so that QEMU's screen socket and the guest agree. release.py does the rest."""
        ups = [struct.pack(">BBHI", 4, 0, 0, symbol) for symbol in sorted(self.held)]
        self.held.clear()
        return [*ups, b"\x05\0" + self.pointer[1:]] if not self.greeting else []


# ---- WebSocket ----

def frame(kind, data):
    size = len(data)
    length = bytes([size]) if size < 126 else struct.pack(">BH", 126, size) if size < 65536 else struct.pack(">BQ", 127, size)
    return bytes([0x80 | kind]) + length + data


class Frames:
    def __init__(self):
        self.waiting = b""

    def feed(self, data):
        """Gives (kind, content) for each whole frame: 0 and 2 content, 8 end, 9 ping."""
        self.waiting += data
        while len(self.waiting) >= 2:
            first, second = self.waiting[:2]
            size, start = second & 127, 2
            if size == 126:
                size, start = struct.unpack(">H", self.waiting[2:4])[0] if len(self.waiting) >= 4 else 0, 4
            if first & 0x70 or not second & 0x80 or size == 127 or size > FRAME_MAX or first & 15 not in (0, 2, 8, 9, 10):
                raise Refused("a bad frame")
            if len(self.waiting) < start + 4 + size:
                return
            mask, body = self.waiting[start:start + 4], self.waiting[start + 4:start + 4 + size]
            self.waiting = self.waiting[start + 4 + size:]
            yield first & 15, bytes(byte ^ mask[place & 3] for place, byte in enumerate(body))


# ---- the lock: while this file exists, Simple does not work and the page reader in the guest is silent ----

class Lock:
    def __init__(self, path):
        self.path, self.mark, self.taken = path, None, 0

    def take(self):
        handle = os.open(self.path, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o644)
        self.mark, self.taken = os.fstat(handle), time.monotonic()
        os.close(handle)

    def give_back(self):
        time.sleep(max(0, self.taken + LOCK_SECONDS - time.monotonic()))
        now = os.lstat(self.path)
        if stat.S_ISREG(now.st_mode) and (now.st_dev, now.st_ino) == (self.mark.st_dev, self.mark.st_ino):
            os.unlink(self.path)


# ---- one link, one connection ----

class Viewer:
    def __init__(self, options):
        self.options = options
        self.link_seconds, self.total_seconds, self.idle_seconds = options.limits
        self.token = secrets.token_urlsafe(32)
        self.closes = time.monotonic() + self.link_seconds
        self.lock = Lock(options.run + "/config/person")
        self.guard, self.used, self.done, self.stop = threading.Lock(), False, threading.Event(), None
        self.origins = {f"127.0.0.1:{options.port}": f"http://127.0.0.1:{options.port}"}
        if options.phone_name:
            self.origins[options.phone_name] = "https://" + options.phone_name
        self.files = {"/": self.file(HERE + "/page/index.html")}
        for name in ("viewer.js", "viewer.css"):
            self.files["/" + name] = self.file(f"{HERE}/page/{name}")
        for part in ("core", "vendor/pako/lib"):
            for folder, _, names in os.walk(f"{options.novnc}/{part}"):
                for name in names:
                    if name.endswith(".js"):
                        path = f"{folder}/{name}"
                        self.files["/novnc/" + os.path.relpath(path, options.novnc)] = self.file(path)

    @staticmethod
    def file(path):
        with open(path, "rb") as source:
            return KINDS[os.path.splitext(path)[1]], source.read()

    def log(self, text):
        """Only fixed words: never a link, a key, a name of a host or anything else that came from outside."""
        handle = os.open(self.options.run + "/viewer.log", os.O_WRONLY | os.O_APPEND | os.O_CREAT, 0o600)
        os.write(handle, f"{time.strftime('%Y-%m-%dT%H:%M:%S')} {text}\n".encode())
        os.close(handle)

    def valid(self, token):
        return not self.used and time.monotonic() < self.closes and hmac.compare_digest(token.encode(), self.token.encode())

    def claim(self, token):
        """True once, and only with the lock taken."""
        with self.guard:
            if not self.valid(token):
                return False
            self.lock.take()
            self.used = True
            return True

    def wait(self, server):
        """Ends the program: when the link is too old, or after its one connection."""
        while not self.done.wait(0.2):
            if not self.used and (self.stop or time.monotonic() > self.closes):
                self.log("the link was not used")
                break
        server.shutdown()


class Page(http.server.BaseHTTPRequestHandler):
    protocol_version, timeout, viewer = "HTTP/1.1", 10, None

    def log_message(self, *_):
        pass

    def version_string(self):
        return "desk"

    def reply(self, code, kind="text/plain; charset=utf-8", body=b""):
        self.send_response(code)
        host = self.headers.get("Host") if self.headers.get("Host") in self.viewer.origins else ""
        screen = self.viewer.origins[host].replace("http", "ws", 1) if host else ""
        for name, value in {**HEADERS, "Content-Security-Policy": POLICY.format(screen=screen), "Content-Type": kind, "Content-Length": len(body),
                            "Connection": "close"}.items():
            self.send_header(name, str(value))
        self.end_headers()
        self.wfile.write(body)
        self.close_connection = True

    def refuse(self, why):
        self.viewer.log("refused: " + why)
        self.reply(403)

    def from_page(self):
        """Is it asked by our own page? A page of another site has another origin; a changed name has another host."""
        return self.headers.get("Origin") == self.viewer.origins[self.headers["Host"]]

    def do_GET(self):
        if self.headers.get("Host") not in self.viewer.origins:
            return self.refuse("wrong host name")
        if self.path == "/screen":
            return self.screen()
        if self.path in self.viewer.files:
            return self.reply(200, *self.viewer.files[self.path])
        return self.reply(404)

    def do_POST(self):
        """What is it about? Asked with the link's secret, but does not use the link up."""
        if self.headers.get("Host") not in self.viewer.origins:
            return self.refuse("wrong host name")
        if self.path != "/turn":
            return self.reply(404)
        if not self.from_page():
            return self.refuse("wrong origin")
        size = self.headers.get("Content-Length", "")
        token = self.rfile.read(int(size)).decode("ascii", "replace") if re.fullmatch("[0-9]{1,3}", size) else ""
        if not self.viewer.valid(token):
            return self.refuse("a used, old or wrong link")
        options = self.viewer.options
        turn = {"site": options.site, "reason": REASONS[options.reason], "seconds": self.viewer.total_seconds, "idle": self.viewer.idle_seconds,
                "locked": os.path.lexists(self.viewer.lock.path)}
        return self.reply(200, "application/json", json.dumps(turn).encode())

    def screen(self):
        offered = [name.strip() for name in self.headers.get("Sec-WebSocket-Protocol", "").split(",")]
        key = self.headers.get("Sec-WebSocket-Key", "")
        if not self.from_page():
            return self.refuse("wrong origin")
        if self.headers.get("Upgrade", "").lower() != "websocket" or not re.fullmatch("[A-Za-z0-9+/]{22}==", key) or "binary" not in offered:
            return self.reply(400)
        token = next((name[5:] for name in offered if name.startswith("desk.")), "")
        try:
            if not self.viewer.claim(token):
                return self.refuse("a used, old or wrong link")
        except OSError:
            self.viewer.log("refused: the lock is there already or cannot be made")
            return self.reply(409)
        try:
            self.connect(key)
        finally:
            self.viewer.done.set()
        return None

    def connect(self, key):
        """The lock is taken. It is given back only after the console is closed and every key is up. Otherwise it stays: a key that is
        still down would change what Simple types."""
        console = socket.socket(socket.AF_UNIX)
        console.settimeout(SEND_SECONDS)
        try:
            release(self.viewer.options.run)
            console.connect(self.viewer.options.run + "/vnc.sock")
            accept = base64.b64encode(hashlib.sha1((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
            self.connection.sendall(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                                     f"Sec-WebSocket-Accept: {accept}\r\nSec-WebSocket-Protocol: binary\r\n\r\n").encode())
            self.viewer.log("a person is connected; Simple waits")
            self.end(self.bridge(console))
        except (OSError, ValueError):
            self.viewer.log("ended: the console or the browser did not answer")
        finally:
            self.close_connection = True
            self.close(console)
            self.hand_back()

    def hand_back(self):
        try:
            release(self.viewer.options.run)
        except (OSError, ValueError):
            self.viewer.log("the keys could not be released; the desk stays locked")
            return
        self.viewer.lock.give_back()
        self.viewer.log("the desk is handed back")

    @staticmethod
    def close(console):
        """Waits until the other side has closed too: only then has the guest got the last released key."""
        console.settimeout(2)
        try:
            console.shutdown(socket.SHUT_WR)
            while console.recv(65536):
                pass
        except OSError:
            pass
        console.close()

    def end(self, why):
        self.viewer.log("ended: " + why)
        try:
            self.connection.sendall(frame(8, struct.pack(">H", 4000) + why.encode()))
        except OSError:
            pass

    @staticmethod
    def hand_over(console, message, seconds):
        """After a key or a move: waits until the console has read it, and then a little, so that a slow console does not get many at once."""
        console.sendall(message)
        limit = time.monotonic() + READ_SECONDS
        while seconds and any(fcntl.ioctl(console, termios.TIOCOUTQ, bytes(4))):
            if time.monotonic() > limit:
                raise OSError("the console does not read")
            time.sleep(0.002)
        time.sleep(seconds)

    def over(self, began, last_input):
        """Why the visit has to end now, or None."""
        now = time.monotonic()
        if self.viewer.stop:
            return "the viewer was closed on the host"
        if now - began > self.viewer.total_seconds:
            return "the time is over"
        return "nothing was typed or clicked for a while" if now - last_input > self.viewer.idle_seconds else None

    def bridge(self, console):
        """Passes data both ways until somebody ends it. Gives the reason in words for the person."""
        viewer, browser, frames, guest = self.viewer, self.connection, Frames(), Console()
        browser.settimeout(SEND_SECONDS)
        began, told, losses = time.monotonic(), 0, Losses(viewer.options.run)
        try:
            while True:
                why = self.over(began, guest.last_input)
                if why:
                    return why
                ready = select.select([browser, console], [], [], 0.2)[0]
                if losses.new():
                    browser.sendall(frame(1, b'{"lost": true}'))
                    viewer.log("the guest was too busy and lost input")
                if console in ready:
                    data = console.recv(262144)
                    if not data:
                        return "the desktop has stopped"
                    browser.sendall(frame(2, data))
                if browser in ready:
                    data = browser.recv(65536)
                    if not data:
                        return "the connection was lost"
                    for kind, content in frames.feed(data):
                        if kind == 8:
                            return "finished"
                        if kind == 9:
                            browser.sendall(frame(10, content))
                        if kind in (0, 2):
                            for message, seconds in guest.feed(content):
                                self.hand_over(console, message, seconds)
                                why = self.over(began, guest.last_input)  # one block can hold keys for minutes
                                if why:
                                    return why
                    if guest.dropped != told:
                        told = guest.dropped
                        browser.sendall(frame(1, json.dumps({"dropped": told}).encode()))
        except Refused:
            return "the browser sent something unexpected"
        finally:
            for message in guest.release():
                self.hand_over(console, message, KEY_PAUSE)


class Server(http.server.ThreadingHTTPServer):
    daemon_threads, allow_reuse_address = True, True

    def handle_error(self, *_):
        pass  # a broken connection; the default would print the address


def limits(text):
    """Shorter times for the tests, never longer ones."""
    values = [float(part) for part in text.split(",")]
    if len(values) != 3 or not all(0 < value <= most for value, most in zip(values, (LINK_SECONDS, TOTAL_SECONDS, IDLE_SECONDS))):
        raise argparse.ArgumentTypeError("three times, not longer than the normal ones")
    return values


def main():
    parser = argparse.ArgumentParser()
    for name in ("--run", "--novnc", "--site"):
        parser.add_argument(name, required=True)
    parser.add_argument("--reason", required=True, choices=REASONS)
    parser.add_argument("--port", type=int, required=True)
    parser.add_argument("--phone-name", default="")
    parser.add_argument("--limits", type=limits, default=[LINK_SECONDS, TOTAL_SECONDS, IDLE_SECONDS])
    options = parser.parse_args()
    os.umask(0o077)
    only = open(options.run + "/viewer.lock", "a+", encoding="ascii")
    fcntl.flock(only, fcntl.LOCK_EX | fcntl.LOCK_NB)
    only.truncate(0)
    only.write(str(os.getpid()))
    only.flush()
    viewer = Page.viewer = Viewer(options)
    server = Server(("127.0.0.1", options.port), Page)
    signal.signal(signal.SIGTERM, lambda *_: setattr(viewer, "stop", True))
    viewer.log("a link was made")
    for origin in viewer.origins.values():
        print(f"{origin}/#{viewer.token}")
    print("", flush=True)
    os.dup2(os.open(os.devnull, os.O_WRONLY), 1)
    threading.Thread(target=viewer.wait, args=(server,), daemon=True).start()
    server.serve_forever(0.1)


if __name__ == "__main__":
    main()
