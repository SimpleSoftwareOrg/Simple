"""The outside of the desk for the self-test: keys, mouse and screenshots over QMP, questions to the page reader. Standard library only."""
import json
import os
import re
import socket
import stat
import time

PAUSE = 0.005
SHOT_MAX = 16 << 20  # 1280 x 800 points without any packing are 4 MB
LAYOUT = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "altgr.json"), encoding="utf-8"))
PLAIN = {" ": ["spc"], "\n": ["ret"], "-": ["minus"], ".": ["dot"], "/": ["slash"], ",": ["comma"], ":": ["shift", "semicolon"],
         "_": ["shift", "minus"], "!": ["shift", "1"], "&": ["shift", "7"], "=": ["equal"]}
ROLES = {"entry", "password", "button", "link", "check", "radio", "combo", "option", "heading", "text", "image", "frame", "alert", "other", "dialog"}
KNOWN = {}  # for each question about a point: did the page say?
FLAGS = {"focused", "editable", "enabled", "checked", "selected"}


class Stop(Exception):
    pass


class NotTaken(Stop):
    """A click or a text had no effect that shows. Perhaps it was lost, perhaps it worked: nobody presses again, the run stops."""


class Input:
    def __init__(self, folder):
        self.folder = folder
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

    def move(self, left, top):
        self.events(*({"type": "abs", "data": {"axis": axis, "value": place * 32767 // size}} for axis, place, size in (("x", left, 1279), ("y", top, 799))))
        time.sleep(0.05)

    def click(self, left, top):
        self.move(left, top)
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

    def picture(self, path, reader):
        """A picture can show what a person typed. So there is none when a person is there, when the start page has not been loaded since, on a
        sign-in page, or when the reader is silent for any other reason: then nobody knows what the screen shows."""
        self.may_look(reader)
        try:
            self.screen(path)
            self.may_look(reader)
        except BaseException:
            if os.path.exists(path):
                os.remove(path)
            raise

    def screen(self, path):
        """The picture itself, without asking whether it may be taken. QEMU can put anything into its folder, also a link: only a plain file is taken over."""
        inside = os.path.abspath(self.folder) + "/shots/screen.png"
        self.command("screendump", filename=inside, format="png")
        try:
            handle = os.open(inside, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
            with open(handle, "rb") as file:
                if not stat.S_ISREG(os.fstat(handle).st_mode):
                    raise Stop("no picture: QEMU's file is not a plain file")
                data = file.read(SHOT_MAX + 1)
        finally:
            os.unlink(inside)
        if len(data) > SHOT_MAX:
            raise Stop("no picture: QEMU's file is too large")
        with open(path, "wb") as file:
            file.write(data)

    def may_look(self, reader):
        if os.path.exists(self.folder + "/config/person"):
            raise Stop("no picture: a person is at the screen")
        page = reader.ask()
        if page is None:
            raise Stop("no picture: the reader does not say what the screen shows; after a person's visit load the start page first")
        if any(row["role"] == "password" for row in page[1]):
            raise Stop("no picture: a sign-in page can show a password")


def checked(data, number, links=False, point=None):
    """The rules of lib/fmt/pagetree that a well-behaved reader must keep. None when the reader gave up."""
    if len(data) > 1048576 or not data.endswith(b"\n"):
        raise Stop("the answer is too long or has no end")
    lines = data[:-1].split(b"\n")
    if max(map(len, lines)) > 65536:
        raise Stop("a line is too long")
    head, *rows, last = [json.loads(text) for text in lines]
    at = head.pop("at", None)
    if at is not None and (at != list(point or ()) or last == {"cut": True}):
        raise Stop("an answer about another point")
    if set(head) != {"page", "ask", "url", "items"} or head["page"] != 2 or head["ask"] != number or not head["url"]:
        raise Stop("bad header")
    if last == {"cut": True}:
        return None
    if last != {"end": len(rows)} or head["items"] != len(rows) or len(rows) > 2000:
        raise Stop("bad count")
    for row in rows:
        extra = set(row) - {"role", "name", "box", "text"} - FLAGS - ({"host"} if row["role"] == "frame" else set())
        extra -= {"to"} if links and row["role"] == "link" else set()
        extra -= {"hit"} if at and row.get("hit") is True else set()
        if extra or row["role"] not in ROLES or len(row["box"]) != 4 or not all(type(side) is int for side in row["box"]):
            raise Stop("bad item")
        if row["role"] == "password" and "text" in row:
            raise Stop("the reader gave the text of a password field")
    KNOWN[number] = at is not None
    return head["url"], rows


class Reader:
    def __init__(self, folder):
        self.line = socket.socket(socket.AF_UNIX)
        self.line.settimeout(10)
        self.line.connect(folder + "/read.sock")
        self.number, self.slowest = 0, 0
        self.fields = []  # the fields whose values the reader may give
        self.links = False  # ask where links lead
        self.point = None  # ask what a click there would reach
        self.secrets = set()  # texts that may be in no answer at all

    def ask(self):
        """The page now: (address, items), or None when the reader gives no answer."""
        self.number += 1
        began, data = time.monotonic(), b""
        self.line.sendall(f"read {self.number} {json.dumps(self.fields, ensure_ascii=False)}{' links' if self.links else ''}{' at %d %d' % self.point if self.point else ''}\n".encode())
        while not re.search(rb'(^|\n)\{"(end":[0-9]+|cut":true)\}\n$', data[-40:]):
            piece = self.line.recv(65536)
            if not piece:
                raise Stop("the reader's line closed")
            data += piece
        self.slowest = max(self.slowest, time.monotonic() - began)
        for name, secret in self.secrets:
            if secret.encode() in data:
                raise Stop(f"an answer holds a secret: {name}")
        page = checked(data, self.number, self.links, self.point)
        if page and any("text" in row and row["name"].replace("\xa0", " ").strip(" ") not in self.fields for row in page[1]):
            raise Stop("the reader gave the value of a field that was not named")
        return page

    def wait(self, what, test, seconds=15):
        """Asks until test(address, items) gives something."""
        limit, asked, silent = time.monotonic() + seconds, 0, 0
        while time.monotonic() < limit:
            page = self.ask()
            asked, silent = asked + 1, silent + (page is None)
            found = page and test(*page)
            if found:
                return found
            time.sleep(0.2)
        raise Stop(f"did not see: {what} (the reader was asked {asked} times and gave no answer {silent} times)")


def settled(reader, seconds=30):
    """Before the first click or key on a page. Chrome throws away every click and key until the page's first picture and tells nobody; the page
    can be in the reader's answers before that. So the page must stand still: the same answer again and again for at least 1 s."""
    limit, last, since = time.monotonic() + seconds, None, 0
    while time.monotonic() < limit:
        page = reader.ask()
        if page is None or page != last:
            last, since = page, time.monotonic()
        elif time.monotonic() - since >= 1:
            return page
        time.sleep(0.2)
    raise Stop("the page does not come to rest")


def taken(reader, what, test, seconds=15):
    """After a click or a text: looks whether its effect shows. If not, NotTaken. It says how often the reader was silent: then the effect may be there, unseen."""
    try:
        return reader.wait(what, test, seconds)
    except Stop as why:
        raise NotTaken(f"not taken: {what}; it was done once and is not done again; {why}") from None


def reached(reader, row, point):
    """What the page says about a click there: "yes", "covered" or "not known"."""
    reader.point = point
    try:
        page = reader.ask()
    finally:
        reader.point = None
    again = [one for one in page[1] if one["role"] == row["role"] and one["name"] == row["name"] and one["box"] == row["box"]] if page else []
    if not page or not KNOWN[reader.number] or len(again) != 1:
        return "not known"
    return "yes" if again[0].get("hit") else "covered"


def named(rows, role, name):
    found = [row for row in rows if row["role"] == role and row["name"].replace("\xa0", " ").strip(" ") == name]
    if len(found) > 1:
        raise Stop(f"several: {role} {name}")
    return found[0] if found else None


def start_page(reader, hand, job):
    """Goes to the start page and gives its link to the job page. Its target tells the new page from an old one that still shows while the new
    one loads: a click on the old one is lost. A start page that shows already with the right link is not loaded again."""
    def ready(url, rows):
        link = named(rows, "link", "Open the job page")
        return url == "file:///config/start.html" and link and link.get("to") == job and link
    reader.links = True
    try:
        page = reader.ask()
        link = page and ready(*page)
        if not link:
            hand.keys("alt", "home")
            reader.wait("the start page", ready)
        link = ready(*settled(reader))
        if not link:
            raise Stop("the start page changed")
    finally:
        reader.links = False
    return link


def pass_warning(reader, hand, job):
    """The stand-in's certificate is nobody's, so Chrome warns. Below test.example, and only there, the policy lets the warning be passed, and
    Chrome remembers that for days. job: the address of the page /other, which stands behind the start page's link."""
    hand.click(*centre(start_page(reader, hand, job)))
    taken(reader, "the warning about the certificate", lambda _, rows: named(rows, "heading", "Your connection is not private"))
    settled(reader)
    hand.type("thisisunsafe")
    taken(reader, "the way past the warning", lambda _, rows: named(rows, "heading", "Other"))


def centre(row):
    left, top, width, height = row["box"]
    return left + width // 2, top + height // 2


def on_screen(row):
    left, top, width, height = row["box"]
    return left >= 0 and top >= 0 and width > 0 and height > 0 and left + width <= 1280 and top + height <= 800
