"""The outside of the desk for the self-test: keys, mouse and screenshots over QMP, questions to the page reader. Standard library only."""
import json
import os
import re
import socket
import time

PAUSE = 0.005
LAYOUT = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "altgr.json"), encoding="utf-8"))
PLAIN = {" ": ["spc"], "\n": ["ret"], "-": ["minus"], ".": ["dot"], "/": ["slash"], ",": ["comma"], ":": ["shift", "semicolon"],
         "_": ["shift", "minus"], "!": ["shift", "1"], "&": ["shift", "7"], "=": ["equal"]}
ROLES = {"entry", "password", "button", "link", "check", "radio", "combo", "option", "heading", "text", "image", "frame", "alert", "other", "dialog"}
FLAGS = {"focused", "editable", "enabled", "checked", "selected"}


class Stop(Exception):
    pass


class Input:
    def __init__(self, folder):
        self.line = socket.socket(socket.AF_UNIX)
        self.line.settimeout(10)
        self.line.connect(folder + "/qmp.sock")
        self.file = self.line.makefile("rw")
        self.file.readline()
        self.command("qmp_capabilities")

    def command(self, name, **arguments):
        self.file.write(json.dumps({"execute": name, "arguments": arguments}) + "\n")
        self.file.flush()
        while True:
            answer = json.loads(self.file.readline())
            if "return" in answer:
                return
            if "error" in answer:
                raise Stop(f"{name}: {answer['error']['desc']}")

    def events(self, *events):
        self.command("input-send-event", events=list(events))

    def keys(self, *names):
        for down, order in ((True, names), (False, names[::-1])):
            for name in order:
                self.events({"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": name}}})
                time.sleep(PAUSE)

    def button(self, name):
        for down in (True, False):
            self.events({"type": "btn", "data": {"down": down, "button": name}})
            time.sleep(0.04)

    def click(self, left, top):
        self.events(*({"type": "abs", "data": {"axis": axis, "value": place * 32767 // size}} for axis, place, size in (("x", left, 1279), ("y", top, 799))))
        time.sleep(0.05)
        self.button("left")

    def type(self, text):
        for letter in text:
            if letter in LAYOUT:
                self.keys("alt_r", *LAYOUT[letter])
            elif letter in PLAIN:
                self.keys(*PLAIN[letter])
            elif re.fullmatch("[a-z0-9]", letter):
                self.keys(letter)
            elif re.fullmatch("[A-Z]", letter):
                self.keys("shift", letter.lower())
            else:
                self.keys("ctrl", "shift", "u")
                for digit in f"{ord(letter):x}":
                    self.keys(digit)
                self.keys("ret")

    def picture(self, path):
        self.command("screendump", filename=path, format="png")


def checked(data, number):
    """The rules of lib/fmt/pagetree that a well-behaved reader must keep. None when the reader gave up."""
    if len(data) > 1048576 or not data.endswith(b"\n"):
        raise Stop("the answer is too long or has no end")
    lines = data[:-1].split(b"\n")
    if max(map(len, lines)) > 65536:
        raise Stop("a line is too long")
    head, *rows, last = [json.loads(text) for text in lines]
    if set(head) != {"page", "ask", "url", "items"} or head["page"] != 2 or head["ask"] != number or not head["url"]:
        raise Stop("bad header")
    if last == {"cut": True}:
        return None
    if last != {"end": len(rows)} or head["items"] != len(rows) or len(rows) > 2000:
        raise Stop("bad count")
    for row in rows:
        extra = set(row) - {"role", "name", "box", "text"} - FLAGS - ({"host"} if row["role"] == "frame" else set())
        if extra or row["role"] not in ROLES or len(row["box"]) != 4 or not all(type(side) is int for side in row["box"]):
            raise Stop("bad item")
        if row["role"] == "password" and "text" in row:
            raise Stop("the reader gave the text of a password field")
    return head["url"], rows


class Reader:
    def __init__(self, folder):
        self.line = socket.socket(socket.AF_UNIX)
        self.line.settimeout(10)
        self.line.connect(folder + "/read.sock")
        self.number, self.slowest = 0, 0
        self.fields = []  # the fields whose values the reader may give
        self.secrets = set()  # texts that may be in no answer at all

    def ask(self):
        """The page now: (address, items), or None when the reader gives no answer."""
        self.number += 1
        began, data = time.monotonic(), b""
        self.line.sendall(f"read {self.number} {json.dumps(self.fields, ensure_ascii=False)}\n".encode())
        while not re.search(rb'(^|\n)\{"(end":[0-9]+|cut":true)\}\n$', data[-40:]):
            piece = self.line.recv(65536)
            if not piece:
                raise Stop("the reader's line closed")
            data += piece
        self.slowest = max(self.slowest, time.monotonic() - began)
        for name, secret in self.secrets:
            if secret.encode() in data:
                raise Stop(f"an answer holds a secret: {name}")
        page = checked(data, self.number)
        if page and any("text" in row and row["name"].replace("\xa0", " ").strip(" ") not in self.fields for row in page[1]):
            raise Stop("the reader gave the value of a field that was not named")
        return page

    def wait(self, what, test, seconds=15):
        """Asks until test(address, items) gives something."""
        limit = time.monotonic() + seconds
        while time.monotonic() < limit:
            page = self.ask()
            found = page and test(*page)
            if found:
                return found
            time.sleep(0.2)
        raise Stop(f"did not see: {what}")


def named(rows, role, name):
    found = [row for row in rows if row["role"] == role and row["name"].replace("\xa0", " ").strip(" ") == name]
    if len(found) > 1:
        raise Stop(f"several: {role} {name}")
    return found[0] if found else None


def centre(row):
    left, top, width, height = row["box"]
    return left + width // 2, top + height // 2


def on_screen(row):
    left, top, width, height = row["box"]
    return left >= 0 and top >= 0 and width > 0 and height > 0 and left + width <= 1280 and top + height <= 800
